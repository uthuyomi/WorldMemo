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
| Fresh C++ project | Passed | Built Editor and Game separately. Played the supplied courtyard generated at runtime. Built the Editor target again with unity compilation off in a fresh extraction of the full source archive. |
| Project without a game C++ module | Passed | Extracted a local Win64 Editor archive, checked the layout and build IDs, and enabled the plugin and an observer. Recorded, searched, checked the image and verified input blocking and restoration with the original controller. |
| Blueprint | Passed | Checked reflected functions, structures and events. Generated and compiled a K2 graph, then used its events to import a note and create and edit a second Japanese record. Verified tags, metadata, revision 2 and rejection of a stale write. |
| PIE and the editor | Passed | Entered text into Slate and saved during play. Used the editor panel to move the perspective viewport and checked the destination. |
| Standalone and persistence | Passed | Separate rendered processes passed 67 record and restart checks with Japanese text at 1920×1080. Checked body, location, trace target, revision, images, deletion, undo, restore, filters, guidance and marker selection. |
| Input and capture | Passed | Scripted key events and committed Japanese and English characters through Slate. Exercised input blocking, existing pause state, cursor and nested ignore counters. Tested PNG, resized JPEG, a second capture including UI, compare, expand, detach and text fallback. |
| Views and movement | Passed | Checked the player view, an offset camera at 67°, a view without a possessed pawn, a note inside a replay, camera restoration, a grounded move and rejection of a position high above the floor. |
| World Partition | Passed | Confirmed streaming was enabled on the built-in Open World template. After a local replay, previewed a camera about 1.1 km away horizontally without moving the pawn. Five previously invisible levels became visible and the centre ray hit a remote landscape proxy. After return, those five were gone and 44 levels were visible again, matching the original count. |
| Existing large project | Passed | Used an isolated private copy. Preserved the original pawn and controller and remapped conflicting shortcuts. Imported nine text/image pairs, detected nine duplicates on reimport, replayed nine views and saved ten initial observations and two follow-ups. Verified duplicate rejection, backup, all four formats and image equality across the combined 21 records. |
| Storage and interchange | Passed | Covered Japanese, multiline text, large coordinates, queries, conflict detection, revision recovery, namespace mismatch, quota, malformed paths and versions, backup and duplicate imports. Independently examined SQLite, JSON, Markdown, CSV and ZIP offline. |
| Database migration | Passed | Upgraded a disposable v1 store to the v2 marker index. Verified rejection of the wrong project before upgrading, an observer far from a nearby target, radius, trash, restore and resolved filtering. |
| Interrupted save | Failed initially, recovery verified | SQLiteCore did not reliably recover a hot journal on open. The plugin now stops before writing if it finds a pending journal. [Recovery](Data.md) on a fresh copy succeeded after an interrupted SQLite worker. UE reopened the recovered copy. The six records including trash, three images, marker index and media table matched the original. |
| Offline use | Passed in process | The sample verified that UE HTTP was disabled, the null HTTP backend was selected and the standalone world had no net driver. Exercised saving and exporting in this state. The host OS stayed connected. |
| Plugin disabled | Passed | Restarted a host with no hard plugin reference and the plugin switched off. No plugin mount or memo database appeared. |
| GitHub Issues | Passed with a fake transport | Tested offline preview, cancellation, repository validation, labels, link persistence, duplicate suppression, changed notes, lost responses, retry and removal of dummy token variables. The standalone CLI also previewed one Japanese record with two image references from a copy of the Development store, without gh or auth environment variables. Its database digest stayed identical. No real issue was posted. |
| Selection across pages | Passed | A separate default host created 35 records per session at 1920×1080 and 1280×720. In the in-game list we selected 32 on page one and one on page two, then exported exactly 33. Ctrl+F and the text 瑠璃 narrowed the list to one, cleared the selection and exported only that record. A separate reader confirmed the 35 records in SQLite and compared IDs and content in JSON, Markdown, CSV and ZIP. |
| Existing menu integration | Passed for input and state | A separate, non-rendered host run passed 38 checks. With the existing shortcut reserved for the game, the API opened the list over the map and quick entry over help. Escape returned to the host menus. Their original keys closed them and the remapped memo key worked again. The cursor and input state recovered, with no unintended records after cancellation. |
| Streamed sublevel | Passed | Unloaded a distant level instance declared dynamically in a non-partitioned world. Revisit waited for loading and visibility before switching views. Ending the preview restored the flags and unloaded the level. Undeclared levels and the wrong map were refused. |
| Win64 Development | Passed | Ran record and reopen from the cooked, staged and archived game. Each of three configurations passed 67 checks. Tested English light and Japanese dark at 1280×720 and Japanese light at 960×540. A separate process verified seven screenshots per run, SQLite, PNG, JPEG and all four output formats. |
| Win64 Shipping | Passed | The packaged sample checked its disabled state. Opening the store, quick note, notebook and markers was unavailable by default. A distribution with explicit opt-in to notes remains untested. |
| Japanese pre-edit | Passed in Slate | Updated はしら to 柱 and ended composition using the body’s IME context. Also exercised a composing search field. Checked that Enter, Escape and Ctrl+Enter did not insert a line break, search, cancel or submit unexpectedly. Normal keys worked after composition ended. |
| Saving at exit | Failed initially, fixed | A pending marker query could crash the process after its final log line. The queue now drains before engine teardown, suppresses UI callbacks and commits text if still waiting on an optional photo. In three packaged runs with capture off, a save and marker query started in the final frame. All exited with code 0. A separate reader verified the Japanese text, revision and marker index after exit. |
| Installation and utilities | Passed | **55 Python tests** passed, including JSON Schema checks, incorrect layouts and build IDs, invalid input, ZIP intake, migration, recovery, agent summaries and Issue confirmation. The suite compares both language tables with the CSV measurements. |

