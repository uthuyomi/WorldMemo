# Compatibility, tests and performance

[日本語](../ja/Verification.md) · [Installation](Install.md) · [Using the notebook](Guide.md) · [Backup](Data.md)

This is the validation record for 0.1.0-rc.1. Results apply to the specific builds, hardware and actions described below. Retest with your own input stack, streaming rules and build settings.

## Engine and platform matrix

The first target is **UE 5.6.1 on Windows x64**. Epic announced [Unreal Engine 5.9](https://www.unrealengine.com/news/unreal-engine-5-9-is-now-available) on December 10, 2026. The version review below was made on December 28. Only a row marked tested represents an engine build. Links lead to Epic's release notes.

| UE line | Status | What to check in a port |
|---|---|---|
| [5.0](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.0-release-notes?application_version=5.0) · [5.1](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.1-release-notes?application_version=5.1) | Untested | The sample pins Unreal5_6 include order and V5 build defaults. Earlier targets need matching rule enums. Audit LWC, the local input processor, image wrappers and the streaming-source interface. Check legacy and Enhanced Input hosts separately. |
| [5.2](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.2-release-notes?application_version=5.2) · [5.3](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.3-release-notes?application_version=5.3) | Untested | Revisit target rules. Inspect Level Instance naming, PIE prefixes, editor loader lifetime and the transient texture creation signature. Round-trip a large coordinate and a non-Latin note. |
| [5.4](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-4-release-notes?application_version=5.4) · [5.5](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-5-release-notes?application_version=5.5) | Untested | Exercise different runtime hashes and streamed cell activation, ordinary sublevels and the world origin. Verify SQLiteCore supports the SQL used here and that all Slate and image APIs match. |
| [5.6](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-6-release-notes?application_version=5.6) | **5.6.1 tested** | Exact cases below. Rebuild for other patches. A plugin binary from another BuildId is unsupported. |
| [5.7](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-7-release-notes?application_version=5.7) · [5.8](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-8-release-notes?application_version=5.8) | Untested | Rebuild both targets with that engine's MSVC/SDK and recommended include order. Check UBT diagnostics, screenshot delegates, editor region adapters, cooked culture data and startup gates. |
| [5.9](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes?application_version=5.9) | Untested | Start with a clean plugin build. Inspect deprecated or changed editor APIs, world partition source ownership, Slate input focus and packaged SQLite media writes. Repeat the compatibility suite. |

Consult Epic’s [migration guide](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-migration-guide?application_version=5.9) before adjusting target rules. Editing EngineAssociation or a module manifest cannot establish compatibility. For a Linux or macOS port use local writable storage. Test case sensitivity, shell paths, font fallback, IME composition, Command+Enter on macOS, plugin availability, image decode, GPU readback and the renderer-specific frame counters. **Neither platform was run here.**

## Test results

The test machine ran Windows 11 Pro x64 (build 26300) on a Core i5-12400 with 16 GB of RAM and a 6 GB GeForce GTX 1660. Targets were Win64 on UE 5.6.1 CL 44394996 with D3D11 for rendered runs. The build used MSVC 14.44.35229 and Windows SDK 10.0.26100.0. UBT warned that it preferred MSVC 14.38.33130.

| Test | Result | What was exercised |
|---|---|---|
| Fresh C++ project | Passed | Built Editor and Game separately. Played the supplied courtyard generated at runtime. |
| Project without a game C++ module | Passed | Installed matching Editor binaries, the plugin and a test observer. Recorded, searched and restored a view with the host’s existing controller. |
| Blueprint | Passed | Checked reflected functions, structures and events. Generated and compiled a K2 graph, then ran its event to invoke an import. |
| PIE and the editor | Passed | Entered text into Slate and saved during play. Used the editor panel to move the perspective viewport and checked the destination. |
| Standalone and persistence | Passed | Separate rendered record and restart processes. Checked body, location, trace target, revision, images, deletion, undo, restore, filters, guidance and marker selection. |
| Input and capture | Passed | Scripted key events and committed Japanese and English characters through Slate. Exercised input blocking, existing pause state, cursor and nested ignore counters. Tested PNG, resized JPEG, a second capture including UI, compare, expand, detach and text fallback. |
| Views and movement | Passed | Checked the player view, an offset camera at 67°, a view without a possessed pawn, a note inside a replay, camera restoration, a grounded move and rejection of a position high above the floor. |
| World Partition | Passed | Confirmed streaming was enabled on the built-in Open World template. After a local replay, previewed a camera about 1.1 km away horizontally without moving the pawn. Five previously invisible levels became visible and the centre ray hit a remote landscape proxy. After return, those five were gone and 44 levels were visible again, matching the original count. |
| Existing large project | Passed | Used an isolated private copy. Preserved the original pawn and controller and remapped conflicting shortcuts. Imported nine text/image pairs, detected nine duplicates on reimport, replayed nine views and recorded ten new observations including the starting point. Verified all four exports and their images. |
| Storage and interchange | Passed | Covered Japanese, multiline text, large coordinates, queries, conflict detection, revision recovery, namespace mismatch, quota, malformed paths and versions, backup and duplicate imports. Independently examined SQLite, JSON, Markdown, CSV and ZIP offline. |
| Database migration | Passed | Upgraded a disposable v1 store to the v2 marker index. Verified rejection of the wrong project before upgrading, an observer far from a nearby target, radius, trash, restore and resolved filtering. |
| Interrupted save | Failed initially, recovery verified | SQLiteCore did not reliably recover a hot journal on open. The plugin now stops before writing if it finds a pending journal. [Recovery](Data.md) on a fresh copy succeeded after an interrupted SQLite worker. UE reopened the recovered copy. The six records including trash, three images, marker index and media table matched the original. |
| Offline use | Passed in process | The sample verified that UE HTTP was disabled, the null HTTP backend was selected and the standalone world had no net driver. Exercised saving and exporting in this state. The host OS stayed connected. |
| Plugin disabled | Passed | Restarted a host with no hard plugin reference and the plugin switched off. No plugin mount or memo database appeared. |
| GitHub Issues | Passed with a fake transport | Tested offline preview, cancellation, repository validation, labels, link persistence, duplicate suppression, changed notes, lost responses, retry and removal of dummy token variables. No real issue was posted. |
| Streamed sublevel | Passed | Unloaded a distant level instance declared dynamically in a non-partitioned world. Revisit waited for loading and visibility before switching views. Ending the preview restored the flags and unloaded the level. Undeclared levels and the wrong map were refused. |
| Win64 Development | Passed | Ran record and reopen from the cooked, staged and archived game. Each of three configurations passed 67 checks. Tested English light and Japanese dark at 1280×720 and Japanese light at 960×540. A separate process verified seven screenshots per run, SQLite, PNG, JPEG and all four output formats. |

### Untested cases and limits

- The text tests inject committed Unicode characters. Native IME candidate windows, individual input devices, every DPI and monitor arrangement, long sessions, VR and split screen still need manual coverage.
- Test custom cameras, spring arm obstruction, cold loads on slow storage, nested level instances, data layers, custom streaming and actual network authority boundaries in your own host. The World Partition smoke test covers only one configuration.
- The private project trial included terrain, buildings, vegetation and collision checks. It did not exercise every combination of menus and controls, verify NPC behavior or night lighting, or replace a production integration. Private evidence stays outside this repository.
- The engine warned that some optional platform icons were unavailable. At startup, before test execution, the log contained six `LogAutomationTest: Error: Condition failed` lines. A second host with WorldMemo disabled produced the same six lines. Their origin is unknown. Both the NullRHI and rendered runs reported seven successful UE tests with no per-test errors, warnings or skipped tests. We checked per-test reports, rendered output and persisted data.
- High-resolution GPU readback and synchronous Blueprint calls can stall. Avoid simultaneous writers in different processes. Power interruption on every filesystem and storage failure mode is outside the recovery test.


## Measured performance

Pending the benchmark runs.

### Measurement method

The [in-game benchmark](../../Source/WorldMemoLab/FieldLabBench.inl) and [offline aggregator](../../Tools/measurements.py) use synthetic spatial notes with English and Japanese text and no attachments. Each fresh session grows through 100, 1,000 and 10,000 records. At each population it inserts one test note and updates it 19 times. After each write it fetches the first 32 records and searches for 広場, a substring common to all records. Timings are means of 20 operations per run. The harness also checks the resulting counts.

- **Commit** includes SQLite persistence. Image readback and encoding are outside that measurement. **First 32** covers the page query and record decoding. **Paint** starts at open and includes asynchronous query and frame scheduling until the first populated Slate paint is observed.
- **Idle** keeps the plugin enabled with the notebook closed and markers off. **Notebook** and **markers** enable one display at a time. Each phase discards 45 warm-up frames and measures the next 600. At most 32 labels are drawn by default. The actual count depends on range, camera and screen overlap.
- **CPU** comes from the process counter `FPlatformTime::GetCPUTime().CPUTimePct`. **Game** is game thread time. **GPU** is mean valid `RHIGetGPUFrameCycles` time in milliseconds. **RSS** and **Private** are process working set and private memory at the end of the phase. Neither VRAM usage nor plugin-only allocation was measured.
- **Mean** is the sample’s mean interval between ticks and **P95** is the 95th percentile. **Delta** compares a phase with idle in the same run and population. The tables use the median of each per-run metric, including the paired differences. Small negative deltas can be sampling variation. Measure again for different content, streamed worlds, large images and other GPUs.


## Reproduce the checks

Follow [Install](Install.md), set UE_ROOT and start PowerShell in a writable copy of the sample root. Each section reuses variables from the previous one. Allow extra time for the first build and shader compilation. These commands target a normal developer installation. On the test machine we used dedicated drives for the engine, build copy, user data and caches. We invoked UBT and AutomationTool with bundled .NET and limited compilation to one action at a time. Local machine paths are unnecessary.

Start with Python 3.10 or newer. Install `jsonschema` separately to include the optional JSON Schema check. The tests need no external account, network service or real credentials.

```powershell
python -m unittest discover -s Tests -v
if ($LASTEXITCODE) { throw "Offline tests" }
```

`record` drives bilingual input, control state, capture, review, edit, trash, recovery, camera and export. `reopen` uses the same ID to verify persisted records on restart. Keep the same user directory between the two runs. Use a fresh ID for an independent trial. These switches belong to the sample game only.

**Always run the file checks at the end of each section.** During a negative test with an interrupted database, the Windows executable returned zero while the result file reported `FAIL open` with `recovery-required`. The process exit code alone is insufficient.

#### 1 · Editor

```powershell
$project = (Resolve-Path .\WorldMemoLab.uproject).Path
$editor = "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$build = "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat"
& $build WorldMemoLabEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Editor build" }
$trial = [guid]::NewGuid().ToString("N")
$report = Join-Path $PWD "Saved\Automation\Report-$trial"
$common = @("-unattended","-nop4","-nosound","-NoLiveCoding","-nosplash","-NoAnalytics")
& $editor $project @common -nullrhi "-ExecCmds=Automation RunTests WorldMemo;Quit" `
    "-TestExit=Automation Test Queue Empty" "-ReportExportPath=$report"
if ($LASTEXITCODE) { throw "UE automation" }
$index = Get-Content -Raw -Encoding utf8 "$report\index.json" | ConvertFrom-Json
$index.tests | Format-Table fullTestPath,state
if ($index.failed -or $index.notRun -or $index.succeeded -lt 7) { throw "Incomplete test group" }
```

#### 2 · Standalone Game

```powershell
$render = @("-RenderOffscreen","-dx11","-windowed","-ResX=1280","-ResY=720","-ForceRes","-NoVSync")
$lab = Join-Path $PWD "Saved\Automation\Lab"
foreach ($action in "record","reopen") {
    & $editor $project -game @common @render "-WorldMemoLab=$action" "-WorldMemoRun=$trial" -JapaneseNotes
    if ($LASTEXITCODE) { throw "Lab $action failed" }
}
python Tests/check_lab.py "$lab\$trial"
if ($LASTEXITCODE) { throw "Saved files" }
```

#### 3 · Development

```powershell
& $build WorldMemoLab Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Game build" }
$uat = "$env:UE_ROOT\Engine\Build\BatchFiles\RunUAT.bat"
$dest = Join-Path $PWD "Artifacts\$trial"
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development `
    -build -cook -stage -pak -archive "-archivedirectory=$dest" -nodebuginfo -unattended
if ($LASTEXITCODE) { throw "BuildCookRun" }
$game = "$dest\Windows\WorldMemoLab\Binaries\Win64\WorldMemoLab.exe"
$packageId = [guid]::NewGuid().ToString("N")
foreach ($action in "record","reopen") {
    $userRoot = Join-Path $dest "TestUser"
    $gameArgs = $common + $render + @("-WorldMemoLab=$action","-WorldMemoRun=$packageId","-JapaneseNotes",('"-UserDir='+$userRoot+'"'))
    $run = Start-Process -FilePath $game -ArgumentList $gameArgs -Wait -PassThru -WindowStyle Hidden
    if ($run.ExitCode) { throw "Cooked $action failed" }
}
$lab = Join-Path $userRoot "Saved\Automation\Lab"
python Tests/check_lab.py "$lab\$packageId"
if ($LASTEXITCODE) { throw "Cooked files" }
```

#### 4 · Benchmark

```powershell
$folders = @()
foreach ($repeat in 1..3) {
    $id = [guid]::NewGuid().ToString("N")
    $params = $common + $render + @("-WorldMemoLab=bench","-WorldMemoRun=$id",
        ('"-UserDir='+$userRoot+'"'),'"-ExecCmds=t.MaxFPS 0,r.GPUStatsEnabled 1"')
    $run = Start-Process -FilePath $game -ArgumentList $params -Wait -PassThru -WindowStyle Hidden
    if ($run.ExitCode) { throw "Benchmark failed" }
    $folders += "$lab\$id\bench"
}
python Tools/measurements.py @folders --csv "$dest\measurements"
if ($LASTEXITCODE) { throw "Missing counter or incomplete run" }
```

Use the disposable Development fixture above after all writers have closed. The following step interrupts a child SQLite writer on a copy and recovers into a different directory. Do not point it at a game’s real data.

#### 5 · SQLite

```powershell
$interrupted = (python Tests/recovery.py $lab $packageId) -replace '^.*-WorldMemoRun=', ''
if ($LASTEXITCODE -or $interrupted -notmatch '^[0-9a-f]{32}$') { throw "Interruption" }
$source = Get-ChildItem "$lab\$interrupted\data" -Directory
if (@($source).Count -ne 1) { throw "Unexpected test data" }
$recovered = [guid]::NewGuid().ToString("N")
python Tools/recover.py $source.FullName "$lab\$recovered\data"
if ($LASTEXITCODE) { throw "Recovery" }
$check = $common + $render + @("-WorldMemoLab=reopen","-WorldMemoRun=$recovered",('"-UserDir='+$userRoot+'"'))
$run = Start-Process -FilePath $game -ArgumentList $check -Wait -PassThru -WindowStyle Hidden
if ($run.ExitCode) { throw "Recovered game" }
python Tests/check_lab.py "$lab\$recovered" --recovered-from "$lab\$packageId"
if ($LASTEXITCODE) { throw "Recovered files differ" }
```

The sample’s Shipping check verifies the default disabled state. It cannot enable any features or create a test database.

#### 6 · Shipping

```powershell
$ship = Join-Path $dest "Ship"
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Shipping `
    -build -cook -stage -pak -archive "-archivedirectory=$ship" -nodebuginfo -unattended
if ($LASTEXITCODE) { throw "Build Shipping" }
$id = [guid]::NewGuid().ToString("N")
$binary = "$ship\Windows\WorldMemoLab\Binaries\Win64\WorldMemoLab-Win64-Shipping.exe"
$shipUser = Join-Path $ship "TestUser"
$params = $common + $render + @("-WorldMemoLab=shipping","-WorldMemoRun=$id",('"-UserDir='+$shipUser+'"'))
$proc = Start-Process -FilePath $binary -ArgumentList $params -Wait -PassThru -WindowStyle Hidden
$record = "$shipUser\Saved\Automation\Lab\$id\shipping\result.txt"
if ($proc.ExitCode -or (Get-Content -Encoding utf8 -Raw $record).Trim() -ne "PASS Shipping defaults") {
    throw "Check Shipping defaults"
}
```
