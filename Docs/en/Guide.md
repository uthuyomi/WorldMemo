# Field guide

[日本語](../ja/Guide.md) · [Install and first note](Install.md) · [Blueprint and C++](API.md) · [Storage](Data.md) · [GitHub Issues](GitHub.md)

## One inspection pass

Look at the problem from a useful angle. Press **F8**, type “Light leaks through the left post when the sun is low” and save with **Ctrl+Enter**. The camera, position and trace are sampled at opening. A screenshot, when available, is captured before the form. Continue walking. Save classification and assignment for a quieter moment.

Press **F7** later and search for `left post`. Select Lighting, set severity to 3, add tags such as `dusk, courtyard`, and write the time-of-day and approach in Reproduction. Set the status to In progress and save. After a change, return to the same angle, attach another capture and compare both images. Use Review to request a second check. Set Resolved after verifying the affected build.

## Default controls

| Key or control | Effect |
|---|---|
| F8 | Open Quick Memo. The only required field is the body. |
| Enter | New line in the body. Search when used in a search field. Complete IME conversion before saving. |
| Ctrl+Enter | Save and return to play from Quick Memo, or save the current edit in the notebook. Command+Enter is also handled. |
| Esc | Cancel the quick draft. In the notebook, a warning protects unsaved edits. Repeat the action to discard. |
| F7 | Open the notebook. Ctrl+F focuses the search field. |
| F6 | Toggle spatial markers. They start hidden. |
| F5 | Open the visible marker closest to the screen centre. |
| Tab, Shift+Tab, mouse | Move between focusable controls, click a row or a button, and scroll the details pane. |

The shortcuts use unmodified key presses in the focused game viewport. In PIE, F8 may conflict with eject. Remap it before playing, or use your own input action. If a menu, chat box or console has keyboard focus, close it and focus the viewport first. To use a controller, call the [Blueprint nodes](API.md) from your mapping context. Normal movement and look input are blocked while writing. In a networked game the simulation continues.

While Slate reports an active IME composition, Enter, Ctrl+Enter, Ctrl+F and Escape cannot trigger notebook actions. Finish or cancel the candidate in the IME, then save. Wait for the form to close before ending a session. A normal exit tries to finish queued saves, using text alone if a photo is pending. Unsaved drafts are temporary.

## Find and edit

- **Search** matches literal text, including Japanese, against body, steps, target, actor, component, asset, map path, category, status, assignee, build, id, tags and metadata. Use one substring. The tag box tests a whole tag. Press Enter or Find. Clear the inputs and choose the all-values entries to reset.
- **Filter and order** by map, category and status. Choose Updated, Created, Distance or Severity. Larger severity numbers sort first. Zero indicates unspecified. Distance is from the current camera or editor viewport to the recorded player location, with camera as fallback. Compare distances within one map. Refresh after a long walk.
- **Classify later**. General, Bug, Terrain, Architecture, Vegetation, Collision, Lighting, Material, Animation, NPC-AI, UI, Sound, Performance, Suggestion and Other are starting categories. Edit the Categories array to add, rename, reorder or remove options. The first item is the quick default. Historical strings are preserved. States are Open, In progress, Review, Resolved and On hold.
- **Select** by clicking a row. Checkboxes select for export. Page toggles the current 32 records. Selection carries across pages until filters or the trash view change. With no checks, Export uses the current note. Save edits first.
- **Undo edit** exchanges the current record with its previous stored version, creating a new revision. **Delete** is reversible. Select Trash, select a deleted note, then Restore. Click Trash again to return. An outdated edit is rejected. Copy your draft before Refresh and reapply it to the latest revision.
- **Editor**. Open Tools → WorldMemo in the level editor. Select a row and use Focus viewport with the corresponding map open. The tool moves the level viewport. No marker actor is saved in the level. Refresh to see newly recorded rows.

### Check the recorded position and target

