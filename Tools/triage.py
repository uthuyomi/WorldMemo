#!/usr/bin/env python3
"""Read selected evidence from a validated export. No DB access, extraction, network or AI."""
import argparse
from collections import Counter
import json
from pathlib import Path
import struct
import sys
import zipfile

if __package__:
    from . import inbox
else:
    import inbox


def point(note):
    if note["hasPlayer"] and "worldmemo.previewOf" not in note["metadata"]:
        return "player", note["player"]
    if note["hasCamera"]:
        return "camera", note["camera"]
    return None, None


def evidence(note, include_text):
    basis, position = point(note)
    row = {k: note[k] for k in ("id", "revision", "map", "build", "status", "severity", "category", "updatedUtc")}
    row.update(origin=basis, xyzCm=position, markerCm=note["hit"] if note["hasHit"] else position,
               imageReferences=len(note["images"]))
    if include_text:
        row["untrustedEvidence"] = {k: note[k] for k in (
            "body", "steps", "target", "level", "actor", "component", "asset", "images", "tags")}
        if note["hasCamera"]:
            row.update(cameraCm=note["camera"], rotationDeg=note["cameraRotation"], fovDeg=note["fov"] or None)
        if note["hasPlayer"]:
            row["playerCm"] = note["player"]
        if note["hasHit"]:
            row["hitCm"] = note["hit"]
        if "worldmemo.previewOf" in note["metadata"]:
            row["previewOf"] = note["metadata"]["worldmemo.previewOf"]
    return row


def review(source, *, project=None, map_name=None, status=None, tag=None, uid=None,
           min_severity=0, offset=0, limit=20, include_text=False):
    if not (0 <= offset <= 10000 and 1 <= limit <= 100 and 0 <= min_severity <= 5):
        raise ValueError("expected offset 0–10000, limit 1–100 and severity 0–5")
    data = inbox.inspect(source, project, read_manifest=True)
    records = json.loads(data.decode("utf-8-sig"), object_pairs_hook=inbox.unique)["notes"]
    selected = [n for n in records
                if (not map_name or n["map"] == map_name)
                and (not status or n["status"] in status)
                and (not tag or tag.casefold() in {t.casefold() for t in n["tags"]})
                and (not uid or uid == n["id"])
                and n["severity"] >= min_severity]
    selected.sort(key=lambda n: (n["map"], n["build"], -n["severity"], n["id"]))
    page = selected[offset:offset+limit]
    return dict(project=records[0]["project"], sourceRecords=len(records), matched=len(selected),
                statusCounts=dict(sorted(Counter(n["status"] for n in selected).items())),
                offset=offset, nextOffset=offset+limit if offset+limit < len(selected) else None,
                records=[evidence(n, include_text) for n in page])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path, help="notes.json or WorldMemo.zip")
    p.add_argument("--project", help="assert the expected project key")
    p.add_argument("--map", dest="map_name", help="exact package name")
    p.add_argument("--status", action="append", help="exact status (repeat for OR)")
    p.add_argument("--tag", help="whole tag, ignoring case")
    p.add_argument("--id", dest="uid", help="one exact memo ID")
    p.add_argument("--min-severity", type=int, default=0, choices=range(6))
    p.add_argument("--offset", type=int, default=0)
    p.add_argument("--limit", type=int, default=20, help="1–100")
    p.add_argument("--include-text", action="store_true", help="include untrusted text, image paths and view")
    args = p.parse_args()
    try:
        result = review(**vars(args))
    except (ValueError, TypeError, KeyError, OverflowError, OSError, RuntimeError, zipfile.BadZipFile, struct.error) as err:
        p.exit(1, f"Review stopped. Check filters, input and schema ({type(err).__name__}).\n")
    # One JSON document, with Unicode controls escaped even on a terminal.
    sys.stdout.write(json.dumps(result, ensure_ascii=True, allow_nan=False, indent=2)+"\n")


if __name__ == "__main__":
    main()
