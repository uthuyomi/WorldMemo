# WorldMemo

[日本語](README.ja.md) · [Install](Docs/en/Install.md) · [Field guide](Docs/en/Guide.md) · [Blueprint and C++](Docs/en/API.md) · [Test results](Docs/en/Verification.md)

An open-source, in-game spatial annotation and level inspection toolkit for Unreal Engine.

Spot a problem while playing, press **F8**, type one sentence and press **Ctrl+Enter**. WorldMemo saves the observation with its location, camera, traced target and an optional screenshot. Open **F7** later to triage the notes or revisit the location. No server, account or AI service is needed for the core workflow.

![The WorldMemo quick form over the sample sculpture court](Docs/media/quick-en.png)

[Watch the 41-second gameplay demo](Docs/media/worldmemo.mp4) · [See a sample record](Examples/notes.json) · [Read the data contract](Docs/en/Data.md)

## Start here

The first target is **Unreal Engine 5.6.1 on Windows x64**. This is a release candidate. Check the [tested environments and limitations](Docs/en/Verification.md) before adopting it. Back up your project and use a local development build first.

### Try the included sample

1. Clone the repository or extract the full source archive. Install the [UE C++ prerequisites](Docs/en/Install.md). Set `UE_ROOT` to your engine installation.
2. In PowerShell at the repository root, build and open the editor.

```powershell
$project = (Resolve-Path .\WorldMemoLab.uproject).Path
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" WorldMemoLabEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Build failed" }
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor.exe" $project
```

3. Use **Play → Standalone Game**, then focus the viewport. The sample builds a small sculpture court when play begins. Fly with the mouse and WASD. Face a column, press **F8**, type a note, then save with **Ctrl+Enter**.
4. Press **F7**, select the entry and verify its text, position and photo. Close and reopen the game to check persistence. In the editor use **Tools → WorldMemo** with the same map open.

### Add the plugin to your project

1. Close the editor. Copy only the entire [Plugins/WorldMemo](Plugins/WorldMemo) folder to `YourProject/Plugins/WorldMemo`. The descriptor should sit directly inside that folder.
2. **For source**, back up the `.uproject`. Enable `{ "Name": "WorldMemo", "Enabled": true }` in the `Plugins` array before building the project’s Editor target. WorldMemo uses the engine’s SQLiteCore plugin.
3. **For prebuilt plugins**, install an exact match for your engine, enable WorldMemo in **Edit → Plugins** and restart. The [installation guide](Docs/en/Install.md) covers Blueprint-only projects, the [layout checker](Tools/check_install.py) and toolchains. Keep your existing GameMode, pawn, controller, HUD and level.
4. Review **Project Settings → Plugins → WorldMemo**. F8 can conflict with PIE eject. Choose a free key or use the [Blueprint entry points](Docs/en/API.md). The sample enables travel. Other hosts must opt in.

## Inspect and share

![WorldMemo notebook, status controls and captured image in the sample game](Docs/media/notebook-en.png)

| Task | Control |
|---|---|
| Record a note | F8, type, Ctrl+Enter. Enter adds a line. Esc cancels. |
| Organize a pass | F7, filter by map, tag, status or category, then save edits. |
| Locate a report | F6 toggles spatial markers. F5 opens the one nearest screen centre. Guide shows a direction and distance. |
| Review a fix | Open the recorded map. Preview a camera or focus the editor viewport. Capture another image and compare. |
| Share a selection | Check rows, then export JSON, Markdown, CSV and a ZIP with screenshots. |

By default the local store lives in `Saved/WorldMemo/<project-key>/`. **Copy folder path** gives the actual directory. Back up the database and images together. Check screenshots, paths, free text, build identifiers and metadata before sharing. The optional [GitHub Issues helper](Docs/en/GitHub.md) runs separately and requires interactive confirmation to post. The plugin does not phone home.

## Documentation

| Topic | English | 日本語 |
|---|---|---|
| Installation and quick start | [Install](Docs/en/Install.md) | [導入](Docs/ja/Install.md) |
| Controls, settings and workflow | [Field guide](Docs/en/Guide.md) | [操作](Docs/ja/Guide.md) |
| Blueprint, C++ and UI extensions | [API](Docs/en/API.md) | [API](Docs/ja/API.md) |
| Schema, migration and recovery | [Data](Docs/en/Data.md) | [データ](Docs/ja/Data.md) |
| Optional GitHub Issues | [GitHub](Docs/en/GitHub.md) | [GitHub](Docs/ja/GitHub.md) |
| AI agent handoff | [Agents](Docs/en/Agents.md) | [エージェント](Docs/ja/Agents.md) |
| Architecture and alternatives | [Design](Docs/en/Design.md) | [設計](Docs/ja/Design.md) |
| Versions, tests and benchmarks | [Verification](Docs/en/Verification.md) | [検証](Docs/ja/Verification.md) |

Shipping builds default to disabled. Camera and pawn travel remain disabled in Shipping and networked sessions. The plugin stores local observations independently of your map files. It does not synchronize team data or restore a past world state.

[Contributing](CONTRIBUTING.md) · [Agent handbook](AGENTS.md) · [Security](SECURITY.md) · [Changes](CHANGELOG.md) · [MIT license](LICENSE)

The MIT license covers the original project materials. Unreal Engine and its built-in assets remain subject to [Epic's terms](https://www.unrealengine.com/eula/unreal?lang=en-US). The sample references engine resources at runtime. Engine binaries and third-party game content are excluded.