Select a row and choose **Details**. The panel separates camera and player transforms, then lists the trace hit, actor, component, asset, level, timestamps, build, image references and extra information. Positions are in absolute centimetres including world-origin offsets. Angles are in degrees. **Copy XYZ** copies the inspection position. **Copy ID** copies the memo identifier. Press Escape to return to the notebook.

![Record details with separate camera and player locations](../media/details-en.png)

## Screenshots and comparison

Auto Capture defaults to on. The default PNG is limited to a 1,920-pixel long edge. Zero keeps the viewport resolution. Smaller images are never enlarged. Enable Use JPEG to use the 1–100 quality control. A high resolution may introduce a GPU readback stall even though compression and writing run on workers.

With Include UI off, the game back buffer excludes the overlaid Slate sheet. A HUD drawn directly into the scene or canvas may remain. With Include UI on, the capture targets the game viewport widget. Check HUD, chat, hidden debug information and user names before sharing. A competing screenshot request, HDR, an unavailable delegate or a capture timeout can leave a note without an image.

In play, save edits, position the camera and choose **+ Capture**. The notebook hides during capture. The new image is attached to that record. Its original spatial fields stay unchanged. Use < and > to choose the image. Compare shows the first capture alongside the selected capture. Choose **Expand** for a larger view. Switch between Single and Compare, or press Esc to return to the notebook. A record holds up to 16 images. **Detach** removes a reference after Save. Image files are retained for rollback and backup. See [image housekeeping](Data.md).

![Comparing two camera positions within the courtyard](../media/expanded-en.png)

## Revisit a location

**Guide** displays metres, turn angle and vertical difference. Look for the direction cue at the top of the viewport. Marker labels point to the traced hit if available. Without a hit they point to the recorded player or camera. Category colour, range, density and screen-space overlap limit visual clutter. Resolved markers are hidden by default. Use **Reset view** to remove guidance and leave a camera preview.

![Arrival cue at the recorded position and marker on the observed object](../media/markers-en.png)

The top guide measures your distance to the original inspection position. The category marker shows distance to the observed point. When you record a distant building, you can reach the recorded position while the building remains far away. For notes made in camera preview the inspection position is the camera.

The sample enables **Allow Travel**. For another project, enable it explicitly in a local development configuration. **Camera** temporarily previews the recorded camera without moving the pawn. **Go** tries to place the pawn on supporting ground at its recorded location. The two can be far apart, especially in third person. A local authoritative standalone session and matching project and map are required. No travel is available in Shipping or over the network. A request may wait for streaming for up to 12 seconds. Unsafe ground, blocking geometry or an unsupported pawn can prevent movement. Check the [API events](API.md) for the result. Preview is for visual inspection and does not rewind time, actors, weather, animation or game state.

Use F8 during a preview to record a follow-up. A **Camera preview** label identifies the new record. The notebook retains the real pawn and camera separately. Guidance and distance use the camera, and Go is unavailable for that record. Choose **Reset view** to return to your previous view.

## Settings reference

Use **Project Settings → Plugins → WorldMemo**. Project defaults live in `Config/DefaultGame.ini`. Restart the play session after changing settings that affect input or subsystem initialization.

| Group | Main options |
|---|---|
| General | Enabled, Shipping Notes, Allow Travel, Pause While Writing, Build Label. Pause only applies in standalone sessions that permit it. |
| Input | Shortcuts, Quick Key, List Key, Marker Key, Inspect Key. Choose distinct keys. |
| Display | System, English or Japanese language, light or dark theme, categories, marker distance (150 m), marker limit (32), Hide Resolved. |
| Capture | Auto Capture, Include UI, Max Image Edge, Use JPEG, JPEG Quality (90). |
| Storage | Storage Root, Project Key, Quota MiB (2,048 by default). Back up before changing the first two settings. |

For a team project keep machine-specific directories in local configuration. Never commit a personal storage path. Store exports in a protected location. **Copy Markdown** copies the current saved note to the system clipboard. **Export ZIP + files** writes JSON, Markdown, CSV and an archive under the project store. Follow [the exchange guide](Data.md) to transfer a report.
