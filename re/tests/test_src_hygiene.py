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


# ---- helpers: one definition per body (CLAUDE.md, "One definition per helper")

# A head that opens a function: its name, its parameter list, then nothing but qualifiers. The
# text is the head without its template parameter list, on one line.
_FUNCTION_HEAD = re.compile(
    r"([A-Za-z_~][\w:]*) ?(\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\))"
    r"(?: ?(?:const|noexcept|->[\w:<>*& ]+))*$")
_NAMESPACE_HEAD = re.compile(r'(?:^|\s)(?:inline )?namespace(?: [\w:]+)?$|^extern LITERAL\d+$')
_TEMPLATE_HEAD = re.compile(r"^template ?<(?:[^<>]|<[^<>]*>)*> ?")
_DIRECTIVE = re.compile(r"^[ \t]*#(?:\\\n|[^\n])*", re.MULTILINE)
_QUALIFIER = re.compile(r"\b(?:std|is|base|formats|fmt|platform|app|world|gfx|shell)::")


@lru_cache(maxsize=None)
def _literal_token(literal: str) -> str:
    """One name per distinct literal, so that bodies differing in a literal stay different."""
    return f"LITERAL{_literal_token.cache_info().currsize}"


def _comments_out(text: str) -> str:
    """`text` without comments and preprocessor lines, each literal a LITERALn token, lines kept."""
    def token(m: re.Match) -> str:
        s = m.group()
        lines = "\n" * s.count("\n")
        return " " + lines if s.startswith(("//", "/*")) else f" {_literal_token(s)} " + lines
    return _DIRECTIVE.sub(lambda m: "\n" * m.group().count("\n"), _NOT_CODE.sub(token, text))


def _parameter_names(params: str) -> list[str]:
    names, depth, part = [], 0, ""
    for c in params[1:-1] + ",":
        depth += (c in "(<[{") - (c in ")>]}")
        if c == "," and depth == 0:
            m = re.search(r"(\w+) *(?:\[\w*\])? *$", part.split("=")[0])
            names.append(m.group(1) if m and len(part.split("=")[0].split()) > 1 else "")
            part = ""
        else:
            part += c
    return names


def function_bodies(text: str) -> list[tuple[int, str, str]]:
    """(line, name, body) of every free function defined at namespace scope, anonymous
    namespaces included. The body is normalised: no comments, white space or std:: and project
    qualifiers, and the parameters named by position. Class members (in or out of the class),
    operators, lambdas and macros are not read; a copy with a local renamed counts as another
    body."""
    code, found = _comments_out(text), []
    i = start = 0
    while i < len(code):
        if code[i] in ";}":
            start = i + 1
        elif code[i] == "{":
            head = " ".join(code[start:i].split())
            if _NAMESPACE_HEAD.search(head):
                i += 1
                start = i
                continue
            depth, end = 1, i + 1
            while end < len(code) and depth:
                depth += (code[end] == "{") - (code[end] == "}")
                end += 1
            head = _TEMPLATE_HEAD.sub("", head)
            m = _FUNCTION_HEAD.search(head)
            before = head[:m.start()] if m else ""
            if (m and before.strip() and not before.endswith("::") and "::" not in m.group(1)
                    and "=" not in before and "operator" not in before
                    and not re.match(r"(?:class|struct|enum|union)\b", head)):
                body = _QUALIFIER.sub("", code[i + 1:end - 1])
                for k, name in enumerate(_parameter_names(m.group(2))):
                    if name:
                        body = re.sub(rf"(?<![.\w]){name}\b", f"PARAMETER{k}", body)
                body = re.sub(r" ?([^\w ]) ?", r"\1", " ".join(body.split()))
                first = start + len(code[start:i]) - len(code[start:i].lstrip())
                found.append((code.count("\n", 0, first) + 1, m.group(1), body))
            i = start = end
            continue
        i += 1
    return found


