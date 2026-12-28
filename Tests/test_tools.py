"""Offline contract tests. Run from the repository root with python -m unittest discover -s Tests."""
from contextlib import redirect_stdout
import hashlib
import io
import json
from pathlib import Path
import sqlite3
import tempfile
import unittest
from unittest.mock import patch
import os
import subprocess

from Tools import issue, migrate

ROOT = Path(__file__).resolve().parents[1]
SAMPLE = json.loads((ROOT/"Examples/notes.json").read_text("utf8"))["notes"][0]


class Exchange(unittest.TestCase):
    def test_schema_matches_producer(self):
        schema = json.loads((ROOT/"Schema/worldmemo-v1.schema.json").read_text("utf8"))
        fields = set(schema["$defs"]["note"]["required"])
        self.assertSetEqual(fields, set(SAMPLE))
        cpp = (ROOT/"Plugins/WorldMemo/Source/WorldMemoRuntime/Private/MemoJson.cpp").read_text("utf8")
        for key in fields:
            self.assertIn('TEXT("' + key + '")', cpp)

    def test_sample_schema(self):
        try:
            import jsonschema
        except ImportError:
            self.skipTest("install jsonschema to run the optional standards check")
        schema = json.loads((ROOT/"Schema/worldmemo-v1.schema.json").read_text("utf8"))
        validator = jsonschema.Draft202012Validator(schema, format_checker=jsonschema.FormatChecker())
        validator.validate(dict(schemaVersion=1, notes=[SAMPLE]))
        for patch in ({"id":"not-valid"}, {"body":" "}, {"severity":6}, {"images":["images/../private.png"]},
                      {"camera":[1,2]}, {"schemaVersion":2}, {"tags":["a","a"]}):
            self.assertFalse(validator.is_valid(dict(schemaVersion=1, notes=[{**SAMPLE, **patch}])))

    def test_no_editor_dependency_in_runtime(self):
        source = ROOT/"Plugins/WorldMemo/Source/WorldMemoRuntime"
        for file in source.rglob("*"):
            if file.suffix in (".cs", ".h", ".cpp"):
                contents = file.read_text("utf8")
                for dependency in ('"UnrealEd"', '"Editor.h"', '"LevelEditor"', '"HTTP"', '"Sockets"'):
                    self.assertNotIn(dependency, contents, file.name)

    def test_migration_is_repeatable_and_read_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            src = base / "input" / "example"
            src.mkdir(parents=True)
            text = src / "メモ.txt"
            text.write_text("""Field
段差
次の行
────────────────────
記録日時　2025/04/11  01:00:01
視線　画角 83.00°
版　0.1
プレイヤー中心（UE cm）　X=100 Y=2 Z=-60
カメラ（UE cm）　X=100 Y=2 Z=10
カメラ回転（度）　Pitch=0 Yaw=3 Roll=-1
識別名　fixture
""", encoding="utf-8-sig")
            digest = hashlib.sha256(text.read_bytes()).digest()
            notes = []
            for sub in ("one", "two"):
                dest = base/sub
                self.assertEqual(migrate.stage(src.parent,dest,"demo","/Game/Map",540), (1,0))
                note = json.loads((dest/"inbox/notes.json").read_text("utf8"))["notes"][0]
                self.assertEqual(note["body"], "段差\n次の行")
                self.assertEqual(note["createdUtc"], "2025-04-10T16:00:01.000Z")
                self.assertEqual(note["player"], [100,2,-60])
                self.assertFalse(note["hasHit"])
                self.assertSetEqual(set(note),set(SAMPLE))
                notes.append(note)
            self.assertEqual(notes[0], notes[1])
            self.assertEqual(digest, hashlib.sha256(text.read_bytes()).digest())
            with self.assertRaises(ValueError):
                migrate.stage(src.parent,base/"one","demo","/Game/Map",540)
            with self.assertRaises(ValueError):
                migrate.stage(src.parent,src/"output","demo","/Game/Map",540)


