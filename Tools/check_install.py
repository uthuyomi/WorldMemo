#!/usr/bin/env python3
"""Read-only, offline installation checks for the standard Win64 project layout."""
import argparse
import json
import os
from pathlib import Path
import sys


MODULES = {"WorldMemoRuntime": "Runtime", "WorldMemoEditor": "Editor"}
HELP = {
    "project": ("Choose the .uproject file.", "対象プロジェクトの .uproject を指定してください。"),
    "descriptor": ("Check the JSON in the indicated descriptor.", "表示されたファイルの JSON を確認してください。"),
    "nested": ("Move the inner WorldMemo folder up one level.", "内側の WorldMemo フォルダーを1階層上げてください。"),
    "missing": ("Expected Plugins/WorldMemo/WorldMemo.uplugin.", "Plugins/WorldMemo/WorldMemo.uplugin が必要です。"),
    "duplicate": ("Check for a second engine-level copy.", "エンジン側にも別のコピーがあります。二重導入を確認してください。"),
    "enable": ("Enable WorldMemo once in the project's Plugins array before building.",
               "ビルド前に .uproject の Plugins 配列で WorldMemo を1回だけ有効にしてください。"),
    "sqlite": ("Check the SQLiteCore engine dependency and any explicit disable in the host.",
               "UE 付属の SQLiteCore とプロジェクト側の無効化設定を確認してください。"),
    "modules": ("Expected the Runtime and Editor modules.", "Runtime と Editor の両モジュールが必要です。"),
    "engine": ("Point --engine or UE_ROOT at the folder containing Engine.",
               "--engine または UE_ROOT に Engine の親フォルダーを指定してください。"),
    "version": ("This candidate was tested on UE 5.6.1. Verify other versions separately.",
                "実機試験の対象は UE 5.6.1 です。他の版は別途確認してください。"),
    "source": ("Check Source, including both Build.cs files.", "Source と両モジュールの Build.cs を確認してください。"),
    "target": ("No game module declared. Add a C++ target on a copy or use matching Editor binaries.",
               "ゲームモジュールがありません。コピーに C++ ターゲットを追加するか、一致する Editor バイナリを使ってください。"),
    "association": ("Check the project's numeric engine association against the chosen engine.",
                    ".uproject のエンジン指定と検査用の UE の版が異なります。"),
    "manifest": ("Build both Win64 Editor modules and check the UnrealEditor.modules files.",
                 "Win64 の Editor 用に両モジュールをビルドし、UnrealEditor.modules を確認してください。"),
    "build-id": ("Editor build IDs differ. Rebuild for this engine. Never edit the identifiers.",
                 "Editor の BuildId が一致しません。番号は編集せず、使用する UE で再ビルドしてください。"),
    "dll": ("A module DLL is missing, empty or named differently from this build.",
            "モジュールの DLL がない、空、または配布ビルドと名前が異なります。"),
    "read": ("Cannot read a required file. Check access and file sizes.", "必要なファイルが読めません。権限とサイズを確認してください。"),
}


def read_object(path):
    # Descriptor values never select additional files or invoke a build.
    with path.open("rb") as stream:
        data = stream.read(4 * 1024 * 1024 + 1)
    if len(data) > 4 * 1024 * 1024:
        raise ValueError("size")
    doc = json.loads(data.decode("utf-8-sig"))
    if not isinstance(doc, dict):
        raise ValueError("object")
    return doc


def items(doc, key):
    entries = doc.get(key, [])
    if not isinstance(entries, list) or any(not isinstance(entry, dict)
                                          or not isinstance(entry.get("Name"), str) for entry in entries):
        raise ValueError(key)
    return entries


