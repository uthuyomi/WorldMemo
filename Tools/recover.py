#!/usr/bin/env python3
"""Recover a closed, trusted WorldMemo store to a fresh storage base. Never edit the source."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import shutil
import sqlite3
import stat
import tempfile

if __package__:
    from . import inbox
else:
    import inbox

DB = "worldmemo.sqlite"


def require(test, message):
    if not test:
        raise ValueError(message)


def link(path):
    return (path.is_symlink() or (path.exists() and
            getattr(path.lstat(), "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT != 0))


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024*1024), b""):
            h.update(chunk)
    return h.digest()


def snapshot_files(store, backup):
    require(store.is_dir() and not link(store), "select a regular store directory")
    if backup is not None:
        require(re.fullmatch(r"[0-9a-f]{32}\.sqlite", backup), "expected a backup file name")
        require(not link(store / "backups"), "backup link")
        database = store / "backups" / backup
    else:
        database = store / DB
    require(database.is_file() and not link(database), "missing database or unexpected link")
    require(not Path(str(database)+"-wal").exists() and not Path(str(database)+"-shm").exists(),
            "unsupported WAL or still active")
    files = [(database, DB)]
    journal = Path(str(database)+"-journal")
    if journal.exists() or journal.is_symlink():
        require(journal.is_file() and not link(journal), "unexpected journal")
        files.append((journal, DB+"-journal"))
    return files


def check_marker_index(db):
    """Validate the v2 derived index against current record snapshots."""
    if db.execute("PRAGMA user_version").fetchone() == (1,):
        return
    expected_count = 0
    for row in db.execute("SELECT n.payload,m.id,m.map,m.x,m.y,m.z FROM notes n "
                          "LEFT JOIN marker_points m ON n.id=m.id"):
        payload, uid, area, x, y, z = row
        note = json.loads(payload)
        point = None
        if note.get("map"):
            if note.get("hasHit"):
                point = note["hit"]
            elif note.get("hasPlayer") and "worldmemo.previewOf" not in note.get("metadata", {}):
                point = note["player"]
            elif note.get("hasCamera"):
                point = note["camera"]
        if point is None:
            require(uid is None, "unexpected marker")
            continue
        require(uid == note["id"] and area == note["map"]
                and all(isinstance(v, (int, float)) and math.isclose(v, ref, rel_tol=1e-13, abs_tol=1e-6)
                        for v, ref in zip((x,y,z), point)), "marker index mismatch")
        expected_count += 1
    require(db.execute("SELECT count(*) FROM marker_points").fetchone()[0]==expected_count, "orphan marker")


def inspect_copy(database, project):
    db = sqlite3.connect(database.resolve(strict=True).as_uri()+"?mode=rw", uri=True)
    count, active, images = 0, 0, set()
    try:
        db.execute("PRAGMA trusted_schema=OFF")
        # First read asks the native SQLite pager to roll back any hot journal on this copy.
        require(db.execute("PRAGMA user_version").fetchone() in ((1,), (2,)), "unknown database version")
        require(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)], "integrity check failed")
        require(db.execute("SELECT project FROM settings").fetchall() == [(project,)], "wrong project")
        for uid, version, raw, previous, trash in db.execute("SELECT id,rev,payload,previous,trash FROM notes"):
            require(trash in (0, 1), "invalid trash flag")
            for payload in (raw, previous):
                if payload is None:
                    continue
                record = json.loads(payload, object_pairs_hook=inbox.unique)
                require(record.get("id") == uid, "record id mismatch")
                batch = ('{"schemaVersion":1,"notes":[' + payload + ']}').encode("utf-8")
                _, references = inbox.validate(batch, project)
                images.update(references)
            require(raw is not None and json.loads(raw)["revision"] == version, "revision mismatch")
            count += 1
            active += not trash
        check_marker_index(db)
        require(db.execute("PRAGMA journal_mode=DELETE").fetchone() == ("delete",), "unexpected journal mode")
    finally:
        db.close()
    require(not Path(str(database)+"-journal").exists(), "unresolved rollback journal")
    return count, active, images


def recover(store, base, backup=None, omit_images=False):
    require(not link(store) and not link(base), "no links")
    store = store.resolve(strict=True)
    project = store.name
    require(re.fullmatch(r"[\w-]{1,128}", project), "select the project key folder")
    files = snapshot_files(store, backup)
    base = base.resolve()
    require(base != store and store not in base.parents and not base.exists(), "choose a new base outside the source")
    if not omit_images:
        folder = store / "images"
        require(not link(folder), "images link")
        if folder.is_dir():
            for path in folder.iterdir():
                name = "images/" + path.name
                if inbox.IMAGE.fullmatch(name):
                    require(path.is_file() and not link(path) and 0 < path.stat().st_size <= 32*inbox.MIB,
                            "invalid image path or size")
                    files.append((path, name))
    base.parent.mkdir(parents=True, exist_ok=True)
    reserve = shutil.disk_usage(base.parent)
    required = sum(file.stat().st_size for file, _ in files) + 16*inbox.MIB
    require(reserve.free - required >= reserve.total*.10, "insufficient storage reserve")
    with tempfile.TemporaryDirectory(dir=base.parent, prefix=".recovery-") as scratch:
        dest = Path(scratch) / "base" / project
        (dest / "images").mkdir(parents=True)
        before = {}
        for source, name in files:
            check = digest(source)
            shutil.copyfile(source, dest / name)
            require(digest(dest / name) == check, "copy verification failed")
            if not name.startswith("images/"):
                before[source] = check
        count, active, referenced = inspect_copy(dest / DB, project)
        missing = sum(not (dest / name).is_file() for name in referenced)
        require(all(digest(file) == before.get(file) for file, _ in snapshot_files(store, backup))
                and len(snapshot_files(store, backup)) == len(before), "source changed during recovery")
        require(not base.exists() and not base.is_symlink(), "destination changed")
        dest.parent.rename(base)
    return count, active, missing


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("store", type=Path, help="closed local directory named after its project key")
    p.add_argument("new_base", type=Path, help="new, nonexistent storage base outside the source")
    p.add_argument("--backup", help="restore the named backups/*.sqlite snapshot instead of the active database")
    p.add_argument("--omit-images", action="store_true", help="leave references intact without copying files")
    args = p.parse_args()
    try:
        total, active, missing = recover(args.store, args.new_base, args.backup, args.omit_images)
    except (ValueError, sqlite3.Error, OSError, TypeError, RuntimeError, KeyError, OverflowError) as e:
        p.exit(1, "Recovery stopped. Check the closed store and backup. " +
               (str(e) if type(e) is ValueError else type(e).__name__) + "\n")
    print(f"Verified {total} records, {active} active, {missing} missing images. Set Storage Root to the new base.")


if __name__ == "__main__":
    main()
