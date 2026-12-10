"""No personal directory name in any tracked file (CLAUDE.md, "Rules for docs", Wording).

A home directory is written with a placeholder (`/home/user`, `/home/...`), never with a
real account name. The test reads every tracked text file, so a slip fails before a commit.
"""
import re
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]

# The directory right under a home root: Unix, macOS, and Windows with one or two backslashes.
HOME_RE = re.compile(rb"(?:/home/|/Users/|[A-Za-z]:\\\\?Users\\\\?)([A-Za-z0-9_.-]+)")
PLACEHOLDERS = {b"user", b"p", b"...", b"name", b"Public"}


def tracked_files() -> list[Path]:
    try:
        out = subprocess.run(["git", "-C", str(REPO_ROOT), "ls-files", "-z"],
                             check=True, capture_output=True).stdout
    except (OSError, subprocess.CalledProcessError):
        pytest.skip("not a git checkout")
    return [REPO_ROOT / name.decode("utf-8", "surrogateescape")
            for name in out.split(b"\0") if name]


def find_personal_paths(data: bytes) -> list[tuple[int, str]]:
    """(line, name) for every home directory that is not a placeholder."""
    found = []
    for m in HOME_RE.finditer(data):
        if m.group(1) not in PLACEHOLDERS:
            line = data.count(b"\n", 0, m.start()) + 1
            found.append((line, m.group(1).decode("utf-8", "replace")))
    return found


def test_finder_flags_a_name_and_passes_placeholders():
    name = b"some" + b"body"
    assert find_personal_paths(b"x\nPROJ=/home/" + name + b"/repo\n") == [(2, name.decode())]
    assert find_personal_paths(b"C:\\Users\\" + name + b"\\Saved Games") == [(1, name.decode())]
    assert find_personal_paths(b"see /home/user/x, /home/... and `/home/`") == []
    assert find_personal_paths(b"C:\\\\Users\\\\p\\\\Saved Games") == []


def test_no_personal_directory_in_tracked_files():
    bad = []
    for path in tracked_files():
        if not path.is_file():
            continue
        data = path.read_bytes()
        if b"\0" in data[:4096]:
            continue
        for line, _name in find_personal_paths(data):
            bad.append(f"{path.relative_to(REPO_ROOT).as_posix()}:{line}")
    assert not bad, "a personal directory name in: " + ", ".join(bad)
