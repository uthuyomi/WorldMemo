# Installation and first note

[日本語](../ja/Install.md) · [Controls](Guide.md) · [Supported builds](Verification.md)

## Choose a starting point

- **Try the sample.** Clone the repository or extract the complete source archive. The top-level WorldMemoLab.uproject already enables the plugin. The courtyard appears at play time. The sample config disables UE HTTP and uses the null HTTP implementation for offline checks. The plugin makes no changes to the host’s network configuration. The editor’s Entry map is intentionally empty before Play.
- **Use an existing C++ project.** Close the editor. Copy the entire `Plugins/WorldMemo` directory into your project. The file must be `YourProject/Plugins/WorldMemo/WorldMemo.uplugin`. Do not copy the sample’s Config or Source folders into your game. Do not install a second engine-level copy.
- **Use a Blueprint-only project.** With an exact-match, trusted Win64 editor build, put the complete prebuilt plugin in the same location. If you have source only or a build mismatch, install a C++ toolchain. In a disposable copy of the project, use Tools → New C++ Class, add an empty class and build the editor target. This creates a host target for the source plugin. Your game logic can stay in Blueprints. Packaging with a native plugin still needs a compatible native toolchain.

Start with UE **5.6.1**. Install the Visual Studio 2022 Game development with C++ workload, MSVC x64, a compatible Windows SDK and .NET Framework SDK. Use the SDK versions selected by UnrealBuildTool. Avoid copying engine DLLs between versions. See [Epic's Visual Studio setup](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine).

## Enable it in an existing project

**Enable the source plugin before building the Editor target.** With the editor closed, back up the .uproject and add the following entry to its `Plugins` array. If WorldMemo already exists, change Enabled to true. Create the array if needed and preserve the other entries. With matching prebuilt binaries, you can also enable the plugin under Edit → Plugins and restart.

```json
{ "Name": "WorldMemo", "Enabled": true }
```

WorldMemo uses the engine's SQLiteCore plugin. Add `WorldMemoRuntime` to your caller's Build.cs for direct C++ use. [API details](API.md)

### Check the layout before launch (optional)

With Python 3.10 or later, use [check_install.py](../../Tools/check_install.py) to check a standard Win64 installation. It reads local files without modifying them, contacting services or running a build. Set `UE_ROOT` to the directory containing Engine. Open PowerShell at the repository root or, for the plugin-only archive, inside the installed `Plugins/WorldMemo` folder. Enter the full .uproject path without quotes.

```powershell
$project = Read-Host "Path to .uproject"
python .\Tools\check_install.py $project --mode source --lang en
```

- **Before building** the `source` mode checks enablement, nesting, both Build.cs files, the host module declaration and SQLiteCore.
- **After an Editor build or with a Blueprint-only host**, replace `source` with `editor`. This compares BuildId in both UnrealEditor.modules files and checks the two Win64 Development Editor DLLs.
- **Scope** — An `ERROR` identifies something to correct before rerunning the check. A `WARN` flags engine versions to verify. The tool assumes standard JSON descriptors, DLL names and paths. Custom targets and third-party dependencies require separate checks. Verify a save and a restart in UE even after an OK result.

## Build the sample on Windows

Run PowerShell in the extracted repository root. Set `UE_ROOT` to the engine installation directory that contains Engine. Adapt the two names for another host. When available space is tight, keep temporary files, shader cache and staging on a suitable development volume.

```powershell
$project = (Resolve-Path .\WorldMemoLab.uproject).Path
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" WorldMemoLabEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Editor build failed" }
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor.exe" $project
```

## First note in one minute

1. Start Standalone Game or Play and click in the game viewport. The sample uses the stock flying pawn. Look with the mouse, move with WASD and use E/Q to fly up/down.
2. Face the sculpture and press **F8**. If PIE uses F8 for eject, choose another key under Project Settings → Plugins → WorldMemo, or bind the Blueprint action.
3. Type a short observation. Enter inserts a line break. **Ctrl+Enter** saves. **Esc** cancels. A missing screenshot does not block a text note.
4. Press **F7**. Search a word and press Enter. Open the note. Check the map, position and image. Change status and save. Use **Copy folder path** to locate the local store.
5. Stop, restart in the same project and reopen F7. In the editor choose **Tools → WorldMemo**. Press Refresh if the tab was open during play.

## Troubleshooting and removal

| Symptom | Check |
|---|---|
| Plugin missing | Plugin folder nested twice, stale engine-level copy, unsupported build, SQLiteCore disabled. |
| Missing module or build ID | Close the editor, rebuild the correct Editor target from source. Never edit the module build ID. A low-memory machine can try `-MaxParallelActions=1 -NoPCH`. |
| Shortcut taken | Focus the game viewport, use an unmodified key, check native debug shortcuts and UI focus. Use Open Quick Memo from Enhanced Input if the host owns keyboard routing. |
| Nothing saved | Check writable directory, project key, quota, free space and revision conflict. A failed write leaves the editor open for correction. Do not delete a journal file. |
| No Japanese glyphs | Stage Japanese localization data and a licensed fallback font in your own package. Set Language to Japanese or use the host culture. IME composition depends on the platform input method. |
| Different notes after packaging | Saved directories differ. Export then import into the matching project key, or point both hosts at the same writable base. |
| No travel controls | Only a standalone, non-Shipping session with Allow Travel enabled can request them. The sample opts in locally. |

Before removal back up the store **and images**. Close all hosts. Remove any Blueprint nodes and hard module dependencies, then disable the plugin, close the editor and rebuild your project. The sample itself calls the API and requires the plugin. Removing the plugin does not remove its data. See [backup and recovery](Data.md).
