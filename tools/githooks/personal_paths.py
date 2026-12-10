#!/usr/bin/env python3
"""Refuse a commit or a push that carries a personal directory name or a personal e-mail.

CLAUDE.md forbids both ("Rules for docs", Wording; "Rules for code and tools", Git). This
file is the one definition of the check. The hooks beside it run it on what is about to be
committed or pushed, and re/tests/test_no_personal_paths.py runs it on every tracked file.

    personal_paths.py staged          the staged files and the commit identity (pre-commit)
    personal_paths.py message FILE    a commit message (commit-msg)
    personal_paths.py push REMOTE     every object about to be pushed; reads the hook's
                                      lines from standard input (pre-push)

Enable the hooks once per clone:  git config core.hooksPath tools/githooks
"""
from __future__ import annotations

import re
import subprocess
import sys

# The directory right under a home root, in any letter case and with either slash, single
# or doubled: Unix (`/home/name`), macOS (`/Users/name`), Windows (`C:\\Users\\name`) and
# the forms a Wine prefix prints (`C:\\users\\name`, `Z:\\home\\name`).
HOME_RE = re.compile(rb"(?i)[/\\]{1,2}(?:home|users)[/\\]{1,2}([A-Za-z0-9_.-]+)")
# What may stand in the account's place. A new entry needs a reason beside it.
PLACEHOLDERS = {b"user", b"p", b"...", b"name", b"public"}
# The only e-mail domain a commit of this repository may carry.
NOREPLY_DOMAIN = "users.noreply.github.com"
ZERO_SHA = re.compile(r"^0+$")


def find_personal_paths(data: bytes) -> list[tuple[int, str]]:
    """(line, name) for every home directory that is not a placeholder."""
    found = []
    for m in HOME_RE.finditer(data):
        if m.group(1).lower() not in PLACEHOLDERS:
            line = data.count(b"\n", 0, m.start()) + 1
            found.append((line, m.group(1).decode("utf-8", "replace")))
    return found


def is_noreply(email: str) -> bool:
    return email.strip().lower().endswith("@" + NOREPLY_DOMAIN)


def git(*args: str, stdin: bytes | None = None) -> bytes:
    return subprocess.run(("git",) + args, input=stdin, check=True,
                          stdout=subprocess.PIPE).stdout


def text(data: bytes) -> str:
    return data.decode("utf-8", "replace")


def ident_email(which: str) -> str:
    """The e-mail of GIT_AUTHOR_IDENT or GIT_COMMITTER_IDENT ("Name <mail> time zone")."""
    ident = text(git("var", which))
    return ident[ident.find("<") + 1:ident.rfind(">")]


def staged_problems() -> list[str]:
    problems = []
    names = git("diff", "--cached", "--name-only", "-z", "--diff-filter=ACMR").split(b"\0")
    for name in filter(None, names):
        path = text(name)
        data = git("cat-file", "blob", ":" + path)
        problems += [f"{path}:{line}" for line, _name in find_personal_paths(data)]
    for which in ("GIT_AUTHOR_IDENT", "GIT_COMMITTER_IDENT"):
        if not is_noreply(ident_email(which)):
            problems.append(f"{which}: the e-mail is not a {NOREPLY_DOMAIN} address")
    return problems


def message_problems(path: str) -> list[str]:
    with open(path, "rb") as f:
        data = f.read()
    return [f"the commit message, line {line}" for line, _name in find_personal_paths(data)]


def pushed_tips(remote: str, lines: list[str]) -> list[str]:
    """The rev-list arguments that select what the push would send to `remote`."""
    tips = []
    for line in lines:
        fields = line.split()
        if len(fields) == 4 and not ZERO_SHA.match(fields[1]):  # a zero local sha deletes
            tips.append(fields[1])
    return tips + ["--not", f"--remotes={remote}"] if tips else []


def push_problems(remote: str, lines: list[str]) -> list[str]:
    selection = pushed_tips(remote, lines)
    if not selection:
        return []
    problems = []
    # The commits: their messages and both identities.
    log = git("log", "--format=%h%x00%ae%x00%ce%x00%B%x01", *selection)
    for entry in filter(None, (e.strip(b"\n") for e in log.split(b"\x01"))):
        short, author, committer, body = entry.split(b"\0", 3)
        problems += [f"commit {text(short)}: the message, line {line}"
                     for line, _name in find_personal_paths(body)]
        for role, mail in (("author", author), ("committer", committer)):
            if not is_noreply(text(mail)):
                problems.append(f"commit {text(short)}: the {role}'s e-mail is not a "
                                f"{NOREPLY_DOMAIN} address")
    # The blobs: every file version the push would send, each read once.
    paths: dict[bytes, bytes] = {}
    for obj in git("rev-list", "--objects", *selection).splitlines():
        sha, _, path = obj.partition(b" ")
        paths.setdefault(sha, path)
    checked = git("cat-file", "--batch-check", stdin=b"\n".join(paths) + b"\n")
    for row in checked.splitlines():
        sha, kind = row.split()[:2]
        if kind != b"blob":
            continue
        data = git("cat-file", "blob", text(sha))
        problems += [f"{text(paths[sha])}:{line} (an earlier version, blob {text(sha[:8])})"
                     for line, _name in find_personal_paths(data)]
    return problems


def main(argv: list[str]) -> int:
    mode = argv[1] if len(argv) > 1 else ""
    if mode == "staged":
        problems, what = staged_problems(), "commit"
    elif mode == "message" and len(argv) > 2:
        problems, what = message_problems(argv[2]), "commit"
    elif mode == "push" and len(argv) > 2:
        problems, what = push_problems(argv[2], sys.stdin.read().splitlines()), "push"
    else:
        print(__doc__, file=sys.stderr)
        return 2
    if not problems:
        return 0
    print(f"{what} refused: personal data (CLAUDE.md, Wording and Git) in", file=sys.stderr)
    for problem in problems[:40]:
        print("  " + problem, file=sys.stderr)
    if len(problems) > 40:
        print(f"  and {len(problems) - 40} more", file=sys.stderr)
    print("A home directory is written as a placeholder (/home/user) or as a path relative "
          "to the repository.", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