def repeated_bodies(files: dict[str, str]) -> list[tuple[str, int, str]]:
    """(file, line, name) of every function whose body, not empty, stands in two files or more."""
    by_body: dict[str, list[tuple[str, int, str]]] = {}
    for file, text in files.items():
        for line, name, body in function_bodies(text):
            if body:
                by_body.setdefault(body, []).append((file, line, name))
    return [hit for group in by_body.values() if len({f for f, _line, _name in group}) > 1
            for hit in group]


_OWN_LINKS = "returns its own file's g_links, an object of its own type"
_OWN_STATE = "returns its own file's g_state, an object of its own type"
_OWN_SLOT = "a slot of its own: the static inside is another object in each"
_COMMAND_LINE = "a stand-in for the unported DEMO and PLAY command lines, which gives 0"
_HOST_STUB = "the host build's empty watch window (watch_win32.cpp has the real one)"
_RECORD_DOOR = ("a one-line wrapper of world/record_bytes.h; raw record access is written with its templates when the "
                "offsets get their names, and the wrappers go")
# (file, function): why the equal bodies are not one helper written twice.
REPEATED_BODIES_ALLOWED: dict[tuple[str, str], str] = {
    ("src/hud/program.cpp", "links"): _OWN_LINKS,
    ("src/world/ambulance.cpp", "ambulance_links"): _OWN_LINKS,
    ("src/world/flight_hooks.cpp", "wave_links"): _OWN_LINKS,
    ("src/world/player_tick.cpp", "player_tick_links"): _OWN_LINKS,
    ("src/nav/parts_win32.cpp", "enter_state"): _OWN_STATE,
    ("src/world/player_tick.cpp", "player_tick_state"): _OWN_STATE,
    ("src/app/wndproc.cpp", "children_invalidated"): _OWN_SLOT,
    ("src/world/wave_end.cpp", "hall_entry_slot"): _OWN_SLOT,
    ("src/dialogs/hooks.cpp", "nav_command_line"): _COMMAND_LINE,
    ("src/hud/watch.cpp", "watch_key"): _HOST_STUB,
    ("src/hud/watch.cpp", "smart_rows_count"): _HOST_STUB,
    ("src/hud/watch.cpp", "watch_windows"): _HOST_STUB,
    ("src/world/pilot.h", "ship_sb"): _RECORD_DOOR,
    ("src/world/world.cpp", "sbyte_at"): _RECORD_DOOR,
    ("src/world/pilot.h", "ship_w"): _RECORD_DOOR,
    ("src/world/world.cpp", "word_at"): _RECORD_DOOR,
}


def test_the_body_scan_finds_a_copy_and_tells_different_bodies_apart():
    one = ('#include "a.h"\nnamespace is {\nnamespace {\n// half\nint half(int v) { return v / 2; }\n'
           'std::string tag(int k) {\n    return "a{" + std::to_string(k);\n}\n}\n}\n')
    copy = ("namespace is::hud {\n/* the same */\nstatic constexpr int halved(const int n)\n{\n"
            "    return n / 2;  // toward zero\n}\nstruct S { int f(int v) { return v / 2; } };\n}\n")
    other = 'std::string tag(int k) { return "b{" + to_string(k); }\nint half(int v) { return v / 3; }\n'
    assert repeated_bodies({"one.h": one, "copy.cpp": copy, "other.cpp": other}) == [
        ("one.h", 5, "half"), ("copy.cpp", 3, "halved")]
    long = "template <class T, int N = 2>\nT f(T a,\n    T b) {\n  if (a) {\n    b = a;\n  }\n  return b;\n}\n"
    assert repeated_bodies({"a.h": long, "b.inc": "\n\n" + long}) == [("a.h", 1, "f"), ("b.inc", 3, "f")]
    assert repeated_bodies({"a.h": long + long}) == []  # two files, not one


def test_no_function_body_is_defined_in_two_files():
    files = {name: (REPO_ROOT / name).read_text(encoding="utf-8") for name in code_files()}
    read = {(f, name) for f, text in files.items() for _line, name, _body in function_bodies(text)}
    assert {("src/base/arith16.h", "lo16"), ("src/world/pilot_guards.h", "ship_or_zero")} <= read
    check(repeated_bodies(files), REPEATED_BODIES_ALLOWED,
          "a function body defined in two files; give it one home in a shared header")
