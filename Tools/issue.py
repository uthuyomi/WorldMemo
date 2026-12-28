#!/usr/bin/env python3
"""Optional GitHub.com adapter. Uses an existing gh login. Preview is entirely offline."""
import argparse
import datetime as dt
import json
import os
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import sys
import unicodedata


def clean(text):
    # Do not let terminal controls or bidi overrides hide preview content.
    return "".join(c if c in "\n\t" or unicodedata.category(c) not in ("Cf", "Cc", "Cs")
                   else "\ufffd" for c in text)


def preview(note):
    lines = clean(note["body"]).strip().splitlines()
    if not lines:
        raise ValueError("the note has no text")
    title = lines[0][:110]
    title = "[WorldMemo] " + title
    picked = {key: note[key] for key in (
        "id", "project", "map", "level", "category", "severity", "status", "tags",
        "hasPlayer", "player", "playerRotation", "hasCamera", "camera", "cameraRotation",
        "fov", "hasHit", "hit", "actor", "component", "asset", "build", "engineVersion",
        "projectVersion", "createdUtc", "images")}
    # Indented literal blocks keep note-provided links, mentions and HTML inert.
    def literal(s):
        return "\n".join("    " + line for line in clean(s).splitlines())
    body = "## Observation\n\n" + literal(note["body"])
    for key, label in (("target", "Target"), ("steps", "Reproduction")):
        if note.get(key):
            body += "\n\n## " + label + "\n\n" + literal(note[key])
    body += "\n\n## Context\n\n" + literal(json.dumps(picked, ensure_ascii=False, indent=2))
    body += "\n\n<!-- worldmemo:" + note["id"] + " -->"
    if len(body) > 64000:
        raise ValueError("shorten this observation before sending")
    return title, body


def api(repo, payload):
    executable = shutil.which("gh")
    if not executable:
        raise RuntimeError("install GitHub CLI and sign in first")
    env = dict(os.environ)
    for key in ("GH_DEBUG", "GITHUB_TOKEN", "GH_TOKEN", "GH_ENTERPRISE_TOKEN", "GITHUB_ENTERPRISE_TOKEN"):
        env.pop(key, None)
    env.update(GH_HOST="github.com", GH_NO_UPDATE_NOTIFIER="1", GH_PROMPT_DISABLED="1")
    reply = subprocess.run([executable, "api", "--hostname", "github.com",
                            "--method", "POST", "repos/"+repo+"/issues", "--input", "-"],
                           input=json.dumps(payload).encode(), stdout=subprocess.PIPE,
                           stderr=subprocess.DEVNULL, shell=False, timeout=45, env=env)
    if reply.returncode != 0:
        raise RuntimeError("request failed; check GitHub for the marker before retrying")
    try:
        result = json.loads(reply.stdout)["html_url"]
        if not isinstance(result, str):
            raise TypeError
        return result
    except (ValueError, TypeError, KeyError):
        raise RuntimeError("invalid response; check the issue marker before retrying") from None


