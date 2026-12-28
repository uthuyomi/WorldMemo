"""Offline checks for the guides and release assets, including exact case on Windows."""
import json
from pathlib import Path
import re
import struct
import unittest
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
GUIDES = {"Install", "Guide", "API", "Data", "GitHub", "Agents", "Design", "Verification"}


class Documentation(unittest.TestCase):
    def test_matching_guides(self):
        for language in ("ja", "en"):
            page_names = {p.stem for p in (ROOT/"Docs"/language).glob("*.md")}
            self.assertTrue(GUIDES <= page_names, sorted(GUIDES-page_names))
            readme = ROOT/("README.ja.md" if language=="ja" else "README.md")
            index = readme.read_text(encoding="utf8")
            for guide in GUIDES:
                self.assertIn(f"Docs/{language}/{guide}.md", index)

    def test_relative_links(self):
        for page in (*ROOT.glob("*.md"), *(ROOT/"Docs").rglob("*.md"), *(ROOT/".github").rglob("*.md")):
            links = re.findall(r'\]\(([^)\s]+)\)',page.read_text(encoding="utf8"))
            for href in links:
                url = urlsplit(href)
                if url.scheme in {"https", "mailto"} or not url.path:
                    continue
                with self.subTest(page=str(page.relative_to(ROOT)), href=href):
                    self.assertFalse(url.scheme or url.netloc or url.path.startswith("/"))
                    target = (page.parent/unquote(url.path)).resolve()
                    self.assertTrue(target.is_relative_to(ROOT) and target.exists(), str(target))
                    # GitHub and Linux resolve names case-sensitively.
                    current = page.parent
                    for part in unquote(url.path).split("/"):
                        if part == "..":
                            current = current.parent
                        elif part and part != ".":
                            self.assertIn(part, {p.name for p in current.iterdir()})
                            current = current/part

    def test_descriptors_and_media(self):
        plug = ROOT/"Plugins"/"WorldMemo"
        plugin = json.loads((plug/"WorldMemo.uplugin").read_text(encoding="utf8"))
        project = json.loads((ROOT/"WorldMemoLab.uproject").read_text(encoding="utf8"))
        self.assertIn("WorldMemo", [p["Name"] for p in project["Plugins"] if p.get("Enabled")])
        self.assertEqual({m["Name"]:m["Type"] for m in plugin["Modules"]},
                         {"WorldMemoRuntime":"Runtime", "WorldMemoEditor":"Editor"})
        folder = ROOT/"Docs"/"media"
        for path in (plug/"Resources"/"Icon128.png",
                     *(folder/(page+"-"+language+".png") for page in ("notebook","quick")
                       for language in ("en","ja"))):
            with path.open("rb") as f:
                header = f.read(24)
            self.assertEqual(header[:8], b"\x89PNG\r\n\x1a\n")
            size = struct.unpack(">II",header[16:])
            if path.name=="Icon128.png":
                self.assertEqual(size, (128,128))
            else:
                self.assertGreaterEqual(size[0], 960)
                self.assertGreaterEqual(size[1], 540)
        with (folder/"worldmemo.mp4").open("rb") as film:
            self.assertEqual(film.read(8)[4:8], b"ftyp")
        starts = []
        for language in ("en","ja"):
            captions = (folder/("worldmemo."+language+".vtt")).read_text(encoding="utf8")
            self.assertTrue(captions.startswith("WEBVTT"))
            intervals = [line for line in captions.splitlines() if " --> " in line]
            self.assertGreater(len(intervals), 3)
            starts.append(intervals)
        self.assertEqual(*starts)


if __name__ == "__main__":
    unittest.main()
