"""The port's code rules that a scan of the sources can hold (CLAUDE.md, "Memory safety and
code hygiene" and "Maintainability").

Each rule is one test over `code_files()`: the C++ files of `src/` and `tools/` with their
comments and literals blanked, so that a comment citing the original's `DeleteObject(...)` is
not a finding. A new rule adds a test function, and an allow-list of its own where it needs
one: `{(file, name): reason}`, checked with `check()`, which also fails on an entry that no
longer matches anything.
"""
import re
from functools import lru_cache
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
CODE_DIRS = ("src", "tools")
CODE_SUFFIXES = {".c", ".cpp", ".h", ".hpp", ".inc"}

# Raw strings first, then strings, characters (an apostrophe after a digit is a separator, as in
# 1'000) and comments.
_NOT_CODE = re.compile(
    r'R"(?P<tag>[^()\\\s]{0,16})\(.*?\)(?P=tag)"'
    r'|"(?:\\.|[^"\\\n])*"'
    r"|(?<![0-9a-fA-F])'(?:\\.|[^'\\\n])*'"
    r"|//(?:\\\n|[^\n])*"
    r"|/\*.*?\*/",
    re.DOTALL)


def code_only(text: str) -> str:
    """`text` with comments and literals removed and every line number kept."""
    return _NOT_CODE.sub(lambda m: " " + "\n" * m.group().count("\n"), text)


@lru_cache(maxsize=None)
def code_files() -> dict[str, str]:
    """Repository-relative path -> code of every C++ file of the port and its tools."""
    files = {}
    for top in CODE_DIRS:
        for path in sorted((REPO_ROOT / top).rglob("*")):
            if path.is_file() and path.suffix in CODE_SUFFIXES:
                name = path.relative_to(REPO_ROOT).as_posix()
                files[name] = code_only(path.read_text(encoding="utf-8"))
    return files


def find(pattern: re.Pattern, files: dict[str, str]) -> list[tuple[str, int, str]]:
    """(file, line, matched name) of every match."""
    return [(name, code.count("\n", 0, m.start()) + 1, m.group())
            for name, code in files.items() for m in pattern.finditer(code)]


def check(found: list[tuple[str, int, str]], allowed: dict[tuple[str, str], str], rule: str) -> None:
    bad = [f"{f}:{line} {name}" for f, line, name in found if (f, name) not in allowed]
    assert not bad, f"{rule}: " + ", ".join(bad)
    stale = set(allowed) - {(f, name) for f, _line, name in found}
    assert not stale, f"allow-list entries that match nothing: {sorted(stale)}"


def test_the_scan_reads_code_and_skips_comments_and_literals():
    text = ('// DeleteObject(a)\n/* DeleteDC(b)\n */ f("DeleteObject(c)", \'"\', 1\'000);\n'
            'R"(x " DeleteDC(d))"; DeleteObject(e);  // DeleteDC(f)\n')
    assert find(HANDLE_RELEASE, {"t.cpp": code_only(text)}) == [("t.cpp", 4, "DeleteObject")]
    names = code_files()
    assert "src/platform/handles_win32.h" in names
    assert any(name.endswith(".inc") for name in names)


# ---- handles: every release is an owner's (src/platform/)

OWNERS_DIR = "src/platform/"
# The name alone, not only a call: a release function handed over as a deleter counts too.
HANDLE_RELEASE = re.compile(
    r"\b(?:DeleteObject|DeleteDC|ReleaseDC|EndPaint|GlobalFree|GlobalUnlock|LocalFree|CloseHandle"
    r"|FindClose|DestroyIcon|DestroyCursor|DestroyMenu|DestroyAcceleratorTable|CoTaskMemFree"
    r"|HeapFree|FreeLibrary|fclose|DeletePen|DeleteBrush|DeleteFont|DeleteBitmap|DeleteRgn"
    r"|DeletePalette)\b")
# (file, call): the reason it cannot be an owner's. Empty: every release is in the owners.
RELEASES_ALLOWED: dict[tuple[str, str], str] = {}


def test_no_handle_is_released_by_hand():
    found = find(HANDLE_RELEASE, code_files())
    assert any(f.startswith(OWNERS_DIR) for f, _line, _name in found), "the owners' own releases"
    check([hit for hit in found if not hit[0].startswith(OWNERS_DIR)], RELEASES_ALLOWED,
          "a handle released by hand; hold it in an owner of src/platform/")