def inspect(project, root, mode):
    """Return only stable check names and fixed file roles. No user paths or memo data."""
    findings = []
    def flag(code, role="", warning=False):
        findings.append(("WARN" if warning else "ERROR", code, role))

    folder = project.parent/"Plugins"/"WorldMemo"
    desc = folder/"WorldMemo.uplugin"
    role = "uproject"
    try:
        if project.suffix.lower() != ".uproject" or not project.is_file():
            flag("project")
            return findings
        host = read_object(project)
        refs = items(host, "Plugins")
        selected = [p for p in refs if p["Name"] == "WorldMemo"]
        if len(selected) != 1 or selected[0].get("Enabled") is not True:
            flag("enable")
        if mode == "source" and not items(host, "Modules"):
            flag("target")
        if not desc.is_file():
            flag("nested" if (folder/"WorldMemo"/desc.name).is_file() else "missing")
            return findings

        role = "uplugin"
        plugin = read_object(desc)
        declared = items(plugin, "Modules")
        if len(declared) != len(MODULES) or {m["Name"]:m.get("Type") for m in declared} != MODULES:
            flag("modules")
        if mode == "source" and any(not (folder/"Source"/name/(name+".Build.cs")).is_file()
                                    for name in MODULES):
            flag("source")
        if not root or not (root/"Engine/Build/Build.version").is_file():
            flag("engine")
            return findings
        engine = root/"Engine"
        if (engine/"Plugins/WorldMemo/WorldMemo.uplugin").is_file() or (
                engine/"Plugins/Marketplace/WorldMemo/WorldMemo.uplugin").is_file():
            flag("duplicate")
        if (not any(p["Name"] == "SQLiteCore" and p.get("Enabled") is True for p in items(plugin, "Plugins"))
                or any(p["Name"] == "SQLiteCore" and p.get("Enabled") is False for p in refs)
                or not (engine/"Plugins/Runtime/Database/SQLiteCore/SQLiteCore.uplugin").is_file()):
            flag("sqlite")
        role = "Build.version"
        version = read_object(engine/"Build/Build.version")
        v = tuple(version.get(k+"Version") for k in ("Major", "Minor", "Patch"))
        if any(type(part) is not int for part in v):
            raise ValueError("engine version")
        if v != (5, 6, 1):
            flag("version", warning=True)
        association = host.get("EngineAssociation", "")
        if isinstance(association, str) and association.split(".")[0].isdigit():
            if association.split(".")[:2] != [str(v[0]), str(v[1])]:
                flag("association", warning=True)
        if mode == "editor":
            role = "UnrealEditor.modules"
            manifest = Path("Binaries/Win64/UnrealEditor.modules")
            if not (engine/manifest).is_file() or not (folder/manifest).is_file():
                flag("manifest")
                return findings
            installed = read_object(engine/manifest)
            candidate = read_object(folder/manifest)
            engine_id = installed.get("BuildId")
            if not isinstance(engine_id, str) or not engine_id or candidate.get("BuildId") != engine_id:
                flag("build-id")
            dlls = candidate.get("Modules")
            if not isinstance(dlls, dict):
                flag("manifest")
                return findings
            for name in MODULES:
                filename = "UnrealEditor-"+name+".dll"
                dll = folder/manifest.parent/filename
                if dlls.get(name) != filename or not dll.is_file() or not dll.stat().st_size:
                    flag("dll", name)
    except (ValueError, RecursionError):
        flag("descriptor", role)
    except OSError:
        flag("read", role)
    return findings


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path, help="Path to a single .uproject")
    parser.add_argument("--engine", type=Path, default=os.environ.get("UE_ROOT") or None,
                        help="UE root containing Engine (defaults to UE_ROOT)")
    parser.add_argument("--mode", choices=("source", "editor"), default="source")
    parser.add_argument("--lang", choices=("en", "ja"), default="en")
    parser.add_argument("--json", action="store_true", help="Return path-free status codes")
    args = parser.parse_args(argv)
    result = inspect(args.project, args.engine, args.mode)
    ok = not any(row[0] == "ERROR" for row in result)
    if args.json:
        print(json.dumps({"ok": ok, "mode": args.mode, "checks": [
            {"level": level, "code": code, "role": role} for level, code, role in result]}))
    else:
        ja = args.lang == "ja"
        for level, code, role in result:
            print(level, code, role, HELP[code][ja])
        if ok:
            print("OK", args.mode, "ファイル構成を確認しました。次は UE で保存を試してください。" if ja
                  else "Layout checks passed. Verify a save in UE after building or opening the project.")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
