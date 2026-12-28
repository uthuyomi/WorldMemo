"""Regression tests for the offline install diagnostic. No actual engine required."""
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import tempfile
import unittest

from Tools import check_install as setup

ROOT = Path(__file__).resolve().parents[1]


class CheckInstall(unittest.TestCase):
    def put(self, file, data=b"mock"):
        file.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(data, dict):
            data = json.dumps(data, ensure_ascii=False).encode("utf-8-sig")
        file.write_bytes(data)
        return file

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)/"UE test"
        self.engine = self.root/"Engine"
        self.project = self.root.parent/"作業用 copy"/"Sample.uproject"
        self.descriptor = {"Modules":[{"Name":"Host"}], "EngineAssociation":"5.6",
                           "Plugins":[{"Name":"WorldMemo","Enabled":True}]}
        self.put(self.project, self.descriptor)
        self.plugin = self.project.parent/"Plugins/WorldMemo"
        self.uplugin = self.put(self.plugin/"WorldMemo.uplugin",
                                (ROOT/"Plugins/WorldMemo/WorldMemo.uplugin").read_bytes())
        for name in setup.MODULES:
            self.put(self.plugin/"Source"/name/(name+".Build.cs"))
        self.version = self.put(self.engine/"Build/Build.version",
                                {"MajorVersion":5, "MinorVersion":6, "PatchVersion":1})
        self.sqlite = self.put(self.engine/"Plugins/Runtime/Database/SQLiteCore/SQLiteCore.uplugin")
        path = Path("Binaries/Win64/UnrealEditor.modules")
        self.put(self.engine/path, {"BuildId":"fixture"})
        self.manifest = {"BuildId":"fixture","Modules":{}}
        for name in setup.MODULES:
            filename = "UnrealEditor-"+name+".dll"
            self.manifest["Modules"][name] = filename
            self.put(self.plugin/path.parent/filename)
        self.index = self.put(self.plugin/path, self.manifest)

    def codes(self, mode="source"):
        return [code for _,code,_ in setup.inspect(self.project, self.root, mode)]

    def test_source_and_blueprint_editor(self):
        self.assertEqual(self.codes(), [])
        self.assertEqual(self.codes("editor"), [])
        del self.descriptor["Modules"]
        self.put(self.project, self.descriptor)
        self.assertEqual(self.codes(), ["target"])
        self.assertEqual(self.codes("editor"), [])
        self.manifest["BuildId"] = "different"
        self.put(self.index, self.manifest)
        self.assertEqual(self.codes("editor"), ["build-id"])

    def test_nested_disabled_and_duplicate(self):
        self.descriptor["Plugins"][0]["Enabled"] = False
        self.put(self.project, self.descriptor)
        self.put(self.engine/"Plugins/Marketplace/WorldMemo/WorldMemo.uplugin")
        self.sqlite.unlink()
        self.assertEqual(self.codes(), ["enable", "duplicate", "sqlite"])
        self.put(self.plugin/"WorldMemo/WorldMemo.uplugin")
        self.uplugin.unlink()
        self.assertEqual(self.codes(), ["enable", "nested"])

    def test_missing_and_unexpected_binaries(self):
        self.manifest["Modules"]["WorldMemoEditor"] = "../different.dll"
        self.put(self.index, self.manifest)
        self.assertEqual(self.codes("editor"), ["dll"])
        self.index.unlink()
        self.assertEqual(self.codes("editor"), ["manifest"])
        self.assertEqual(self.codes(), [])
        (self.plugin/"Source/WorldMemoRuntime/WorldMemoRuntime.Build.cs").unlink()
        self.assertEqual(self.codes(), ["source"])

    def test_json_output_no_paths_or_descriptor_text(self):
        self.put(self.project, b'not JSON private-text')
        buf = io.StringIO()
        with redirect_stdout(buf):
            status = setup.main([str(self.project), "--engine", str(self.root), "--json"])
        self.assertEqual(status, 1)
        result = json.loads(buf.getvalue())
        self.assertFalse(result["ok"])
        self.assertEqual(result["checks"],
                         [{"level":"ERROR","code":"descriptor","role":"uproject"}])
        self.assertNotIn("private-text", buf.getvalue())
        self.assertNotIn("Sample.uproject", buf.getvalue())

    def test_unverified_version_is_a_warning(self):
        self.put(self.version, {"MajorVersion":5,"MinorVersion":7,"PatchVersion":0})
        result = setup.inspect(self.project, self.root, "source")
        self.assertEqual(result, [("WARN","version",""), ("WARN","association","")])
        self.assertEqual(setup.inspect(self.project, None, "source"), [("ERROR","engine","")])


if __name__ == "__main__":
    unittest.main()
