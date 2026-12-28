#!/usr/bin/env python3
"""Read a completed sample run and verify the persisted files outside Unreal Engine."""
import argparse
from contextlib import contextmanager
import csv
import hashlib
import json
from pathlib import Path
import sqlite3
import struct
import sys
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from Tools import inbox, recover  # noqa: E402

PROJECT = "7bb9bc10f5b74988ab66d86dae40b519"


def require(value, reason):
    if not value:
        raise ValueError(reason)


def check_messages(path, expected):
    lines = path.read_text(encoding="utf-8-sig").splitlines()
    failed = [line for line in lines if line.startswith("FAIL ")]
    require(not failed, "engine reported failed checks")
    missing = ["PASS "+name for name in expected if "PASS "+name not in lines]
    require(not missing, "missing engine checks " + ", ".join(missing))
    return len([l for l in lines if l.startswith("PASS ")])


def check_export(directory):
    archive = directory / "WorldMemo.zip"
    require(inbox.inspect(archive, PROJECT) == (1, 1, 0), "invalid bundle")
    with zipfile.ZipFile(archive) as bundle:
        require(bundle.testzip() is None, "archive CRC")
        for name in bundle.namelist():
            require(bundle.read(name) == (directory / name).read_bytes(), "ZIP versus standalone file")
    manifest = json.loads((directory/"notes.json").read_text(encoding="utf8"))
    note = manifest["notes"][0]
    require(note["hasHit"] and note["actor"] and note["asset"] and note["component"], "incomplete shot target")
    require(note["hasPlayer"] and note["hasCamera"] and note["fov"] > 0, "missing view")
    require(note["map"] == "/Engine/Maps/Entry" and note["category"] == "Architecture", "unexpected edit")
    text = (directory/"notes.md").read_text(encoding="utf8")
    require(all(value in text for value in (note["id"], note["body"], note["actor"],
            note["build"], note["images"][0], note["steps"],
            ", ".join(f"{x:.3f}" for x in note["camera"]),
            ", ".join(f"{x:.3f}" for x in note["hit"]))), "incomplete Markdown")
    with (directory/"notes.csv").open(encoding="utf8", newline="") as handle:
        rows = list(csv.DictReader(handle))
    require(len(rows) == 1 and rows[0]["body"] == note["body"]
            and json.loads(rows[0]["recordJson"]) == note, "CSV round trip")
    return note


@contextmanager
def open_store(base):
    """Inspect only a finished run. Never initiate journal recovery in place."""
    dbfile = (base/"worldmemo.sqlite").resolve(strict=True)
    for suffix in ("-journal", "-wal"):
        sidecar = Path(str(dbfile)+suffix)
        require(not sidecar.exists() or not sidecar.stat().st_size, "active or interrupted store")
    db = sqlite3.connect(dbfile.as_uri()+"?mode=ro&immutable=1", uri=True)
    try:
        db.execute("PRAGMA trusted_schema=OFF")
        require(db.execute("PRAGMA quick_check").fetchall()==[("ok",)], "integrity")
        require(db.execute("PRAGMA user_version").fetchone()==(2,), "store format")
        require(db.execute("SELECT project FROM settings").fetchall()==[(PROJECT,)], "test project")
        recover.check_marker_index(db)
        yield db
    finally:
        db.close()


def check_shutdown(root):
    """Check data after the caller has waited for the process to exit cleanly."""
    count = check_messages(root/"shutdown"/"result.txt", [
        "empty isolated store", "quick entry", "quick painted", "queued save", "queued markers"])
    base = root / "data" / PROJECT
    require(list((root/"data").glob("*/worldmemo.sqlite")) == [base/"worldmemo.sqlite"], "store count")
    with open_store(base) as db:
        rows = db.execute("SELECT id, rev, payload, trash FROM notes").fetchall()
        require(len(rows) == 1, "last-frame row count")
        uid, rev, payload, trash = rows[0]
        note = json.loads(payload, object_pairs_hook=inbox.unique)
        inbox.validate(('{"schemaVersion":1,"notes":[' + payload + ']}').encode(), PROJECT)
        require(note["id"] == uid and note["revision"] == rev == 1 and trash == 0, "last-frame revision")
        require(note["body"] == "終了直前の保存 / Last frame", "last-frame body")
        require(note["hasCamera"] and note["hasPlayer"] and not note["images"], "last-frame snapshot")
        require(db.execute("SELECT count(*) FROM media").fetchone() == (0,), "unexpected media")
    print(f"PASS {count} shutdown checks, final Unicode save, SQLite and markers")


