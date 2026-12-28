# Blueprint and C++ guide

[日本語](../ja/API.md) · [Install](Install.md) · [Data model](Data.md) · [Inspection workflow](Guide.md)

WorldMemo registers a local player subsystem. Keep your own GameMode, HUD, pawn, input mappings and controller. The built-in shortcuts listen to the primary player's focused viewport. In split screen the default sheet covers the viewport. Use explicit player references and a custom layer for independent player UIs.

## Blueprint recipe 1 · open a quick note

1. Enable the plugin and restart the editor. In your existing **Player Controller** Blueprint add a one-shot input event. With [Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine), use **Started** on a digital action, with a key mapped in the host’s existing input context. Choose a free key.
2. Search the Blueprint action menu for **World Memo Subsystem** under Local Player Subsystems. Use the getter for your local player controller. In a widget, use Get Owning Player. In a multiplayer host branch on **Is Local Controller**. Check Is Valid before calling the subsystem.
3. Connect Started to **Open Quick Memo** on the subsystem. Branch on the returned bool. A true result means the workflow started. The sheet appears after capture. It may open with just text. Keep this call off Event Tick.
4. On Begin Play bind an event once to **On Saved**. Break the World Memo struct to get Id, Revision, Images and Body. Call **Read Memo** with the returned Id to confirm persistence. Bind a second action to **Open Notebook**.
5. If you own all input routing, disable Shortcuts in project settings or call **Set Shortcuts Enabled** with false for the session. Closing the sheet restores move, look and pause ownership. Custom systems that poll raw device state can gate their own polling on **Is Notebook Open**.

## Blueprint recipe 2 · a custom UMG form

Connect your action to **Snapshot**, then promote the return value to a *variable* named Draft. This fixes the capture position before the user types. Show your widget. On Submit use **Set Members in World Memo** on Draft, expose only Body and any optional fields, then connect Draft by reference to **Save Memo**. Keep Draft on failure. On success retain its new revision. Read it back by Id before a subsequent edit. To list records use **Make World Memo Query → Search Memos → For Each Loop**. Set Limit to 32 and increase Offset by 32 to page while Offset + returned rows is less than Total. Keep the plugin's built-in form for automatic game screenshots. Snapshot only collects spatial and build information.

