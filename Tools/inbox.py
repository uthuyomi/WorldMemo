#!/usr/bin/env python3
"""Validate a WorldMemo export offline. Optionally prepare a fresh local inbox."""

import argparse
import datetime as dt
from functools import lru_cache
import json
import math
from pathlib import Path
import re
import shutil
import stat
import struct
import tempfile
import zipfile


MIB = 1024 ** 2
SCHEMA = Path(__file__).resolve().parents[1] / "Schema" / "worldmemo-v1.schema.json"
IMAGE = re.compile(r"images/(?!0{32}\.)[0-9a-f]{32}\.(png|jpg)")
AUX = {"notes.json": 64*MIB, "notes.csv": 256*MIB, "notes.md": 256*MIB, "missing-images.txt": 8*MIB}


def require(test, message):
    if not test:
        raise ValueError(message)


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, "duplicate JSON member")
        result[key] = value
    return result


def check_field(value, rule, name):
    """Validate the primitive constraints used by this version's published schema."""
    if "const" in rule:
        require(type(value) is int and value == rule["const"], name)
    kind = rule.get("type")
    if kind == "string":
        require(type(value) is str and "\x00" not in value, name)
        # Also respect the editor's UTF-16 budget on Windows.
        size = len(value.encode("utf-16-le")) // 2
        require(rule.get("minLength", 0) <= size <= rule.get("maxLength", 65536), name)
        if "pattern" in rule:
            require(re.search(rule["pattern"], value) is not None, name)
        if rule.get("format") == "date-time":
            require(value.endswith("Z") and "T" in value, name)
            dt.datetime.fromisoformat(value[:-1] + "+00:00")
    elif kind in ("number", "integer"):
        require(type(value) is int or (kind == "number" and type(value) is float), name)
        require(rule["minimum"] <= value <= rule["maximum"] and math.isfinite(value), name)
    elif kind == "boolean":
        require(type(value) is bool, name)
    elif kind == "array":
        require(type(value) is list and rule.get("minItems", 0) <= len(value) <= rule["maxItems"], name)
        for item in value:
            check_field(item, rule["items"], name)
        if rule.get("uniqueItems"):
            require(len(set(value)) == len(value), name)
    elif kind == "object":
        require(type(value) is dict and len(value) <= rule["maxProperties"], name)
        for key, item in value.items():
            check_field(key, rule["propertyNames"], name)
            check_field(item, rule["additionalProperties"], name)


@lru_cache(maxsize=1)
def record_spec():
    return json.loads(SCHEMA.read_text(encoding="utf-8"))["$defs"]["note"]


def validate(data, project=None):
    require(0 < len(data) <= 64*MIB, "manifest size")
    value = json.loads(data.decode("utf-8-sig"), object_pairs_hook=unique,
                       parse_constant=lambda _: require(False, "non-finite number"))
    require(type(value) is dict and type(value.get("schemaVersion")) is int
            and value["schemaVersion"] == 1, "unsupported envelope")
    notes = value.get("notes")
    require(type(notes) is list and 1 <= len(notes) <= 10000, "expected 1–10,000 records")
    spec = record_spec()
    seen, images = set(), set()
    for note in notes:
        require(type(note) is dict and set(spec["required"]) <= note.keys(), "incomplete record")
        for key, rule in spec["properties"].items():
            check_field(note[key], rule, key)
        if project is None:
            project = note["project"]
        require(note["project"] == project and re.fullmatch(r"[\w-]{1,128}", project), "wrong project")
        require(note["id"] not in seen and re.fullmatch(r"[0-9a-f]{32}", note["id"]), "duplicate or invalid id")
        require(dt.datetime.fromisoformat(note["updatedUtc"][:-1] + "+00:00") >=
                dt.datetime.fromisoformat(note["createdUtc"][:-1] + "+00:00"), "invalid timestamp order")
        seen.add(note["id"])
        for relative in note["images"]:
            require(IMAGE.fullmatch(relative), "unsafe image name")
            images.add(relative)
    return len(notes), images


