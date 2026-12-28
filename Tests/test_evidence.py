"""The sample can report a failed check even when the process exits successfully."""
from pathlib import Path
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
