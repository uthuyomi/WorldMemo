"""Local checks for source-only release construction. No Git account needed."""
import hashlib
from pathlib import Path
import tempfile
import unittest
import zipfile

from Tools import package_source as package


class SourcePackages(unittest.TestCase):
    def test_path_approval(self):
        for name in ("README.md", "Content/.gitkeep", "Plugins/WorldMemo/WorldMemo.uplugin",
                     "Plugins/WorldMemo/Resources/Icon128.png", "Docs/media/quick-ja.png",
                     "Docs/measurements/windows.csv", "Tools/Measure-Gpu.ps1", "Tests/test_tools.py"):
            package.check_path(name)
        for name in ("../README.md", "/Docs/unsafe.md", "Docs/../secret.txt", "Docs/any.png",
                     "Docs/Saved/log.txt", "Plugins/Other/Source/x.cpp", "Tools/.env", "Tools/unexpected.ps1",
                     "Content/map.umap", "Tests/record.sqlite", "Config//local.ini",
                     "Plugins/WorldMemo/Intermediate/temp.cpp", "Docs/path./x.md", "Tools/app.dll"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                package.check_path(name)

    def test_bytes_and_order(self):
        entries = {"WorldMemo/z.h": b"a\n", "WorldMemo/a.md": "点検\n".encode()}
        with tempfile.TemporaryDirectory() as base:
            first, second = Path(base)/"a.zip", Path(base)/"b.zip"
            date = (2026, 1, 2, 3, 4, 6)
            one = package.build_zip(first, entries, date)
            two = package.build_zip(second, dict(reversed(list(entries.items()))), date)
            self.assertEqual(one, two)
            self.assertEqual(one, hashlib.sha256(first.read_bytes()).hexdigest())
            with zipfile.ZipFile(first) as archive:
                self.assertEqual(archive.namelist(), sorted(entries))
            with self.assertRaises(FileExistsError):
                package.build_zip(first, entries, date)