### Untested cases and limits

- The text tests cover committed Unicode input and simulated pre-edit changes in Slate’s IME context. Native IME candidate windows, individual input devices, every DPI and monitor arrangement, long sessions, VR and split screen still need manual coverage.
- Test custom cameras, spring arm obstruction, cold loads on slow storage, nested level instances, data layers, custom streaming and actual network authority boundaries in your own host. The World Partition smoke test covers only one configuration.
- The trial covered terrain, buildings, vegetation and collisions. The original character traversed a doorway and stairs in both directions. Daylight and 21:00 views shared the same camera. At an interaction point we checked grounding, distance, facing and occlusion. Every combination of controls, NPC behavior, dialogue, lighting transitions and production rollout remain unverified. Private evidence stays outside this repository.
- The engine warned that some optional platform icons were unavailable. Under the Japanese locale startup printed six `LogAutomationTest: Error: Condition failed` lines, also present in a separate host with WorldMemo disabled. `-LogCmds="LogAutomationTest VeryVerbose"` traced them to the engine startup test `FStructuredLogFormatTest` (Core::Logging::StructuredLogFormat). A clean non-unity Editor build from the source archive with `-culture=en` and NullRHI passed that smoke test without those six errors. The specific formatting differences are unknown. The WorldMemo automation group passed all nine tests with no per-test warnings, errors or skipped tests in both NullRHI and rendered runs. We checked per-test reports, rendered output and persisted data.
- High-resolution GPU readback and synchronous Blueprint calls can stall. Avoid simultaneous writers in different processes. Power interruption on every filesystem and storage failure mode is outside the recovery test.


## Measured performance

The Windows Development package ran offscreen with D3D11 at 1280×720, VSync off, with no frame cap. The workload used synthetic notes without photos. Three independent processes contributed 16,200 measured frames. The tables show medians across those runs. The [frame summaries](../measurements/frames.csv) and [operation summaries](../measurements/operations.csv) give the individual runs.

### Storage and search (ms)

| Notes | Commit | First 32 | Matching search | Paint |
|---:|---:|---:|---:|---:|
| 100 | 5.81 | 1.67 | 1.52 | 56.31 |
| 1,000 | 5.43 | 1.56 | 3.13 | 21.33 |
| 10,000 | 5.94 | 2.57 | 60.01 | 24.96 |

### Rendering and process load

