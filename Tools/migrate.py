#!/usr/bin/env python3
"""Stage Japanese field-note text/PNG pairs for the in-game inbox. Never modify the source."""
import argparse
from datetime import datetime, timedelta, timezone
import hashlib
import json
import math
from pathlib import Path
import re
import shutil
import struct
import uuid

NS = uuid.UUID("ec91339e-0e1d-429f-8068-067e36391d37")
NUMBER = r"([-+]?\d+(?:\.\d+)?)"
POSITION = rf"X={NUMBER}\s+Y={NUMBER}\s+Z={NUMBER}"


def read_legacy(file, project, map_path, offset):
    if file.is_symlink() or not 0 < file.stat().st_size <= 256 * 1024:
        raise ValueError("invalid legacy text file")
    text = file.read_text(encoding="utf-8-sig").replace("\r\n", "\n")
    parts = re.split(r"(?m)^─{8,}\s*$", text)
    if len(parts) < 2 or "\n" not in parts[0]:
        raise ValueError("missing header or separator")
    # Preserve separators entered by the author. Only the final one starts the record.
    body = ("\n────────\n".join(parts[:-1])).split("\n", 1)[1].strip()
    footer = parts[-1].strip()
    if not body or len(body) > 16384 or "\0" in text:
        raise ValueError("missing or oversized note")

    def field(label, pattern=r"(.+)", optional=False):
        match = re.search(r"(?m)^" + re.escape(label) + r"[ \t　]+" + pattern + r"[ \t　]*$", footer)
        if not match:
            if optional:
                return None
            raise ValueError("missing " + label)
        return match.groups()

    def triple(label, pattern=POSITION, optional=False):
        result = field(label, pattern, optional)
        if not result:
            return None
        values = list(map(float, result))
        if not all(math.isfinite(n) and abs(n) <= 1e12 for n in values):
            raise ValueError("invalid position")
        return values

    when = field("記録日時")[0]
    tz = timezone(timedelta(minutes=offset))
    date = datetime.strptime(when, "%Y/%m/%d %H:%M:%S").replace(tzinfo=tz)
    utc = date.astimezone(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")
    legacy_id = field("識別名")[0].strip()
    uid = uuid.uuid5(NS, project + "/" + legacy_id).hex
    fov = re.search(r"画角\s*" + NUMBER + "°", footer)
    hit = triple("判定点（UE cm）", optional=True)
    asset = field("中央の当たり判定に使われたモデル", optional=True)
    metadata = {"legacyId": legacy_id, "legacyLocalTime": when, "utcOffsetMinutes": str(offset)}
    for i in range(0, len(footer), 950):
        metadata["legacyRecord%02d" % (i // 950)] = footer[i:i+950]
    if len(metadata) > 64:
        raise ValueError("legacy metadata too long")
    return dict(schemaVersion=1, id=uid, revision=1, createdUtc=utc, updatedUtc=utc,
                project=project, map=map_path, mapName=map_path.split("/")[-1], level="",
                body=body, category="General", status="Open", severity=0, assignee="",
                tags=["legacy"], steps="", target="", hasPlayer=True,
                player=triple("プレイヤー中心（UE cm）"), playerRotation=[0, 0, 0],
                hasCamera=True, camera=triple("カメラ（UE cm）"),
                cameraRotation=triple("カメラ回転（度）", rf"Pitch={NUMBER}\s+Yaw={NUMBER}\s+Roll={NUMBER}"),
                fov=float(fov[1]) if fov else 0, hasHit=hit is not None, hit=hit or [0, 0, 0],
                actor="", component="", asset=asset[0] if asset else "", engineVersion="",
                projectVersion="", build=field("版")[0], images=[], issueUrl="", metadata=metadata)


def png(file):
    if not file.exists():
        return None
    if file.is_symlink() or not 33 <= file.stat().st_size <= 32 * 1024 * 1024:
        raise ValueError("invalid PNG length")
    data = file.read_bytes()
    if not data.startswith(b"\x89PNG\r\n\x1a\n") or data[12:16] != b"IHDR":
        raise ValueError("invalid PNG header")
    w, h = struct.unpack_from(">II", data, 16)
    if not w or not h or max(w, h) > 16384 or w*h > 35840000:
        raise ValueError("invalid dimensions")
    return data


def stage(source, dest, project, map_path, offset):
    source = source.resolve(strict=True)
    dest = dest.resolve()
    if dest.exists() or dest == source or source in dest.parents:
        raise ValueError("choose a new destination outside the source")
    if not re.fullmatch(r"[\w-]{1,128}", project) or not re.fullmatch(r"/[\w/-]+", map_path):
        raise ValueError("invalid project key or map package")
    if not -720 <= offset <= 840:
        raise ValueError("expected a UTC offset in minutes")
    files = sorted(source.glob("*/メモ.txt"))
    if not 0 < len(files) <= 10000:
        raise ValueError("expected 1–10,000 child folders containing メモ.txt")
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp = dest.parent / (".part_" + uuid.uuid4().hex)
    (tmp / "images").mkdir(parents=True)
    (tmp / "inbox").mkdir()
    seen = set()
    notes = []
    for file in files:
        if file.parent.resolve().parent != source:
            raise ValueError("folder leaves the selected source")
        note = read_legacy(file, project, map_path, offset)
        if note["id"] in seen:
            raise ValueError("duplicate legacy ID; no files have been replaced")
        seen.add(note["id"])
        try:
            image = png(file.parent / "現場.png")
        except (OSError, ValueError):
            image = None
        if image:
            relative = "images/" + uuid.uuid5(NS, note["id"] + "/photo").hex + ".png"
            note["images"].append(relative)
            note["metadata"]["imageSha256"] = hashlib.sha256(image).hexdigest()
            free = shutil.disk_usage(tmp)
            if free.free - len(image) < free.total * .1:
                raise OSError("storage reserve")
            (tmp / relative).write_bytes(image)
        else:
            note["metadata"]["imageUnavailable"] = "true"
        notes.append(note)
    raw = json.dumps(dict(schemaVersion=1, notes=notes), ensure_ascii=False, allow_nan=False, indent=2)
    if len(raw.encode("utf8")) > 64 * 1024**2:
        raise ValueError("batch too large; split the source")
    (tmp / "inbox" / "notes.json").write_text(raw + "\n", encoding="utf8")
    tmp.rename(dest)
    return len(notes), sum(len(n["images"]) for n in notes)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--project", required=True, help="target namespace, normally the lower-case ProjectID without hyphens")
    parser.add_argument("--map", required=True, help="UE package, for example /Game/Maps/Courtyard")
    parser.add_argument("--utc-offset-minutes", type=int, required=True, help="offset at recording time, e.g. 540 for JST")
    args = parser.parse_args()
    n, m = stage(args.source, args.dest, args.project, args.map, args.utc_offset_minutes)
    print(f"Staged {n} notes, {m} images. Original files unchanged.")
