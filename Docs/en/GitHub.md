# GitHub Issues, optional

[日本語](../ja/GitHub.md) · [Data](Data.md) · [Security](../../SECURITY.md)

The Unreal plugin has no HTTP client or GitHub credential. It works without an account. **Copy Markdown** in the notebook is the simplest way to prepare a manual report. Paste it into a local draft, remove private details, check every field and choose the destination before posting. Copied Markdown can include extra metadata. The structured helper uses a smaller set of fields.

## Preview without a network

A `-journal`, `-wal` or `-shm` sidecar blocks the preview, POST and URL recovery before SQLite opens the file. Keep the sidecar. Close all writers and follow [recovery on a copy](Data.md#recovery) if necessary.

1. Save the note. Copy its 32-character id from the saved Markdown or notes.json and use Copy folder path to locate the database. Stop all games and editors using that folder. Make a [backup](Data.md#recovery).
2. Use a trusted local store, Python 3.10+ and the repository’s Tools directory. Do not run the helper on someone else’s SQLite file. The preview opens the database read-only, checks the schema and prints the destination, labels, proposed title and complete body. Reading and previewing require no GitHub CLI or network.
3. Review the text, build label, coordinates, paths and screenshot filenames. Treat the terminal and its scrollback as potentially visible to others. The helper omits the assignee, extra metadata, binary images and logs. It cannot recognize every secret in free text.

## Create one issue

For posting, install [GitHub CLI](https://cli.github.com/) separately and sign in to GitHub.com using its [browser login and credential store](https://cli.github.com/manual/gh_auth_login). Verify that a secure credential manager is available. Avoid plaintext fallback and insecure storage. Never paste a token into WorldMemo, configuration, command arguments, a report, a build or a commit. The adapter removes token overrides and debug logging variables from its child environment and never prints the CLI authentication response. It only targets GitHub.com.

Run the first command for a preview. Repeat `--label` for additional labels. Use the second command only after deciding to post. The helper requires an interactive terminal and the exact confirmation text displayed after a second preview. A mismatched response cancels. AI agents must leave this confirmation to the user.

```powershell
$db = Read-Host "Path to worldmemo.sqlite"
$id = Read-Host "32-character note id"
$repo = Read-Host "owner/repository"
python Tools/issue.py $db $id --repo $repo --label bug
# Only after reviewing the preview and choosing to send
python Tools/issue.py $db $id --repo $repo --label bug --send
```

The helper calls the documented [Create an issue REST endpoint](https://docs.github.com/en/rest/issues/issues#create-an-issue) through [gh api](https://cli.github.com/manual/gh_api). The signed-in account must have access to the target and appropriate Issues permissions. GitHub may omit labels the caller lacks permission to apply. See [REST authentication](https://docs.github.com/en/rest/authentication/authenticating-to-the-rest-api). The returned URL is checked against the chosen repository and stored in issueUrl with a new revision. Refresh the notebook before editing. Repeated calls return the saved link.

## Uncertain response or duplicate prevention

The helper reserves the id in the store’s worldmemo_issues table before a POST and rechecks the revision, complete note and attempt state after confirmation. Cancelling the first confirmation leaves the schema unchanged. A changed record aborts. A timeout, process exit or failed API response leaves the result pending. No automatic retry occurs. An issue may already exist even after a timeout.

- Open the intended repository. Check recent issues and the **raw Markdown** for the marker `<!-- worldmemo:<id> -->`. Check the title and content as well. A hidden comment may not be searchable.
- If the issue exists, link it locally with `python Tools/issue.py $db $id --repo $repo --recover $url`, after assigning its real URL to `$url`. Recovery checks the URL syntax and destination. Verify the remote issue yourself.
- Only after confirming no issue exists, use `--send --retry` with the same repository and intended labels. This requires a new confirmation beginning with RETRY. There is no automatic remote deduplication across separate database copies. Reconcile older backups and manual posts before retrying.
- On cancellation, no POST occurs. On missing CLI, offline or access failure, the game remains usable. Keep the local note. Use the manual option when useful.

## Images

The documented issue creation fields do not accept a local binary upload. The helper sends image reference strings only. After reviewing images, attach them with the [supported GitHub web editor](https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/attaching-files) by dragging, pasting or selecting a file. Review visibility, repository policy and file limits first. Do not use undocumented attachment endpoints. A copied local path does not make an image available to other people.