See Epic’s [subsystems](https://dev.epicgames.com/documentation/en-us/unreal-engine/programming-subsystems-in-unreal-engine) and [UMG quick start](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-ui-designer-quick-start-guide-in-unreal-engine). The repository includes a [compiled Blueprint test](../../Plugins/WorldMemo/Source/WorldMemoEditor/Private/Tests/WorldMemoGraphTest.cpp) and the [sample client](../../Source/WorldMemoLab/FieldLabCheck.cpp).

### Check insert and update behavior

| Action | Expected result |
|---|---|
| Set Body on the captured Draft to “Check the surface”, add the tag `courtyard` and the Metadata key `lightingPass` with the value `afternoon`. Call Save Memo once. | The call returns true. Read Memo by Id returns Revision 1 and preserves the text, tag and value. |
| Copy the result to two variables named Old and Working. Set only Working’s Status to `Review` and save Working. | A fresh read returns Revision 2 and the Review status. |
| Call Save Memo with Old. | The call returns false. Revision 2 is intact. Reload the current record, display the differences and decide which changes to apply. |

Wire a **variable** to the input. Calling Snapshot again on every submit creates a fresh Id and inserts another note. The `ImportObservation` and `RecordObservation` custom events in `WorldMemo.API.CompiledBlueprint` exist only in the generated test graph. Use your own input events in your project.

## C++ example

Add `PrivateDependencyModuleNames.Add("WorldMemoRuntime");` to the host module constructor in Build.cs. If your public headers expose the types, declare a public dependency. Build the Editor target again. Use these helpers on the game thread in a game module.

```cpp
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "WorldMemoSubsystem.h"

bool ReportSurface(APlayerController* PC, const FString& Observation, FString& Id)
{
    Id.Reset();
    ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
    auto* Book = Player ? Player->GetSubsystem<UWorldMemoSubsystem>() : nullptr;
    if (!Book || Observation.TrimStartAndEnd().IsEmpty()) return false;

    FWorldMemo Note = Book->Snapshot();
    if (Note.Id.IsEmpty()) return false;
    Note.Body = Observation;
    Note.Category = TEXT("Material");
    Note.Tags.Add(TEXT("courtyard"));
    Note.Metadata.Add(TEXT("lightingPass"), TEXT("afternoon"));
    if (!Book->SaveMemo(Note)) return false;
    Id = Note.Id;
    return true;
}

bool RequestReview(UWorldMemoSubsystem* Book, const FString& Id)
{
    FWorldMemo Row;
    if (!Book || !Book->ReadMemo(Id, Row)) return false;
    Row.Status = TEXT("Review");
    return Book->SaveMemo(Row);
}
```

## Public contract

| API | Result and intended use |
|---|---|
| OpenQuickMemo, OpenNotebook | Start a viewport sheet. False when already busy or no usable session exists. |
| IsNotebookReady | True after paint and completion of the current query, write and visible thumbnail work. Image decoding may still have failed. Use a timeout when automating input. |
| CloseNotebook, IsNotebookOpen | Force-close either sheet or check whether it owns input. Programmatic close discards unsaved edits. A submitted worker may still finish. |
| Snapshot, SaveMemo | Capture spatial context then insert or update one record. New revisions start at 1. A successful save replaces the input struct. A stale revision fails. Reload and reconcile before retrying. |
| ReadMemo, SearchMemos | Read active records by id, or page results with filters and a total. Use bTrash on a query to read deleted notes. |
| DeleteMemo | Pass the record and false to move it to Trash, true to restore. Keep the original project and revision. |
| ExportMemos, ImportMemos | Supply a record array for export or a trusted JSON filename for import. Branch on success before reading directory or counts. No network activity. |
| SetMarkersVisible, InspectMarker | Toggle the projected markers or open the visible marker nearest screen centre. |
| NavigateToMemo, ClearNavigation | Guide to a recorded location in the current map, then clear the guide. |
| Revisit, EndCameraPreview | Request a checked pawn move or pass CameraOnly for a temporary view. EndCameraPreview restores the previous view and cancels pending travel. |
| OnSaved | Successful local saves through the subsystem or its runtime sheet. Imports, direct store operations and trash changes are separate. |
| OnTravelFinished | A started request reports success and a machine-readable reason. Typical outcomes are moved, preview, unsafe, blocked, context, bounds, camera or timeout. A rejected request returns false immediately. Cancellation drops its callback. |

## Integration boundaries

- **UI**. Use the subsystem with your own UMG or Slate widgets. A Slate host may embed `WorldMemoWidgets::Notebook` and supply `FWorldMemoPanelActions` from [WorldMemoWidgets.h](../../Plugins/WorldMemo/Source/WorldMemoRuntime/Public/WorldMemoWidgets.h). Pass only actions you can support. Shared styles and translations are in MemoUI.cpp. Keep persisted category and status tokens stable when translating. See [Slate in game](https://dev.epicgames.com/documentation/unreal-engine/using-slate-ingame-in-unreal-engine).
- **Editor integration** uses the editor-only dependency `WorldMemoEditor`. Embed the Tools panel with `IWorldMemoEditorModule::CreateNotebook(OnClose)`. `FocusMemo` moves a perspective view on the current map. Destroy any custom panel before unloading the module and call `ReleaseRegion()` to release a temporarily loaded region.
- **Markers**. `FWorldMemoStore::QueryMarkers(Map, Eye, RadiusCm, Limit, bHideResolved, Out)` returns up to 500 pins in the given sphere ordered by distance from Eye. Use absolute coordinates and centimetres. `FWorldMemoMarker` contains Id, Category and Position. Call `Find` when you need the body. The standard overlay requests up to three times its visible limit roughly every two seconds and suppresses overlapping screen labels.
- **Storage**. The synchronous Blueprint calls suit small operations. For batches resolve `FWorldMemoStore::DefaultRoot()`, `ProjectKey()`, the enabled policy and quota on the game thread. Hand plain data to a worker, construct a fresh store there, call `Open`, check each result and read `Error()` on failure. Marshal the result back to the game thread before touching UObjects. Use one store object per caller. Matching paths share a serialized SQLite connection in process. Avoid network shares and concurrent writers in other processes. Do not call the storage API every frame.
- **Interchange**. Use `Encode` and `Decode` for a single record, `Import` and `Export` for an envelope. Use Metadata for bounded strings. Treat all imported data as untrusted. Never load assets or invoke console commands from imported strings.
- **Build policy**. The UI and subsystem enforce the settings. A native caller of the low-level store is responsible for its own permissions. Keep tools out of player-facing builds and never add an RPC that accepts a destination. See [public headers](../../Plugins/WorldMemo/Source/WorldMemoRuntime/Public) and [agent instructions](Agents.md).