| Notes | Phase | CPU % | Game ms | GPU ms | RSS MiB | Private MiB | Mean ms | P95 ms | Delta ms |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | Idle | 22.5 | 1.84 | 3.22 | 463.7 | 753.4 | 4.64 | 6.30 | — |
| 100 | Notebook | 25.1 | 2.95 | 3.38 | 494.4 | 788.9 | 5.00 | 6.60 | +0.19 |
| 100 | Markers | 22.1 | 2.24 | 3.42 | 495.6 | 790.1 | 5.20 | 7.17 | +0.61 |
| 1,000 | Idle | 23.1 | 1.89 | 3.25 | 485.9 | 780.5 | 4.82 | 6.31 | — |
| 1,000 | Notebook | 24.0 | 3.10 | 3.48 | 487.4 | 782.0 | 5.30 | 8.89 | +0.48 |
| 1,000 | Markers | 23.0 | 2.07 | 3.23 | 487.8 | 782.4 | 4.75 | 6.69 | -0.07 |
| 10,000 | Idle | 22.7 | 1.97 | 3.28 | 486.2 | 780.8 | 5.08 | 7.12 | — |
| 10,000 | Notebook | 22.9 | 3.86 | 3.84 | 487.5 | 782.0 | 6.36 | 8.77 | -0.06 |
| 10,000 | Markers | 23.2 | 2.16 | 3.18 | 487.6 | 782.1 | 5.04 | 6.55 | -0.18 |

With 10,000 records the three runs averaged 5.73–7.34 ms per commit and took 24.15–92.23 ms to first paint. With the notebook open at this size, the medians were 22.9% process CPU usage, 487.5 MiB resident memory and 3.84 ms of GPU time. Median within-run frame differences from idle were -0.06 ms for the notebook and -0.18 ms for markers. Other UE activity overlapped these runs, so the differences cannot be attributed solely to this plugin.

Compute the difference from idle within each run, then take the median. At 10,000 notes the notebook differences were −0.0580, −0.3178 and +1.2735 ms, in order. Subtracting the two independent medians in the Mean column can give a different result. Each run opened the 100-note list first, in 49.12–184.13 ms. Note count alone cannot predict first paint.

The [background samples](../measurements/activity.csv) count separate UnrealEditor and UnrealEditor-Cmd processes plus compilers, linkers, ShaderCompileWorker and UnrealPak. The observer polled roughly every 1.5 seconds, including startup and shutdown. At least one of these processes was present in **29/30, 41/43 and 30/32** samples respectively. This measures presence. It cannot show how much CPU or GPU time those processes used.

### Windows GPU utilization in a separate run

A separate Development run used a 60 fps limit with the same resolution and D3D11. Each phase covered 600 frames. We sampled [Windows counters](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.diagnostics/get-counter?view=powershell-7.5) at roughly one-second intervals. For each interval we took the highest 3D engine percentage and summed the dedicated GPU bytes reported for this game process. The table averages complete intervals, leaving 100 ms at both edges of each phase. The mean frame time uses the full 600-frame sample from UE.

