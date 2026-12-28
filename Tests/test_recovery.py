import json
from pathlib import Path
import shutil
import sqlite3
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from Tools import recover


class Recovery(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        note = json.loads((Path(__file__).resolve().parents[1] / "Examples/notes.json").read_bytes())["notes"][0]
        self.store = self.root / note["project"]
        self.store.mkdir()
        self.dest = self.root / "recovered"
        self.file = self.store / "worldmemo.sqlite"
        self.db = sqlite3.connect(self.file)
        try:
            self.db.executescript("PRAGMA user_version=1; CREATE TABLE settings(project); "
                                  "CREATE TABLE notes(id,rev,payload,previous,trash)")
            self.db.execute("INSERT INTO settings VALUES (?)", (note["project"],))
            self.db.execute("INSERT INTO notes VALUES (?,?,?,NULL,0)", (note["id"],note["revision"],json.dumps(note)))
            self.db.commit()
        finally:
            self.db.close()
        space = patch.object(recover.shutil, "disk_usage", return_value=SimpleNamespace(total=10**9, free=8*10**8))
        space.start()
        self.addCleanup(space.stop)

    def test_indexed_store_consistency(self):
        with sqlite3.connect(self.file) as db:
            db.executescript("PRAGMA user_version=2; CREATE TABLE marker_points(id PRIMARY KEY,map,x,y,z)")
            note = json.loads(db.execute("SELECT payload FROM notes").fetchone()[0])
            db.execute("INSERT INTO marker_points VALUES(?,?,?,?,?)", (note["id"],note["map"],*note["player"]))
        db.close()
        self.assertEqual(recover.recover(self.store, self.dest), (1, 1, 0))
        with sqlite3.connect(self.file) as db:
            db.execute("UPDATE marker_points SET z=z+500")
        db.close()
        with self.assertRaisesRegex(ValueError,"marker index mismatch"):
            recover.recover(self.store, self.root/"second")

    def test_unknown_version(self):
        with sqlite3.connect(self.file) as db:
            db.execute("PRAGMA user_version=10")
        db.close()
        with self.assertRaisesRegex(ValueError,"unknown database version"):
            recover.recover(self.store, self.dest)

    def test_new_location_only(self):
        before = self.file.read_bytes()
        self.assertEqual(recover.recover(self.store, self.dest), (1, 1, 0))
        self.assertTrue((self.dest / self.store.name / self.file.name).is_file())
        with self.assertRaises(ValueError):
            recover.recover(self.store, self.dest)
        self.assertEqual(before, self.file.read_bytes())

    def test_bad_copy_and_bad_destination(self):
        with self.assertRaises(ValueError):
            recover.recover(self.store, self.store / "nested")
        with self.assertRaises(ValueError):
            recover.recover(self.store, self.dest, "../other.sqlite")
        self.file.write_bytes(b"invalid database")
        with self.assertRaises(sqlite3.DatabaseError):
            recover.recover(self.store, self.dest)
        self.assertFalse(self.dest.exists())

    def test_snapshot_restores_without_active_db(self):
        backup = "ab"*16 + ".sqlite"
        (self.store / "backups").mkdir()
        shutil.copyfile(self.file, self.store / "backups" / backup)
        self.file.write_bytes(b"broken")
        self.assertEqual(recover.recover(self.store, self.dest, backup), (1, 1, 0))
        self.assertEqual(self.file.read_bytes(), b"broken")


if __name__ == "__main__":
    unittest.main()
