"""Prepare an interrupted transaction in a copy of the sample's own test store."""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import sys
import uuid


def prepare(lab, run, target=None):
    new_id = target or uuid.uuid4().hex
    if any(not re.fullmatch("[0-9a-f]{32}", k) for k in (run, new_id)):
        raise ValueError("invalid test identifier")
    source = lab.resolve(strict=True) / run / "data"
    candidates = list(source.glob("*/worldmemo.sqlite"))
    if len(candidates) != 1 or not (source.parent / "record/result.txt").is_file():
        raise ValueError("expected a Field Lab test result")
    db = candidates[0]
    if source.is_symlink() or db.is_symlink() or db.parent.is_symlink():
        raise ValueError("choose a local test run")
    root = source.parent.parent / new_id
    root.mkdir(exist_ok=False)
    before = hashlib.sha256(db.read_bytes()).digest()
    copy = root / "data" / db.parent.name / "worldmemo.sqlite"
    copy.parent.mkdir(parents=True)
    shutil.copyfile(db, copy)
    images = db.parent / "images"
    if images.is_dir() and not images.is_symlink():
        target_images = copy.parent / "images"
        target_images.mkdir()
        for f in images.iterdir():
            if not f.is_symlink() and f.is_file() and re.fullmatch(r"[0-9a-f]{32}\.(png|jpg)", f.name):
                shutil.copyfile(f, target_images / f.name)
    script = """
import os, sqlite3, sys
db = sqlite3.connect(sys.argv[1])
assert db.execute("pragma user_version").fetchone()[0] in (1, 2)
assert db.execute("select count(*) from notes where trash=0").fetchone()[0] == 1
db.execute("pragma journal_mode=delete")
db.execute("pragma synchronous=full")
db.execute("pragma cache_size=3")
db.execute("begin immediate")
db.execute("update notes set payload='incomplete',rev=999 where trash=0")
db.execute("create table scratch(v blob)")
db.executemany("insert into scratch values(zeroblob(8192))", [()] * 128)
os._exit(71)
"""
    result = subprocess.run([sys.executable, "-c", script, str(copy)], shell=False, timeout=30)
    if (result.returncode != 71 or Path(str(copy)+"-journal").stat().st_size <= 512
            or hashlib.sha256(copy.read_bytes()).digest() == before
            or hashlib.sha256(db.read_bytes()).digest() != before):
        raise RuntimeError("test precondition failed")
    return new_id


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lab", type=Path, help="sample Saved/Automation/Lab directory")
    parser.add_argument("run", help="completed record run id, editor closed")
    args = parser.parse_args()
    print("Start the sample with -WorldMemoLab=reopen -WorldMemoRun=" + prepare(args.lab, args.run))
