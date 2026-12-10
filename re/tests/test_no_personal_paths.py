"""No personal directory name in any tracked file (CLAUDE.md, "Rules for docs", Wording).

A home directory is written with a placeholder (`/home/user`, `/home/...`), never with a
real account name. The check itself lives in `tools/githooks/personal_paths.py`, which the
git hooks run at commit and push time; these tests run it on every tracked file and drive
the hooks in a scratch repository.
"""
import importlib.util
import os
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
HOOKS = REPO_ROOT / "tools" / "githooks"

_spec = importlib.util.spec_from_file_location("personal_paths", HOOKS / "personal_paths.py")
personal_paths = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(personal_paths)
find_personal_paths = personal_paths.find_personal_paths

# Built from two halves so that this file passes its own check.
NAME = b"some" + b"body"
NOREPLY = "1+tester@users.noreply.github.com"


def tracked_files() -> list[Path]:
    try:
        out = subprocess.run(["git", "-C", str(REPO_ROOT), "ls-files", "-z"],
                             check=True, capture_output=True).stdout
    except (OSError, subprocess.CalledProcessError):
        pytest.skip("not a git checkout")
    return [REPO_ROOT / name.decode("utf-8", "surrogateescape")
            for name in out.split(b"\0") if name]


def test_finder_flags_a_name_and_passes_placeholders():
    assert find_personal_paths(b"x\nPROJ=/home/" + NAME + b"/repo\n") == [(2, NAME.decode())]
    assert find_personal_paths(b"C:\\Users\\" + NAME + b"\\Saved Games") == [(1, NAME.decode())]
    assert find_personal_paths(b"see /home/user/x, /home/... and `/home/`") == []
    assert find_personal_paths(b"C:\\\\Users\\\\p\\\\Saved Games") == []
    # A Wine prefix names the account in lower case and maps the Unix root to a drive.
    assert find_personal_paths(b"C:\\users\\" + NAME + b"\\Temp") == [(1, NAME.decode())]
    assert find_personal_paths(b"Z:\\home\\" + NAME + b"\\x") == [(1, NAME.decode())]
    assert find_personal_paths(b"C:/Users/" + NAME + b"/x") == [(1, NAME.decode())]
    assert find_personal_paths(b"C:\\users\\Public\\Desktop") == []


def test_only_the_noreply_address_is_accepted():
    assert personal_paths.is_noreply(NOREPLY)
    assert personal_paths.is_noreply("1+Tester@Users.NoReply.GitHub.com ")
    assert not personal_paths.is_noreply("tester@example.com")
    assert not personal_paths.is_noreply("users.noreply.github.com@example.com")


def test_no_personal_directory_in_tracked_files():
    bad = []
    for path in tracked_files():
        if not path.is_file():
            continue
        for line, _name in find_personal_paths(path.read_bytes()):
            bad.append(f"{path.relative_to(REPO_ROOT).as_posix()}:{line}")
    assert not bad, "a personal directory name in: " + ", ".join(bad)


def test_hooks_are_tracked_as_executables():
    try:
        out = subprocess.run(["git", "-C", str(REPO_ROOT), "ls-files", "-s", "tools/githooks"],
                             check=True, capture_output=True, text=True).stdout
    except (OSError, subprocess.CalledProcessError):
        pytest.skip("not a git checkout")
    modes = {line.split("\t")[1].rsplit("/", 1)[1]: line.split()[0]
             for line in out.splitlines()}
    if not modes:
        pytest.skip("the hooks are not committed yet")
    for hook in ("pre-commit", "commit-msg", "pre-push"):
        assert modes.get(hook) == "100755", hook


class Scratch:
    """A scratch repository with the hooks enabled and a bare remote beside it."""

    def __init__(self, root: Path):
        self.work = root / "work"
        self.remote = root / "remote.git"
        self.env = {
            "PATH": os.environ["PATH"], "HOME": str(root),
            "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_SYSTEM": os.devnull,
            "GIT_AUTHOR_NAME": "tester", "GIT_COMMITTER_NAME": "tester",
            "GIT_AUTHOR_EMAIL": NOREPLY, "GIT_COMMITTER_EMAIL": NOREPLY,
        }
        self.git("init", "-q", "--bare", str(self.remote), cwd=root)
        self.git("init", "-q", "-b", "main", str(self.work), cwd=root)
        self.git("config", "core.hooksPath", str(HOOKS))
        self.git("remote", "add", "origin", str(self.remote))

    def git(self, *args: str, cwd: Path | None = None, **env: str):
        return subprocess.run(("git",) + args, cwd=cwd or self.work, env={**self.env, **env},
                              capture_output=True, text=True)

    def write(self, name: str, data: bytes) -> None:
        (self.work / name).write_bytes(data)
        assert self.git("add", name).returncode == 0


@pytest.fixture
def scratch(tmp_path):
    try:
        return Scratch(tmp_path)
    except OSError:
        pytest.skip("git is not available")


def test_commit_hook_refuses_a_staged_name_and_reports_no_name(scratch):
    scratch.write("notes.md", b"ok\nPROJ=/home/" + NAME + b"/repo\n")
    refused = scratch.git("commit", "-q", "-m", "notes")
    assert refused.returncode != 0
    assert "notes.md:2" in refused.stderr
    assert NAME.decode() not in refused.stderr
    scratch.write("notes.md", b"ok\nPROJ=/home/user/repo\n")
    assert scratch.git("commit", "-q", "-m", "notes").returncode == 0


def test_commit_hook_refuses_a_name_in_the_message(scratch):
    scratch.write("a.txt", b"a\n")
    message = "moved from C:\\users\\" + NAME.decode() + "\\Temp"
    refused = scratch.git("commit", "-q", "-m", message)
    assert refused.returncode != 0
    assert "the commit message, line 1" in refused.stderr
    assert scratch.git("commit", "-q", "-m", "moved from the scratch folder").returncode == 0


def test_commit_hook_refuses_a_personal_email(scratch):
    scratch.write("a.txt", b"a\n")
    refused = scratch.git("commit", "-q", "-m", "a", GIT_AUTHOR_EMAIL="tester@example.com")
    assert refused.returncode != 0
    assert "GIT_AUTHOR_IDENT" in refused.stderr
    assert scratch.git("commit", "-q", "-m", "a").returncode == 0


def test_push_hook_refuses_a_name_in_an_earlier_version(scratch):
    scratch.write("a.txt", b"a\n")
    assert scratch.git("commit", "-q", "-m", "a").returncode == 0
    assert scratch.git("push", "-q", "origin", "main").returncode == 0
    # A commit made past the hooks, then a later commit that removes the name: the newest
    # files are clean, the history to be pushed is not.
    scratch.write("b.txt", b"/Users/" + NAME + b"/Documents\n")
    assert scratch.git("commit", "-q", "--no-verify", "-m", "b").returncode == 0
    scratch.write("b.txt", b"the documents folder\n")
    assert scratch.git("commit", "-q", "-m", "b without the path").returncode == 0
    refused = scratch.git("push", "-q", "origin", "main")
    assert refused.returncode != 0
    assert "b.txt:1 (an earlier version" in refused.stderr
    assert NAME.decode() not in refused.stderr


def test_push_hook_refuses_a_personal_email_in_a_commit(scratch):
    scratch.write("a.txt", b"a\n")
    made = scratch.git("commit", "-q", "--no-verify", "-m", "a",
                       GIT_COMMITTER_EMAIL="tester@example.com")
    assert made.returncode == 0
    refused = scratch.git("push", "-q", "origin", "main")
    assert refused.returncode != 0
    assert "the committer's e-mail" in refused.stderr