The [Windows measurements](../measurements/gpu.csv) cover the whole sample process. See Microsoft’s [GPU engines and memory accounting](https://devblogs.microsoft.com/directx/gpus-in-the-task-manager/). These values cannot establish system-wide utilization or plugin-only allocations. The frame cap makes this a separate experiment from the uncapped runs above.

| Notes | Phase | Intervals | GPU 3D % | Dedicated MiB | Mean frame ms |
|---:|---|---:|---:|---:|---:|
| 100 | Idle | 9 | 22.3 | 380.2 | 16.67 |
| 100 | Notebook | 9 | 22.1 | 385.3 | 16.67 |
| 100 | Markers | 9 | 20.5 | 385.3 | 16.67 |
| 1,000 | Idle | 9 | 20.8 | 385.3 | 16.67 |
| 1,000 | Notebook | 9 | 21.3 | 385.3 | 16.68 |
| 1,000 | Markers | 8 | 21.2 | 385.3 | 16.67 |
| 10,000 | Idle | 9 | 20.6 | 385.3 | 16.67 |
| 10,000 | Notebook | 8 | 21.4 | 385.3 | 16.70 |
| 10,000 | Markers | 8 | 22.0 | 385.3 | 16.68 |

### Other UE processes running

We retained three completed preliminary runs with concurrent UE workloads, recorded before the shutdown fix. At 10,000 notes the median commit was 12.05 ms, the first 32 took 3.35 ms, a matching search took 72.77 ms and first paint took 34.28 ms. One 1,000-note opening took **2,083.83 ms**. A 10,000-note session averaged **59.60 ms** per commit. See the [operation table](../measurements/contention/operations.csv) and [frame summaries](../measurements/contention/frames.csv). Waiting for the first paint is separate from steady-state frame time.

A separate preliminary trial overlapped a large rendered scene and build work and averaged 215.81 ms per commit at 10,000 notes. Background activity varied, so the data cannot isolate a single cause. Test on your target storage with actual captures, build activity and realistic memory pressure.

We repeated the capped run after improving the collector’s exit handling, with a second UE game rendering concurrently. The [second GPU recording](../measurements/contention/gpu.csv) contains nine intervals per phase. At 10,000 notes the open notebook averaged 15.2% 3D usage, 385.1 MiB of dedicated memory and 17.23 ms between frames. Lower utilization in this example coincided with a longer frame interval.

### Measurement method

The [in-game benchmark](../../Source/WorldMemoLab/FieldLabBench.inl) and [offline aggregator](../../Tools/measurements.py) use synthetic spatial notes with English and Japanese text and no attachments. Each fresh session grows through 100, 1,000 and 10,000 records. At each population it inserts one test note and updates it 19 times. After each write it fetches the first 32 records and searches for 広場, a substring common to all records. Timings are means of 20 operations per run. The harness also checks the resulting counts.

- **Commit** includes SQLite persistence. Image readback and encoding are outside that measurement. **First 32** covers the page query and record decoding. **Paint** starts at open and includes asynchronous query and frame scheduling until the first populated Slate paint is observed.
- **Idle** keeps the plugin enabled with the notebook closed and markers off. **Notebook** and **markers** enable one display at a time. Each phase discards 45 warm-up frames and measures the next 600. At most 32 labels are drawn by default. The actual count depends on range, camera and screen overlap.
- **CPU** comes from the process counter `FPlatformTime::GetCPUTime().CPUTimePct`, normalized across 12 logical processors. **Game** is game thread time. **GPU** is mean valid `RHIGetGPUFrameCycles` time in milliseconds. **RSS** and **Private** are process working set and private memory at the end of the phase. The uncapped run did not measure dedicated GPU memory or plugin-only allocations.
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
& $editor $project @common -nullrhi -culture=en "-ExecCmds=Automation RunTests WorldMemo;Quit" `
    "-TestExit=Automation Test Queue Empty" "-ReportExportPath=$report"
if ($LASTEXITCODE) { throw "UE automation" }
$index = Get-Content -Raw -Encoding utf8 "$report\index.json" | ConvertFrom-Json
$index.tests | Format-Table fullTestPath,state
if ($index.failed -or $index.notRun -or $index.succeededWithWarnings -or $index.succeeded -lt 9) { throw "Incomplete test group" }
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

$exitId = [guid]::NewGuid().ToString("N")
$last = $common + $render + @("-WorldMemoLab=shutdown","-WorldMemoRun=$exitId",('"-UserDir='+$userRoot+'"'))
$run = Start-Process -FilePath $game -ArgumentList $last -Wait -PassThru -WindowStyle Hidden
if ($run.ExitCode) { throw "Game failed on shutdown" }
python Tests/check_lab.py "$lab\$exitId" --shutdown
if ($LASTEXITCODE) { throw "Final commit" }
```

#### 4 · Benchmark

```powershell
$folders = @()
foreach ($repeat in 1..3) {
    $id = [guid]::NewGuid().ToString("N")
    $params = $common + $render + @("-WorldMemoLab=bench","-WorldMemoRun=$id",
        ('"-UserDir='+$userRoot+'"'),'"-ExecCmds=t.MaxFPS 0"')
    $run = Start-Process -FilePath $game -ArgumentList $params -Wait -PassThru -WindowStyle Hidden
    if ($run.ExitCode) { throw "Benchmark failed" }
    $folders += "$lab\$id\bench"
}
python Tools/measurements.py @folders --csv "$dest\measurements"
if ($LASTEXITCODE) { throw "Missing counter or incomplete run" }
```

For the optional Windows GPU measurements, the [counter script](../../Tools/Measure-Gpu.ps1) starts a separate run with a 60 fps limit and writes gpu.csv under a fresh user directory. It requires the English GPU Engine, GPU Process Memory and System Up Time counter names. The last counter lets the collector detect exit when a process counter disappears. Its value is discarded. Missing counters or fewer than five intervals in any phase fail the run.

```powershell
.\Tools\Measure-Gpu.ps1 -Game $game -UserRoot $dest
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
