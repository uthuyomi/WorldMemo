#!/usr/bin/env python3
"""Produce two source-only ZIPs and SHA-256 sums from a clean, reviewed Git HEAD."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PLUGIN = "Plugins/WorldMemo/"
DIRECTORIES = frozenset((".github", "Config", "Content", "Docs", "Examples", "Plugins",
                         "Schema", "Source", "Tests", "Tools"))
ROOT_FILES = frozenset((".gitignore", ".gitattributes", "LICENSE", "WorldMemoLab.uproject",
                        "README.md", "README.ja.md", "AGENTS.md", "CONTRIBUTING.md",
                        "CHANGELOG.md", "SECURITY.md"))
SUFFIXES = frozenset((".md", ".ini", ".cpp", ".h", ".inl", ".cs", ".uplugin", ".py",
                     ".yml", ".yaml", ".json", ".svg", ".png", ".mp4", ".vtt", ".csv",
                     ".srt", ".txt"))
OMIT = frozenset(("binaries", "intermediate", "build", "deriveddatacache", ".vs", ".git",
                 "saved", "local", "__pycache__", "private-data"))


def git(*words):
    return subprocess.check_output(["git", *words], cwd=ROOT)


def check_path(name):
    path = PurePosixPath(name)
    if not path.parts or not name.isascii() or "\\" in name or ":" in name or ".." in path.parts \
            or path.is_absolute() or str(path) != name or any(not bit.rstrip(". ") or
            bit != bit.rstrip(". ") or bit.lower() in OMIT for bit in path.parts):
        raise ValueError("unexpected source path " + repr(name))
    if name in ROOT_FILES or name in {"Content/.gitkeep", "Tools/Measure-Gpu.ps1"}:
        return
    if path.parts[0] not in DIRECTORIES or path.suffix.lower() not in SUFFIXES:
        raise ValueError("review an unexpected source file " + name)
    if name.startswith("Plugins/") and not name.startswith(PLUGIN):
        raise ValueError("unexpected plugin")
    if path.suffix.lower() in (".png", ".mp4", ".csv") and not (
            name.startswith(("Docs/media/", "Docs/measurements/")) or name == PLUGIN+"Resources/Icon128.png"):
        raise ValueError("review media location " + name)


def collect(commit):
    items = {}
    folded = set()
    for record in git("ls-tree", "-rz", commit).split(b"\0"):
        if not record:
            continue
        info, path = record.split(b"\t", 1)
        mode, kind, oid = info.decode("ascii").split()
        if mode not in ("100644", "100755") or kind != "blob":
            raise ValueError("regular files only")
        name = path.decode("utf8")
        check_path(name)
        if name.casefold() in folded:
            raise ValueError("duplicate path")
        folded.add(name.casefold())
        items[name] = oid
    required = ROOT_FILES | {PLUGIN+"WorldMemo.uplugin", PLUGIN+"Resources/Icon128.png",
                            "Tools/check_install.py", "Docs/en/Install.md", "Docs/ja/Install.md", "Docs/en/Verification.md",
                            "Docs/ja/Verification.md", "Docs/media/worldmemo.mp4",
                            "Schema/worldmemo-v1.schema.json", "Examples/notes.json"}
    if required - items.keys():
        raise ValueError("missing project files " + ", ".join(sorted(required - items.keys())))
    return items


def build_zip(path, entries, stamp):
    # Explicitly set the timestamp, permissions and order. Local filesystem metadata stays out.
    with zipfile.ZipFile(path, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for member, content in sorted(entries.items()):
            meta = zipfile.ZipInfo(member, stamp)
            meta.create_system = 3
            meta.external_attr = (stat.S_IFREG | 0o644) << 16
            archive.writestr(meta, content, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(path) as archive:
        if len(archive.namelist()) != len(entries) or archive.testzip() is not None:
            raise ValueError("ZIP integrity check failed")
        for member, content in entries.items():
            if archive.read(member) != content:
                raise ValueError("ZIP comparison failed")
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=Path, help="a new directory on a volume with space")
    p.add_argument("--version", required=True, help="example 0.1.0-rc.1")
    args = p.parse_args()
    if not re.fullmatch(r"\d+\.\d+\.\d+(?:-rc\.\d+)?", args.version, re.ASCII):
        p.error("expected a version or candidate")
    if git("status", "--porcelain", "--untracked-files=normal").strip():
        p.error("review and commit the source tree first")
    commit = git("rev-parse", "HEAD").strip().decode()
    stamp = datetime.fromtimestamp(int(git("show", "-s", "--format=%ct", commit)), timezone.utc).timetuple()[:6]
    files = collect(commit)
    # git cat-file --batch keeps archive generation independent of local checkout conversion.
    data = {}
    batch = subprocess.run(["git", "cat-file", "--batch"], cwd=ROOT, check=True,
                           stdout=subprocess.PIPE, input=("".join(v+"\n" for v in files.values())).encode()).stdout
    offset = 0
    for name, oid in files.items():
        end = batch.index(b"\n", offset)
        actual, kind, size = batch[offset:end].decode().split()
        if actual != oid or kind != "blob" or int(size) > 64*1024*1024:
            raise ValueError("unexpected Git object")
        offset = end+1+int(size)
        data[name] = batch[end+1:offset]
        if batch[offset:offset+1] != b"\n":
            raise ValueError("truncated Git object")
        offset += 1
    if args.version.split("-")[0] != json.loads(data[PLUGIN+"WorldMemo.uplugin"])["VersionName"]:
        p.error("descriptor version mismatch")
    stem = "WorldMemo-"+args.version
    all_files = {stem+"/"+name: blob for name, blob in data.items()}
    plugin = {"WorldMemo/"+name[len(PLUGIN):]: blob for name, blob in data.items() if name.startswith(PLUGIN)}
    plugin["WorldMemo/LICENSE"] = data["LICENSE"]
    plugin["WorldMemo/Tools/check_install.py"] = data["Tools/check_install.py"]
    plugin["WorldMemo/INSTALL.md"] = (
        "# WorldMemo "+args.version+"\n\nCopy WorldMemo to YourProject/Plugins, enable WorldMemo in the .uproject, build the Editor target and restart.\n\n"
        "WorldMemo をプロジェクトの Plugins にコピーし、.uproject で有効化してから Editor ターゲットをビルドし、再起動します。\n\n"
        'Add to the Plugins array · Plugins 配列に追加　`{ "Name": "WorldMemo", "Enabled": true }`\n\n'
        "Optional offline check · 任意の配置検査　`python Tools/check_install.py --help`\n\n"
        "UE 5.6.1 · F8 → Ctrl+Enter → F7\n\n"
        "[English](https://github.com/uthuyomi/WorldMemo/blob/"+commit+"/Docs/en/Install.md) · "
        "[日本語](https://github.com/uthuyomi/WorldMemo/blob/"+commit+"/Docs/ja/Install.md)\n").encode("utf8")
    args.output.mkdir(parents=True, exist_ok=False)
    sums = []
    for label, entries in (("plugin-source", plugin), ("full-source", all_files)):
        name = stem+"-"+label+".zip"
        digest = build_zip(args.output/name, entries, stamp)
        sums.append(digest+"  "+name+"\n")
    (args.output/"SHA256SUMS.txt").write_bytes("".join(sums).encode("ascii"))
    print("Commit", commit)
    print("".join(sums), end="")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError, zipfile.BadZipFile) as error:
        sys.exit(str(error))
