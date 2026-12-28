import json
from pathlib import Path
from types import SimpleNamespace
import sqlite3
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile
import zlib

from Tools import inbox

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Examples/notes.json"
PICTURE = "images/" + "ab"*16 + ".png"


def png():
    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))
    header = struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(b"\0\x36\x78\xaf")) + chunk(b"IEND", b""))


class Inbox(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.target = self.root / "review"
        self.archive = self.root / "export.zip"
        self.data = json.loads(SOURCE.read_text(encoding="utf-8"))
        self.row = self.data["notes"][0]
        self.project = self.row["project"]
        self.row["images"] = [PICTURE]

    def bundle(self, media=None):
        with zipfile.ZipFile(self.archive, "w") as z:
            z.writestr("notes.json", json.dumps(self.data).encode("utf-8"))
            z.writestr("notes.md", "# Example")
            for key, value in (media if media is not None else {PICTURE: png()}).items():
                z.writestr(key, value)

    def test_stage_fresh_only(self):
        self.bundle()
        free = SimpleNamespace(total=1000000000, free=999000000)
        with patch.object(inbox.shutil, "disk_usage", return_value=free):
            self.assertEqual(inbox.inspect(self.archive, self.project, self.target), (1, 1, 0))
        self.assertEqual((self.target / PICTURE).read_bytes(), png())
        self.assertFalse((self.target / "notes.md").exists())
        received = json.loads((self.target / "inbox/notes.json").read_bytes())
        self.assertEqual(received, self.data)
        with self.assertRaises(ValueError):
            inbox.inspect(self.archive, self.project, self.target)

    def test_missing_reference_is_reported(self):
        self.bundle({})
        self.assertEqual(inbox.inspect(self.archive), (1, 0, 1))
        self.assertFalse(self.target.exists())

    def test_reject_unexpected_paths(self):
        for path in ("../escape", "images/../other", "/etc/file", "sub/note.txt", "images/" + "c"*32 + ".png"):
            with self.subTest(path=path):
                self.bundle({path: png()})
                with self.assertRaises(ValueError):
                    inbox.inspect(self.archive, self.project, self.target)
                self.assertFalse(self.target.exists())

    def test_no_link_or_image_bomb(self):
        info = zipfile.ZipInfo(PICTURE)
        info.external_attr = 0o120777 << 16
        self.bundle({info: png()})
        with self.assertRaises(ValueError):
            inbox.inspect(self.archive)
        bad = png()[:16] + struct.pack(">II", 9500, 9500) + png()[24:]
        self.bundle({PICTURE: bad})
        with self.assertRaises(ValueError):
            inbox.inspect(self.archive)

    def test_invalid_record_fields(self):
        for key, value in (("severity", True), ("status", 4), ("images", ["../../file"]),
                           ("body", " "), ("id", "a"*32+"\n"), ("camera", [0, 1, 1e30]),
                           ("metadata", {"x": 90}), ("tags", ["a", "a"]), ("revision", 0.1)):
            with self.subTest(field=key):
                old = self.row[key]
                self.row[key] = value
                with self.assertRaises(ValueError):
                    inbox.validate(json.dumps(self.data).encode())
                self.row[key] = old
        with self.assertRaises(ValueError):
            inbox.validate(SOURCE.read_bytes(), "wrong-key")
        with self.assertRaises(ValueError):
            inbox.validate(b'{"schemaVersion":1,"notes":[],"notes":[]}')

    def test_missing_reserve(self):
        self.bundle()
        free = SimpleNamespace(total=1000, free=1)
        with patch.object(inbox.shutil, "disk_usage", return_value=free):
            with self.assertRaises(ValueError):
                inbox.inspect(self.archive, self.project, self.target)
        self.assertFalse(self.target.exists())

    def test_jpeg_header(self):
        data = bytes.fromhex("ff d8 ff e0 00 04 41 41 ff c0 00 0b 08 00 09 00 08 01 01 11 00 ff d9")
        inbox.check_dimensions(data, "test.jpg")
        with self.assertRaises(ValueError):
            inbox.check_dimensions(data[:14] + bytes.fromhex("ff ff ff ff") + data[18:], "test.jpg")


class Journal(unittest.TestCase):
    def test_abrupt_worker_exit_rolls_back(self):
        # An independent SQLite rollback-journal check in a disposable database.
        # The child exits on its own before COMMIT. It never targets a live process.
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "recovery.sqlite"
            db = sqlite3.connect(path)
            try:
                db.execute("CREATE TABLE notes(id INTEGER PRIMARY KEY, payload TEXT)")
                db.execute("INSERT INTO notes VALUES (1,'saved')")
                db.commit()
            finally:
                db.close()
            child = """
import os, sqlite3, sys
db = sqlite3.connect(sys.argv[1])
db.execute("PRAGMA journal_mode=DELETE")
db.execute("PRAGMA synchronous=FULL")
db.execute("PRAGMA cache_size=3")
db.execute("BEGIN IMMEDIATE")
db.execute("UPDATE notes SET payload='interrupted' WHERE id=1")
db.executemany("INSERT INTO notes(payload) VALUES (?)", [('x'*8192,)]*60)
os._exit(71)
"""
            process = subprocess.run([sys.executable, "-c", child, str(path)], timeout=20, shell=False)
            self.assertEqual(process.returncode, 71)
            self.assertGreater(Path(str(path) + "-journal").stat().st_size, 512)
            db = sqlite3.connect(path)
            try:
                self.assertEqual(db.execute("PRAGMA integrity_check").fetchone()[0], "ok")
                self.assertEqual(db.execute("SELECT * FROM notes").fetchall(), [(1, "saved")])
            finally:
                db.close()