def recovery_snapshot(root):
    """Compare the full logical store, including trash, media and revision history."""
    base = root / "data" / PROJECT
    with open_store(base) as db:
        require(db.execute("SELECT count(*) FROM notes WHERE trash=0").fetchone()==(1,), "fixture")
        require(not db.execute("SELECT name FROM sqlite_master WHERE name='scratch'").fetchone(),
                "uncommitted table survived")
        records = tuple(db.execute("SELECT * FROM notes ORDER BY id"))
        markers = tuple(db.execute("SELECT * FROM marker_points ORDER BY id"))
        media = tuple(db.execute("SELECT * FROM media ORDER BY path"))
    photos = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in (base/"images").iterdir()
              if p.is_file() and not p.is_symlink()}
    require(photos, "missing test photos")
    return records, markers, media, photos


def check_recovery(original, recovered):
    require(original.resolve()!=recovered.resolve(), "expected separate test runs")
    check_messages(original/"record"/"result.txt", ["export", "undo restores attachment"])
    check_messages(recovered/"reopen"/"result.txt", ["restart"])
    before = recovery_snapshot(original)
    require(before == recovery_snapshot(recovered), "recovered data does not match original")
    print(f"PASS restart, {len(before[0])} records including trash, {len(before[3])} photos, marker and media tables")


def check_run(root, reopen):
    report = root / "record"
    count = check_messages(report/"result.txt", ["offline host", "shortcut", "Japanese Slate text",
        "input blocked", "returned", "target", "capture", "edit", "export", "duplicate",
        "revisit grounded", "unsafe move refused", "guard remote pawn", "camera provenance",
        "capture failure still saves", "own UI excluded", "leave expanded view", "details action", "leave details",
        "detach saved", "undo restores attachment", "offset third-person view",
        "free view target", "free camera without pawn", "prior UI ownership preserved", "balanced input counters"])
    if reopen:
        count += check_messages(root/"reopen"/"result.txt", ["restart"])
    for title in ("court", "quick", "markers", "notebook", "compare", "expanded", "details"):
        with (report/(title+".png")).open("rb") as handle:
            head = handle.read(24)
        require(head.startswith(b"\x89PNG\r\n\x1a\n") and all(struct.unpack(">II", head[16:24])), "empty screenshot")
    base = root / "data" / PROJECT
    exports = list((base/"exports").glob("WorldMemo-*"))
    require(len(exports)==1, "expected one sample bundle")
    note = check_export(exports[0])
    with open_store(base) as db:
        records = db.execute("SELECT payload FROM notes WHERE trash=0").fetchall()
        require(len(records)==1, "active note count")
        current = json.loads(records[0][0])
        require(current["id"] == note["id"] and current["revision"] > note["revision"]
                and current["body"] == note["body"] and "柱" in current["body"], "revision or Unicode")
        inbox.validate(json.dumps({"schemaVersion":1, "notes":[current]}).encode(), PROJECT)
        require(len(current["images"])==2 and current["images"][0]==note["images"][0], "undo media")
        for name in current["images"]:
            inbox.check_dimensions((base/name).read_bytes(), name)
        require((base/note["images"][0]).read_bytes() == (exports[0]/note["images"][0]).read_bytes(), "changed original")
        trash = [json.loads(row[0]) for row in db.execute("SELECT payload FROM notes WHERE trash=1")]
        remote = [n for n in trash if n["metadata"].get("worldmemo.previewOf") == note["id"]]
        require(len(remote)==1 and remote[0]["hasPlayer"] and remote[0]["hasCamera"], "missing source view")
        free = [n for n in trash if n["body"] == "Free camera test"]
        require(len(free)==1 and not free[0]["hasPlayer"] and free[0]["hasCamera"]
                and abs(free[0]["fov"]-67)<.2, "missing free camera")
        require(any(n["body"] == "Fallback no image" and not n["images"] for n in trash), "fallback")
    print(f"PASS {count} engine checks, 7 screenshots, SQLite, images, JSON, Markdown, CSV and ZIP")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run_directory", type=Path, help="the sample Lab/<32-digit run id> folder after exit")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--recovered-from", type=Path, help="compare a recovered run to its original record run")
    mode.add_argument("--without-reopen", action="store_true", help="skip the second process result")
    mode.add_argument("--shutdown", action="store_true", help="check the last-frame save after a clean exit")
    args = parser.parse_args()
    try:
        if args.shutdown:
            check_shutdown(args.run_directory)
        elif args.recovered_from:
            check_recovery(args.recovered_from, args.run_directory)
        else:
            check_run(args.run_directory, not args.without_reopen)
    except (OSError, ValueError, IndexError, KeyError, TypeError, sqlite3.Error, zipfile.BadZipFile) as problem:
        sys.exit("Lab file check failed: "+str(problem))