def check_dimensions(data, name):
    require(16 <= len(data) <= 32*MIB, "image size")
    w = h = 0
    if name.endswith(".png"):
        require(data[:8] == b"\x89PNG\r\n\x1a\n" and data[8:16] == b"\x00\x00\x00\rIHDR", "PNG header")
        w, h = struct.unpack_from(">II", data, 16)
    else:
        require(data[:2] == b"\xff\xd8", "JPEG header")
        p = 2
        while p < len(data):
            require(data[p] == 255, "JPEG marker")
            while p < len(data) and data[p] == 255:
                p += 1
            require(p+3 <= len(data), "JPEG frame")
            marker = data[p]
            p += 1
            size = int.from_bytes(data[p:p+2], "big")
            require(size >= 2 and p+size <= len(data), "JPEG length")
            if marker in (0xc0, 0xc1, 0xc2):
                require(size >= 8, "JPEG dimensions")
                h, w = struct.unpack_from(">HH", data, p+3)
                break
            p += size
    require(0 < w <= 16384 and 0 < h <= 16384 and w*h <= 35840000, "image dimensions")


def inspect(source, project=None, stage=None, *, read_manifest=False):
    """Return counts or the validated bytes from the exact same input stream."""
    require(not (read_manifest and stage is not None), "choose read-only or staging mode")
    require(source.is_file() and not source.is_symlink(), "choose a regular file")
    if stage is not None:
        require(project, "--stage requires --project")
        require(not stage.exists() and not stage.is_symlink(), "choose a new staging folder")
    if source.suffix.lower() == ".json":
        require(source.stat().st_size <= 64*MIB, "manifest size")
        data = source.read_bytes()
        count, references = validate(data, project)
        if stage is not None:
            publish(stage, data, None, [])
        return data if read_manifest else (count, 0, len(references))
    require(source.suffix.lower() == ".zip" and source.stat().st_size <= 4*1024*MIB, "choose a JSON or ZIP export")
    with zipfile.ZipFile(source) as bundle:
        names = set()
        total = 0
        require(len(bundle.filelist) <= 65534, "too many archive entries")
        for info in bundle.infolist():
            name = info.filename
            require(info.orig_filename == name and name not in names and (name in AUX or IMAGE.fullmatch(name)),
                    "unexpected or duplicate archive path")
            require(stat.S_IFMT(info.external_attr >> 16) in (0, stat.S_IFREG), "non-regular archive member")
            require(info.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED) and not info.flag_bits & 1,
                    "unsupported compression or encryption")
            require(info.file_size <= AUX.get(name, 32*MIB), "oversized archive member")
            total += info.file_size
            require(total <= 4*1024*MIB, "archive size")
            names.add(name)
        require("notes.json" in names, "missing notes.json")
        data = bundle.read("notes.json")
        count, references = validate(data, project)
        media = names - AUX.keys()
        require(media <= references, "archive contains unrelated images")
        for name in media:
            check_dimensions(bundle.read(name), name)
        for name in (names & AUX.keys()) - {"notes.json"}:
            with bundle.open(name) as handle:
                while handle.read(MIB):
                    pass  # Streaming to EOF verifies the stored CRC without extracting anything.
        if stage is not None:
            publish(stage, data, bundle, sorted(media))
        return data if read_manifest else (count, len(media), len(references - names))


def publish(stage, data, bundle, names):
    stage.parent.mkdir(parents=True, exist_ok=True)
    free = shutil.disk_usage(stage.parent)
    size = len(data) + sum(bundle.getinfo(name).file_size for name in names)
    require(free.free - size >= free.total * .10, "storage reserve")
    with tempfile.TemporaryDirectory(dir=stage.parent, prefix=".inbox-") as temporary:
        root = Path(temporary) / "staged"
        (root / "inbox").mkdir(parents=True)
        (root / "images").mkdir()
        (root / "inbox" / "notes.json").write_bytes(data)
        for name in names:
            (root / name).write_bytes(bundle.read(name))
        require(not stage.exists() and not stage.is_symlink(), "destination changed")
        root.rename(stage)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--project", help="exact destination project key")
    parser.add_argument("--stage", type=Path, help="new folder to prepare, separate from any live store")
    args = parser.parse_args()
    try:
        count, copied, missing = inspect(args.source, args.project, args.stage)
    except (ValueError, TypeError, OverflowError, OSError, RuntimeError, zipfile.BadZipFile, struct.error) as e:
        parser.exit(1, "Rejected export. Check schema, project, paths and storage (" + type(e).__name__ + ").\n")
    print(f"{count} notes, {copied} bundled images, {missing} missing references.")


if __name__ == "__main__":
    main()