class Issues(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(":memory:")
        self.db.executescript("PRAGMA user_version=1; CREATE TABLE notes(id,rev,payload,previous,updated,trash);")
        self.uid = SAMPLE["id"]
        self.db.execute("INSERT INTO notes VALUES (?,?,?,NULL,'',0)",(self.uid,1,json.dumps(SAMPLE)))
        self.db.commit()
        self.sent = []
        self.repo = "example/level"
        self.url = "https://github.com/example/level/issues/42"

    def tearDown(self):
        self.db.close()

    def transport(self,repo,data):
        self.sent.append((repo,data))
        return self.url

    def post(self, **kw):
        params = {"transport":self.transport, "confirm":lambda _: "POST " + self.repo + " " + self.uid[:8]}
        params.update(kw)
        with redirect_stdout(io.StringIO()):
            return issue.submit(self.db,self.uid,self.repo,["bug"],**params)

    def test_preview_and_cancel(self):
        before = list(self.db.iterdump())
        self.post()
        self.post(send=True,confirm=lambda _: "")
        self.assertFalse(self.sent)
        self.assertEqual(list(self.db.iterdump()), before)

    def test_open_does_not_recover_a_pending_store_in_place(self):
        with tempfile.TemporaryDirectory() as tmp:
            dbfile = Path(tmp)/"worldmemo.sqlite"
            dbfile.write_bytes(b"do not modify")
            for suffix in ("-journal", "-wal", "-shm"):
                sidecar = Path(str(dbfile) + suffix)
                sidecar.write_bytes(b"pending")
                with self.subTest(suffix=suffix), patch("Tools.issue.sqlite3.connect") as connect:
                    for write in (False, True):
                        with self.assertRaisesRegex(ValueError, "recovery on a copy"):
                            issue.open_store(dbfile, write=write)
                    connect.assert_not_called()
                self.assertEqual(sidecar.read_bytes(), b"pending")
                sidecar.unlink()
            self.assertEqual(dbfile.read_bytes(), b"do not modify")

    def test_offline_preview_is_read_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"worldmemo.sqlite"
            snapshot = sqlite3.connect(path)
            try:
                self.db.backup(snapshot)
            finally:
                snapshot.close()
            before = path.read_bytes()
            db = issue.open_store(path)
            try:
                with redirect_stdout(io.StringIO()):
                    issue.submit(db, self.uid, self.repo)
                with self.assertRaises(sqlite3.OperationalError):
                    db.execute("UPDATE notes SET rev=5")
            finally:
                db.close()
            self.assertEqual(path.read_bytes(), before)

    def test_raw_edit_without_revision_change_invalidates_preview(self):
        def change(_):
            self.db.execute("UPDATE notes SET payload=?", (json.dumps(dict(SAMPLE, body="changed")),))
            self.db.commit()
            return "POST " + self.repo + " " + self.uid[:8]
        with self.assertRaisesRegex(RuntimeError, "changed"):
            self.post(send=True, confirm=change)
        self.assertFalse(self.sent)
        self.assertFalse(self.db.execute("SELECT name FROM sqlite_master WHERE name='worldmemo_issues'").fetchone())

    def test_retry_must_follow_an_attempt(self):
        with self.assertRaisesRegex(ValueError, "no pending attempt"):
            self.post(send=True, retry=True)
        self.assertFalse(self.sent)

    def test_marker_database_and_unknown_version(self):
        self.db.execute("PRAGMA user_version=2")
        self.post()
        self.db.execute("PRAGMA user_version=3")
        with self.assertRaises(ValueError):
            self.post(send=True)
        self.assertFalse(self.sent)

    def test_confirm_once(self):
        for _ in range(2):
            self.assertEqual(self.post(send=True),self.url)
        self.assertEqual(len(self.sent),1)
        data = self.sent[0][1]
        self.assertEqual(data["labels"],["bug"])
        self.assertNotIn("metadata",data["body"])
        self.assertIn("worldmemo:"+self.uid,data["body"])
        stored = self.db.execute("SELECT rev,payload FROM notes").fetchone()
        self.assertEqual(stored[0],2)
        self.assertEqual(json.loads(stored[1])["issueUrl"],self.url)

    def test_uncertain_result_requires_reconciliation(self):
        def lost(*_):
            raise TimeoutError()
        with self.assertRaises(TimeoutError):
            self.post(send=True,transport=lost)
        with self.assertRaises(RuntimeError):
            self.post(send=True)
        self.assertEqual(self.post(recover=self.url),self.url)
        self.assertFalse(self.sent)

    def test_retry_needs_new_confirmation(self):
        with self.assertRaises(TimeoutError):
            self.post(send=True,transport=lambda *_: (_ for _ in ()).throw(TimeoutError()))
        self.post(send=True,retry=True)
        self.assertFalse(self.sent)
        self.post(send=True,retry=True,confirm=lambda _: "RETRY "+self.repo+" "+self.uid[:8])
        self.assertEqual(len(self.sent),1)

    def test_no_switch_after_preview(self):
        def change(_):
            self.db.execute("UPDATE notes SET rev=2")
            self.db.commit()
            return "POST "+self.repo+" "+self.uid[:8]
        with self.assertRaises(RuntimeError):
            self.post(send=True,confirm=change)
        self.assertFalse(self.sent)

    def test_no_inherited_access_token_or_debug_output(self):
        keys = ("GITHUB_TOKEN", "GH_TOKEN", "GH_DEBUG", "GH_ENTERPRISE_TOKEN", "GITHUB_ENTERPRISE_TOKEN")
        dummy = "marker-for-transport-test-only"
        log = io.StringIO()
        with patch.dict(os.environ, dict.fromkeys(keys, dummy)), \
             patch("Tools.issue.shutil.which", return_value="gh"), \
             patch("Tools.issue.subprocess.run") as run, redirect_stdout(log):
            run.return_value = subprocess.CompletedProcess([], 0, json.dumps({"html_url": self.url}).encode())
            self.assertEqual(issue.submit(self.db, self.uid, self.repo, ["bug"], send=True,
                confirm=lambda _: "POST " + self.repo + " " + self.uid[:8]), self.url)
        args, opts = run.call_args
        self.assertEqual(run.call_count, 1)
        self.assertEqual(args[0][-3:], ["repos/" + self.repo + "/issues", "--input", "-"])
        self.assertEqual(opts["stderr"], subprocess.DEVNULL)
        self.assertIs(opts["shell"], False)
        self.assertFalse(set(keys).intersection(opts["env"]))
        self.assertNotIn(dummy, str(args) + opts["input"].decode() + log.getvalue())
        self.assertNotIn(dummy, "\n".join(self.db.iterdump()))

    def test_invalid_response_never_becomes_a_link(self):
        for destination in ("http://github.com/example/level/issues/1",
                            "https://github.com/example/other/issues/1", self.url + "?redirect=1"):
            with self.assertRaises(ValueError):
                issue.attach(self.db, self.uid, self.repo, destination)
        with patch("Tools.issue.shutil.which", return_value="gh"), \
             patch("Tools.issue.subprocess.run", return_value=subprocess.CompletedProcess([], 0, b"{}")):
            with self.assertRaisesRegex(RuntimeError, "issue marker"):
                self.post(send=True, transport=issue.api)
        with self.assertRaises(RuntimeError):
            self.post(send=True)
        self.assertFalse(self.sent)
        self.assertEqual(self.db.execute("SELECT rev FROM notes").fetchone(), (1,))

    def test_bad_destination(self):
        self.repo = "../org/repo"
        with self.assertRaises(ValueError):
            self.post(send=True)
        self.assertFalse(self.sent)


if __name__ == "__main__":
    unittest.main()
