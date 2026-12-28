# Data, transfer and recovery

[日本語](../ja/Data.md) · [JSON Schema](../../Schema/worldmemo-v1.schema.json) · [Example](../../Examples/notes.json) · [Agent workflow](Agents.md)

## Find the right store

In the notebook select **Copy folder path**. The last folder is the project key. Its parent is **Storage Root**. The default base is the host’s `ProjectSavedDir()/WorldMemo`. Editor and packaged games can have different Saved directories. An explicit key takes precedence, then the project GUID in lower-case digits, then the project name. Use a stable ASCII key with letters, digits, underscores or hyphens. A key is case-sensitive. A copy of a game may retain its original GUID. Assign a separate key to independent projects that share a base.

```text
<base>/<project-key>/
  worldmemo.sqlite
  images/<32 lowercase hex digits>.png   or .jpg
  inbox/notes.json
  backups/<id>.sqlite
  exports/WorldMemo-<id>/
    notes.json   notes.md   notes.csv   WorldMemo.zip
    images/      missing-images.txt (when needed)
```

The active store is SQLite through Unreal’s SQLiteCore plugin. A row includes a complete JSON payload, the previous payload, search fields and an optimistic revision. Writes use transactions. Images use unique, immutable filenames and an intermediate file. The UI can save the body without a failed capture. A crash can leave an unused image, a partial export or a rollback journal. **Never remove a journal or replace the database in place to fix a failed open.** See [recovery](#recovery) below.

The default quota is 2,048 MiB. The supported setting is 8–65,536 MiB. It accounts for SQLite pages and registered media, including retained attachments. It does not cap separate exports, backups, partial files or unregistered files. Leave room for the database, temporary data and exported copies. An over-quota save fails without replacing a prior revision. Move to a larger volume or increase the limit before retrying.

### Internal database upgrades

SQLite `user_version` is 2. Opening an internal version 1 store checks the project identity and builds a marker index in one transaction. The note text, IDs, images and revisions are preserved. Each map pin uses the original hit if available, falling back to the inspection position. Records lacking a map or a known point have no pin. First use reads every row once, which can take time for a large store.

Close the host and copy the full store before upgrading. Invalid rows or a quota failure roll back the migration. To revert, use that copy at a separate location with the earlier binary. The JSON exchange format stays at version 1.

## Record contract, version 1

The exchange file is UTF-8. Its root has numeric `schemaVersion` equal to 1 and a `notes` array. Each record repeats `schemaVersion`. All fields below are present in an export. Use empty strings, arrays, objects or the availability flags when data is unavailable. The [machine-readable schema](../../Schema/worldmemo-v1.schema.json) specifies the limits. The Windows runtime counts UTF-16 code units, so some characters use two units.

| Fields | Meaning |
|---|---|
| id, revision, project | Nonzero GUID in 32 lower-case hexadecimal digits, version counter and project namespace. A new in-memory draft has revision 0. Saving it starts at 1. |
| createdUtc, updatedUtc | ISO 8601 UTC timestamps ending in Z. Updated cannot precede creation. |
| map, mapName, level | Long world package with PIE prefix removed, short display name, and hit actor’s level package if available. |
| body, target, steps | Required nonblank observation (16,384 units), optional repair target (1,024) and reproduction steps (8,192). |
| category, status, severity | Text tokens up to 80 and 64 units. Severity is an integer from 0 to 5. Translated UI names do not change persisted tokens. |
| assignee, tags | Optional 128-unit name. Up to 32 unique single-line tags of up to 128 units each. |
| hasPlayer, player, playerRotation | Availability, pawn centre and rotation. |
| hasCamera, camera, cameraRotation, fov | Availability, view location, view rotation and field of view in degrees. Zero FOV means unavailable. |
| hasHit, hit, actor, component, asset | Centre trace availability, impact point and descriptive strings observed at that time. Paths can be stale or empty. Never use them as executable commands or automatic loads. |
| engineVersion, projectVersion, build | Engine string, configured project version and a host label or platform/configuration/build fallback. |
| images | Up to 16 unique paths relative to the store or export folder. Only `images/<32 lowercase hex digits>.png` and `.jpg` are allowed. |
| issueUrl | Optional Issue link. Empty until linked. No authentication material belongs here. |
| metadata | Up to 64 string pairs, nonempty keys up to 128 units and values up to 2,048. Use these for extensions. |

Vectors are **[X, Y, Z] in absolute Unreal centimetres**. Add the current world origin to local positions on capture. Subtract the current origin before moving. Rotations are **[pitch, yaw, roll] in degrees**. A zero vector can be valid. Check its flag. Actor strings identify a historical target and are never a guarantee that the object still exists. A long world package and an absolute coordinate are the primary spatial context. Level instances with changed transforms, renamed worlds and moved actors need manual review.

The reader bounds the file to 64 MiB, 10,000 records and a nesting depth of 12. Each encoded record must fit 524,288 units. Invalid types, time ordering, project mismatches, invalid image paths, nonfinite or out-of-range values, and unsupported versions fail validation. New custom fields should go in metadata. Unknown members are not preserved by a decode/encode cycle. Use smaller batches if data exceeds the limits.

**A note taken during camera preview** reserves `metadata["worldmemo.previewOf"]` for the ID of the original memo. With `hasPlayer` true, `player` still records the real pawn left at the departure point. Use `camera` for navigation and disable pawn relocation for this note. The target surface is `hit` only if `hasHit` is true. The reference never loads another note or asset automatically.

## Exchange

**Export ZIP + files** writes all formats together in a new export directory. The Markdown contains literal text, coordinates, images and complete record JSON. CSV quotes cells, prefixes spreadsheet formula-like values with a single quote and includes a recordJson column. Read CSV as UTF-8. The JSON is the authoritative transfer format. The archive is an unencrypted, store-only ZIP. If an image is unavailable, the reference remains and missing-images.txt lists it. Treat a report as private until reviewed.

To import only records, place notes.json in the destination store’s inbox folder. For media, put validated files under the destination store’s images folder. Import never downloads URLs or follows asset paths. It retains missing references. Choose **Import inbox** or call Import Memos with an explicit JSON path. Matching ids, including trashed records, are skipped. A second import does not update edits. An invalid record rejects the batch. No automatic cross-project remapping occurs.

For an archive use the optional offline helper with Python 3.10 or later. The first call verifies paths, structure, CRCs, file limits and image headers without extraction. Header checks cannot guarantee a safe decoder input. Use only trusted images. The second call creates a fresh directory with `images/` and `inbox/notes.json`. It never extracts arbitrary archive entries. A JSON input stages only text and references.

```powershell
# PowerShell, run in the repository root
$store = Read-Host "Closed project-key directory"
$key = Split-Path $store -Leaf
$zip = Read-Host "Path to a WorldMemo.zip export"
python Tools/inbox.py $zip --project $key
if ($LASTEXITCODE) { throw "Export was rejected" }
$stage = Read-Host "New staging folder"
python Tools/inbox.py $zip --project $key --stage $stage
```

With the game and editor closed, back up the target. Copy the two staged folders into the project-key directory. Keep existing images, compare same-name files and reject mismatches. Move any previous inbox to a safe archive first. Reopen WorldMemo, choose Import inbox and verify counts, a non-ASCII observation, a location and an attached image. Retain the original export.

## Migrate older field notes

The converter reads one folder per observation with a UTF-8 `メモ.txt` and optional `現場.png`. It expects the Japanese labels for timestamp, identifier, version, player and camera coordinates, rotation and optional trace fields. It takes the last separator as the record boundary. See the [synthetic fixture](../../Tests/test_tools.py). Choose the real destination package and UTC offset for the original recording. The example uses UTC+9. Split data across offset changes when needed.

```powershell
$legacy = Read-Host "Legacy folder containing one subdirectory per note"
$stage = Read-Host "New staging folder outside the source"
$key = Read-Host "Exact destination project key"
python Tools/migrate.py $legacy $stage --project $key --map /Game/Maps/Courtyard --utc-offset-minutes 540
```

The converter never writes to the original tree. UUIDv5 from the project and source identifier makes repeated conversions stable. Raw record details, the original time and image digest go into metadata. Missing or invalid PNGs leave a text record with imageUnavailable. Unknown player rotation is zeroed. The camera rotation remains available. Check the staged manifest with Tools/inbox.py and follow the exchange steps above. **The original footer may contain private context. Review it before sharing.**

## Recovery

1. Before an upgrade, use **Backup** to write a verified SQLite snapshot under backups. Back up **images** as well. The database snapshot alone cannot restore image bytes. For a whole-store backup, stop every game, editor and helper using that folder, then copy the complete directory to protected storage. Keep several dated copies.
2. If a write was interrupted, close every host. Preserve the entire affected folder, including any `-journal`. The UE 5.6.1 embedded file system did not automatically roll back a hot journal in testing. WorldMemo refuses to open a store with a nonempty rollback journal or WAL. Never discard the companion file or open an untrusted SQLite database.
3. Use the bundled recovery helper on a **trusted, closed** local store. Use a new, nonexistent base outside the original. The folder passed as store must have the exact project key as its name.

```powershell
$store = Read-Host "Closed project-key directory"
$newBase = Read-Host "New storage base outside the old one"
python Tools/recover.py $store $newBase
```

The helper copies the database and journal, lets Python’s native SQLite reader recover that copy, checks database integrity, project identity, revisions, payloads and referenced images, then publishes a fresh base. It leaves source bytes untouched. To restore a specific Backup snapshot instead, append `--backup <id>.sqlite` with the actual filename from backups. Optional `--omit-images` preserves references but skips the files. The new base holds a recovered database and media. Exports, backups and inbox history remain in the original.

4. Set **Storage Root** to the new base, retain the same Project Key, restart and compare active count, trash, images, previous revisions and issue links. For an older snapshot, reconcile the Issue ledger with the remote repository before posting. If checks fail, retain all files and try a known good backup. The helper does not repair arbitrary physical damage or WAL stores.
5. Detach, undo and trash intentionally preserve recovery data. Do not remove seemingly unused files without checking previous revisions, trash and backups. For a compact archive export the records you need and import into a fresh base. This loses history, deleted rows and pending Issue attempts. Retain the older store offline for reconciliation.