def attach(db, uid, repo, url):
    if len(url) > 1024 or not re.fullmatch("https://github[.]com/" + re.escape(repo) + "/issues/[1-9][0-9]*", url, re.I):
        raise ValueError("unexpected issue URL")
    with db:
        db.execute("BEGIN IMMEDIATE")
        version, raw = db.execute("SELECT rev,payload FROM notes WHERE id=?", (uid,)).fetchone()
        note = json.loads(raw)
        if note["issueUrl"] and note["issueUrl"] != url:
            raise ValueError("this note already has an issue")
        if not note["issueUrl"]:
            note.update(issueUrl=url, revision=version+1,
                        updatedUtc=dt.datetime.now(dt.timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z"))
            db.execute("UPDATE notes SET previous=payload,payload=?,updated=?,rev=? WHERE id=?",
                       (json.dumps(note, ensure_ascii=False), note["updatedUtc"], note["revision"], uid))
        db.execute("UPDATE worldmemo_issues SET url=? WHERE id=?", (url, uid))


def submit(db, uid, repo, labels=(), *, send=False, recover=None, retry=False, confirm=input, transport=api):
    if not re.fullmatch("[0-9a-f]{32}", uid) or not re.fullmatch(r"[\w-]{1,100}/[\w.-]{1,100}", repo, re.ASCII):
        raise ValueError("expected a lower-case 32-digit ID and owner/repository")
    if repo.split("/")[1] in (".", "..") or any(not label or clean(label)!=label or not label.isprintable() for label in labels):
        raise ValueError("invalid repository or labels")
    if db.execute("PRAGMA user_version").fetchone()[0] not in (1, 2):
        raise ValueError("unsupported store version")
    row = db.execute("SELECT rev,payload FROM notes WHERE id=? AND trash=0", (uid,)).fetchone()
    if not row:
        raise ValueError("active note not found")
    rev, raw = row
    note = json.loads(raw)
    if note.get("schemaVersion") != 1 or note.get("id") != uid or note.get("revision") != rev:
        raise ValueError("unsupported note")
    if note["issueUrl"]:
        print("Already linked:", clean(note["issueUrl"]))
        return note["issueUrl"]
    title, body = preview(note)
    print("Repository:", repo, "\nLabels:", ", ".join(labels), "\nTitle:", title, "\n\n"+body)
    print("\nImage paths are local. No images, assignee, log or extra metadata will be sent.")
    if not (send or recover):
        print("Offline preview. Use --send for a confirmation prompt.")
        return None

    exists = db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='worldmemo_issues'").fetchone()
    prior = None
    if exists:
        prior = db.execute("SELECT repo,url,attempts FROM worldmemo_issues WHERE id=?", (uid,)).fetchone()
    if retry and not prior:
        raise ValueError("no pending attempt")
    if prior:
        if prior[0].casefold() != repo.casefold():
            raise ValueError("previous attempt targets a different repository")
        if prior[1]:
            attach(db, uid, repo, prior[1])
            return prior[1]
        if not (retry or recover):
            raise RuntimeError("outcome unknown; check marker on GitHub; use --recover URL or --send --retry")
    if recover:
        if not prior:
            raise ValueError("no pending attempt")
        attach(db, uid, repo, recover)
        return recover
    expected = ("RETRY " if prior else "POST ") + repo + " " + uid[:8]
    if prior:
        print("A failed response can still mean a created issue. Retry only after checking GitHub.")
    if confirm("Confirm / 確認 — type " + expected + " > ") != expected:
        print("Cancelled")
        return None

    # Reserve before POST. A crash or timeout cannot cause an automatic duplicate.
    with db:
        db.execute("BEGIN IMMEDIATE")
        now = db.execute("SELECT rev,payload FROM notes WHERE id=? AND trash=0", (uid,)).fetchone()
        db.execute("CREATE TABLE IF NOT EXISTS worldmemo_issues(id TEXT PRIMARY KEY,repo TEXT,url TEXT,attempts INTEGER)")
        current = db.execute("SELECT repo,url,attempts FROM worldmemo_issues WHERE id=?", (uid,)).fetchone()
        if now != row or current != prior:
            raise RuntimeError("note or request changed; preview again")
        db.execute("INSERT OR REPLACE INTO worldmemo_issues VALUES (?,?,NULL,?)",
                   (uid, repo, prior[2]+1 if prior else 1))
    url = transport(repo, dict(title=title, body=body, labels=list(labels)))
    attach(db, uid, repo, url)
    print(url)
    return url


def open_store(path, *, write=False):
    """Stop before SQLite can recover a hot journal in place. Close UE first."""
    file = path.resolve(strict=True)
    if not file.is_file() or path.is_symlink():
        raise ValueError("expected a regular, trusted local database")
    for suffix in ("-journal", "-wal", "-shm"):
        sidecar = Path(str(file) + suffix)
        if sidecar.exists() or sidecar.is_symlink():
            raise ValueError("close all writers and check recovery on a copy before using Issues")
    return sqlite3.connect(file.as_uri() + ("?mode=rw" if write else "?mode=ro"), uri=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("database", type=Path)
    p.add_argument("id")
    p.add_argument("--repo", required=True)
    p.add_argument("--label", action="append", default=[])
    group = p.add_mutually_exclusive_group()
    group.add_argument("--send", action="store_true")
    group.add_argument("--recover", metavar="ISSUE_URL")
    p.add_argument("--retry", action="store_true")
    args = p.parse_args()
    if args.retry and not args.send:
        p.error("--retry requires --send")
    if args.send and not sys.stdin.isatty():
        p.error("posting requires interactive confirmation")
    db = open_store(args.database, write=bool(args.send or args.recover))
    try:
        db.execute("PRAGMA trusted_schema=OFF")
        submit(db, args.id, args.repo, args.label, send=args.send, retry=args.retry, recover=args.recover)
    finally:
        db.close()


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, ValueError) as exc:
        sys.exit(str(exc))
    except (OSError, sqlite3.Error, subprocess.SubprocessError, TypeError, KeyError, EOFError):
        sys.exit("No automatic retry. Check database, login and issue marker before continuing.")
