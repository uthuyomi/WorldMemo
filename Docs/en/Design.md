# Design and integration choices

[日本語](../ja/Design.md) · [Install](Install.md) · [API](API.md) · [Verification](Verification.md)

## From a field note to a reusable plugin

The original field workflow was useful because a tester could keep walking, stop at a problem, write one sentence in Japanese and get back to the same view later. We kept the unmodified shortcut, the order of operations, a centre-of-view trace, a separate player and camera transform, optional screenshot, free text and visual review. [The migration tool](Data.md) reads the older text and image pairs without editing them.

The earlier implementation was tied to a particular character's input loop, UI mode, map landmarks and output drive. A global key and a project-specific screen could collide with another menu. A failed image or file operation could discard a report. Reusing those hooks would require each adopter to change their character. WorldMemo instead owns one session per local player. Its only persistent project setting is configuration chosen by the developer. A new record never creates a level Actor or modifies a map package. No source or assets from the original game are part of this distribution.

## Responsibility and data flow

The [plugin descriptor](../../Plugins/WorldMemo/WorldMemo.uplugin) declares a Runtime module and an Editor module. See Epic’s [plugin model](https://dev.epicgames.com/documentation/en-us/unreal-engine/plugins-in-unreal-engine) and [managed subsystems](https://dev.epicgames.com/documentation/en-us/unreal-engine/programming-subsystems-in-unreal-engine). The Editor depends on Runtime. The game links without the editor.

| Boundary | Code | Contract |
|---|---|---|
| Session | WorldMemoSubsystem | Local player lifetime, focused shortcuts, active controller, pause, input ownership, Blueprint events and teardown. |
| Observation | MemoCapture | Snapshot the camera, pawn, build and visibility hit on the game thread. Copy pixels before displaying the sheet. Resize and encode on a worker. |
| Notebook | MemoUI, MemoNotebook, MemoImages | Slate, 32-row pages, generation checks for late results, lazy thumbnails, expanded image comparison and dirty-state checks. |
| Storage | WorldMemoStore, MemoJson | Project-specific SQLiteCore store, bound SQL, versioned JSON and revision checks. Only plain data crosses the worker boundary. |
| Field navigation | MemoTravel, MemoMarkers | Optional world-space pins projected into the viewport, proximity query, navigation and transient preview. No saved marker actors. |
| Exchange | MemoExport, Tools | Local JSON, Markdown, CSV and ZIP. Offline import preparation, migration, journal recovery and a separate opt-in Issues client. |
| Level editor | WorldMemoEditor | Tools menu and dockable Slate panel, perspective viewport focus and a temporary partition region. |

A screenshot is optional. An encoding, storage or quota error on the photo path triggers a text-only save attempt. If the text itself cannot be committed, the sheet stays open with the draft. The screen readback and object creation are game-thread work. The UI delegates the main save, image decode, page query and export to workers. Synchronous C++ and Blueprint operations, trash/undo and some small edit actions can still block. See [API](API.md) for batch work and [Data](Data.md) for failure and recovery semantics.

### Input and presentation

[Slate in a game](https://dev.epicgames.com/documentation/unreal-engine/using-slate-ingame-in-unreal-engine) supports using the same code-defined panel in the viewport and editor. A focused multiline editor receives text. Closing restores the controller’s input counters, mouse and focus state. A custom input processor that polls devices independently of the viewport may still act while typing. Gate that code using Is Notebook Open. F8 is configurable because PIE and many host games already use it.

For a gamepad, custom chord, rebinding menu or platform-specific input, turn off built-in shortcuts and call the subsystem from [Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine). A host can use a [UMG widget](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-ui-designer-quick-start-guide-in-unreal-engine) or its own Slate skin. No input-mapping asset is injected. The English and Japanese UI uses a language selector and shared category/status IDs. Adding a language requires updating the text helpers and category labels and packaging the matching fonts and cultures. There is no automatic translation service.

### Why SQLite and JSON

| Approach | Read and write behavior | Recovery and interchange |
|---|---|---|
| One JSON file | Simple small examples. A change can rewrite every record and a filter can require loading everything. | Easy to inspect. A damaged file can affect all notes. |
| One text or JSON file per record | Isolates edits. Listing by tag or distance across many directories needs a separate index. | Convenient archival format. Grouped updates and duplicate checks need explicit coordination. |
| SQLiteCore with a JSON payload | Indexed recency and map queries, transactions, revision tests and bounded pages. Substring matching and distance sorting can still scan matching records. | SQLite journal recovery requires a compatible file system. JSON plus relative image references is the portable boundary. |

This comparison describes mechanisms. [Measurements](Verification.md) cover the selected implementation. A shared, serialized connection per canonical path avoids conflicting writers inside one process. Use local storage, one writing process at a time. Image bytes reside outside the DB. A crash between the file move and DB commit can leave an unreferenced image. A nonempty journal or WAL stops a normal open. Preserve the source and recover to another directory.

### Spatial safety

UE5 [large world coordinates](https://dev.epicgames.com/documentation/en-us/unreal-engine/large-world-coordinates-project-conversion-guidelines-in-unreal-engine-5) are recorded as double-precision centimetres including the world origin offset. The current origin is removed at use time. Camera, player and hit coordinates answer different questions. A view recorded from a remote preview stores its source ID and uses the preview camera as its inspection location. A renamed or deleted actor never invalidates the recorded coordinates.

[World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine) revisits request activation via a temporary streaming source and wait for completion. Ordinary streaming requests only a matching level already declared by the host and checks load and visibility. After a successful move a host streaming volume or player source must maintain the destination. A preview holds its temporary source until reset. A wrong map, an unsafe destination or a timeout rejects the action. Physical movement is limited to suitable upright sphere or capsule pawns on supporting ground. Runtime data layers, dynamically named Level Instances, custom gravity, moving platforms and actor-specific permissions require host checks. No automatic map travel or arbitrary asset loading is performed.

The [job queue](../../Plugins/WorldMemo/Source/WorldMemoRuntime/Private/WorldMemoRuntime.cpp) owns pending futures. It registers a ticker only while work is outstanding. A removed delegate can outlive engine synchronization objects, so the delegate owns no futures. At `OnEnginePreExit`, the queue stops accepting work, waits for workers and suppresses UI callbacks. Deferred text waiting for image encoding gets a final write attempt without the optional photo. Unsaved drafts and forced process termination are outside this mechanism.

## Related tools

The following comparisons are based on documentation and listings checked on 2026-12-28. They describe different use cases. No third-party source was incorporated or benchmarked.

| Tool | Documented use | How to use it with a WorldMemo workflow |
|---|---|---|
| [World Bookmarks](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-bookmarks) | Restore editor context such as a camera, regions and data layers. | Bookmark a work area in the editor. Capture observations across play sessions in WorldMemo. |
| [Doodle](https://dev.epicgames.com/documentation/unreal-engine/doodle-in-unreal-engine) | Draw over editor viewports and save review sketches. | Use a sketch to explain composition and retain the recorded gameplay location separately. |
| [Level Notes & Reviews](https://www.fab.com/listings/12bcace7-701f-4f16-8035-28b587c8f5ef) | Collaborative pins, actor attachment, assignment and review in editor or PIE. | Use WorldMemo for external, project-keyed feedback that preserves a historical point even if an actor moves. |
| [QA Pro](https://www.fab.com/listings/d6c69198-dab1-457f-924b-3ed7d3314f22?lang=en) | Packaged player bug reports with contextual data. | Use local review and selected exports when reports require inspection before sharing. |
| [BetaHub](https://github.com/betahub-io/unreal-plugin) and [JiraBugTracker-UE5](https://github.com/DanielKocan/JiraBugTracker-UE5) | Service-directed game reports or editor-to-Jira submission. | Adapt the public JSON in an external client. WorldMemo provides no account or upload in the game. |

These tools are independent. No direct importer, bidirectional synchronization or automatic integration with those products is implied.

## Distribution review

[MIT](../../LICENSE) covers this project's original source, docs and artwork. The court is assembled by code with references to resources in the user's UE installation. The repository includes no engine libraries, object code, uncooked engine assets or licensed game content. Engine plugins and their dependencies come from the user's installation. The demonstration shows the original sample in the running engine.

Review the current [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal?lang=en-US), especially sections 5 and 6(d), before public release. Epic specifies distribution channels for products including Engine Tools. Determine the classification and permitted channel for each package, particularly the editor integration. If those restrictions apply, use the applicable Epic-authorized route. An MIT notice alone does not grant rights over Epic material. Keep the repository private until the maintainer has reviewed licensing, contents, identity and distribution. This guide is not a legal determination.
