"""The sample can report a failed check even when the process exits successfully."""
from contextlib import closing, redirect_stdout
import io
import json
from pathlib import Path
import sqlite3
import tempfile
import unittest

from Tests import check_lab


class EngineEvidence(unittest.TestCase):
    def test_requires_restart_and_rejects_partial_logs(self):
        with tempfile.TemporaryDirectory() as tmp:
            result = Path(tmp)/"result.txt"
            for lines in ("", "PASS open\n", "FAIL open\nrecovery-required", "FAIL timeout\nPASS restart\n"):
                with self.subTest(log=lines):
                    result.write_text(lines, encoding="utf-8-sig")
                    with self.assertRaises(ValueError):
                        check_lab.check_messages(result, ["restart"])
            result.write_text("PASS restart\n", encoding="utf8")
            self.assertEqual(check_lab.check_messages(result, ["restart"]), 1)

    def test_no_recovery_comparison_on_same_folder(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            with self.assertRaisesRegex(ValueError, "separate test runs"):
                check_lab.check_recovery(root, root)

    def test_must_not_open_pending_transaction(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            store = root/"data"/check_lab.PROJECT
            store.mkdir(parents=True)
            (store/"worldmemo.sqlite").write_bytes(b"unreadable")
            (store/"worldmemo.sqlite-journal").write_bytes(b"journal")
            with self.assertRaisesRegex(ValueError, "active or interrupted"):
                check_lab.recovery_snapshot(root)
            self.assertEqual((store/"worldmemo.sqlite-journal").read_bytes(), b"journal")


class LastFrameEvidence(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.report = self.root/"shutdown"/"result.txt"
        self.report.parent.mkdir()
        self.report.write_text("PASS empty isolated store\nPASS quick entry\nPASS quick painted\n"
                               "PASS queued save\nPASS queued markers\n", encoding="utf8")
        self.store = self.root/"data"/check_lab.PROJECT/"worldmemo.sqlite"
        self.store.parent.mkdir(parents=True)
        self.note = json.loads((Path(__file__).resolve().parents[1]/"Examples"/"notes.json").read_bytes())["notes"][0]
        self.note["body"] = "終了直前の保存 / Last frame"
        with closing(sqlite3.connect(self.store)) as db:
            db.executescript("PRAGMA user_version=2; CREATE TABLE settings(project); "
                             "CREATE TABLE notes(id, rev, payload, trash); CREATE TABLE media(path); "
                             "CREATE TABLE marker_points(id, map, x, y, z)")
            db.execute("INSERT INTO settings VALUES (?)", (check_lab.PROJECT,))
            db.execute("INSERT INTO notes VALUES (?,1,?,0)", (self.note["id"], json.dumps(self.note)))
            db.execute("INSERT INTO marker_points VALUES (?,?,?,?,?)",
                       (self.note["id"], self.note["map"], *self.note["player"]))
            db.commit()

    def test_final_commit_is_read_only_and_requires_complete_report(self):
        before = self.store.read_bytes()
        with redirect_stdout(io.StringIO()):
            check_lab.check_shutdown(self.root)
        self.assertEqual(before, self.store.read_bytes())
        self.report.write_text("PASS queued save\n", encoding="utf8")
        with self.assertRaisesRegex(ValueError, "missing engine checks"):
            check_lab.check_shutdown(self.root)

    def test_stale_or_deleted_text_cannot_pass_with_good_process_report(self):
        self.note["body"] = "stale"
        with closing(sqlite3.connect(self.store)) as db:
            db.execute("UPDATE notes SET payload=?", (json.dumps(self.note),))
            db.commit()
        with self.assertRaisesRegex(ValueError, "last-frame body"):
            check_lab.check_shutdown(self.root)
        with closing(sqlite3.connect(self.store)) as db:
            db.execute("UPDATE notes SET trash=1")
            db.commit()
        with self.assertRaisesRegex(ValueError, "last-frame revision"):
            check_lab.check_shutdown(self.root)
