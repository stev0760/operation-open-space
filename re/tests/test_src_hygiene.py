"""The port's code rules that a scan of the sources can hold (CLAUDE.md, "Memory safety and
code hygiene" and "Maintainability").

Each rule is one test over `code_files()`: the C++ files of `src/` and `tools/` with their
comments and literals blanked, so that a comment citing the original's `DeleteObject(...)` is
not a finding. A new rule adds a test function, and an allow-list of its own where it needs
one: `{(file, name): reason}`, checked with `check()`, which also fails on an entry that no
longer matches anything.
"""
import posixpath
import re
import shutil
import subprocess
from collections import Counter
from functools import lru_cache
from itertools import zip_longest
from pathlib import Path

import pytest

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
    r"|DeletePalette|CloseDesktop|UnhookWindowsHookEx)\b")
# (file, call): the reason it cannot be an owner's. Empty: every release is in the owners.
RELEASES_ALLOWED: dict[tuple[str, str], str] = {}


def test_no_handle_is_released_by_hand():
    found = find(HANDLE_RELEASE, code_files())
    assert any(f.startswith(OWNERS_DIR) for f, _line, _name in found), "the owners' own releases"
    check([hit for hit in found if not hit[0].startswith(OWNERS_DIR)], RELEASES_ALLOWED,
          "a handle released by hand; hold it in an owner of src/platform/")


# ---- helpers: one definition per body (CLAUDE.md, "One definition per helper")

# A head that opens a function: its name with the classes it is qualified by, its parameter list,
# then nothing but qualifiers and a constructor's initialisers. The text is the head without its
# template parameter list, on one line.
_FUNCTION_HEAD = re.compile(
    r"((?:[A-Za-z_]\w*(?: ?<[^<>()]*>)?::)*(?:~?[A-Za-z_]\w*|operator ?(?:\(\)|[^\w\s()]+|\w[\w:<>*& ]*)))"
    r" ?(\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\))"
    r"(?: ?(?:const|noexcept|override|final|&&?|->[\w:<>*& ]+))*( ?:(?!:).*)?$")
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


# A member's body is often one short call: a getter, a stub or a call passed on to its one definition.
# Only a member with more than this many characters is compared, a parameter or a literal counted as two.
MEMBER_BODY = 40


def _measure(body: str) -> int:
    return len(re.sub(r"\b(?:PARAMETER|LITERAL)\d+\b", "__", body))


def function_bodies(text: str) -> list[tuple[int, str, str]]:
    """(line, name, body) of every function defined at namespace scope, anonymous namespaces
    included, and of every member function over MEMBER_BODY, in its class (constructors, destructors
    and operators too) or out of it. A member's name carries its classes. The body is normalised: no
    comments, white space or std:: and project qualifiers, and the parameters named by position.
    Lambdas, macros and what stands inside a function are not read for themselves; a copy with a
    local renamed counts as another body, and a constructor's initialisers are not compared."""
    code, found = _comments_out(text), []
    classes: list[str] = []  # of the open scopes, "" for a namespace
    i = start = 0
    while i < len(code):
        if code[i] in ";}":
            start = i + 1
            if code[i] == "}" and classes:
                classes.pop()
        elif code[i] == "{":
            head = " ".join(code[start:i].split())
            if _NAMESPACE_HEAD.search(head):
                classes.append("")
                i += 1
                start = i
                continue
            head = _BEFORE.sub("", head)  # `public:` before a member
            opens = _TYPE_OPENS.match(head)
            if opens and not re.search(r"\benum\b", head):
                classes.append(opens["name"] or "unnamed")
                i += 1
                start = i
                continue
            depth, end = 1, i + 1
            while end < len(code) and depth:
                depth += (code[end] == "{") - (code[end] == "}")
                end += 1
            head = _TEMPLATE_HEAD.sub("", head)
            m = _FUNCTION_HEAD.search(head)
            if head.count("(") > head.count(")") or (m and m.group(3) and re.search(r"[\w>]$", head)):
                i = end  # `f(T a = {})`, `S(int x) : v_{x}, ...`: the head goes on
                continue
            before = head[:m.start()] if m else ""
            name = "::".join([c for c in classes if c] + [m.group(1)]) if m else ""
            if m and "=" not in before and (before.strip() or "::" in name):
                body = _QUALIFIER.sub("", code[i + 1:end - 1])
                for k, parameter in enumerate(_parameter_names(m.group(2))):
                    if parameter:
                        body = re.sub(rf"(?<![.\w]){parameter}\b", f"PARAMETER{k}", body)
                body = re.sub(r" ?([^\w ]) ?", r"\1", " ".join(body.split()))
                first = start + _LABELS.match(code[start:i]).end()
                if "::" not in name or _measure(body) > MEMBER_BODY:
                    found.append((code.count("\n", 0, first) + 1, name, body))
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


_NOT_IMPLEMENTED = "a host interface's default that does nothing with its arguments: no code to share"
_NO_MESSAGE = "the dialogs' own hook for further messages: the default takes none, no code to share"
_OWN_FIELDS = "a plain type compares its own fields; C++17 writes no operator== for it"
_HANDS_ON = "hands the call on to its one definition, text_extent of gfx/gfx_win32.h"
# (file, function): why the equal bodies are not one helper written twice.
REPEATED_BODIES_ALLOWED: dict[tuple[str, str], str] = {
    ("src/world/draw.h", "LinkHooks::line"): _NOT_IMPLEMENTED,
    ("src/world/effects.h", "EffectHost::hit"): _NOT_IMPLEMENTED,
    ("src/world/shots.h", "ShotHost::patblt"): _NOT_IMPLEMENTED,
    ("src/dialogs/dialogs_win32.h", "Dialog::message"): _NO_MESSAGE,
    ("src/world/sprite.h", "Blitter::read_index"): _NOT_IMPLEMENTED,
    ("src/nav/nav_draw.h", "Segment::operator=="): _OWN_FIELDS,
    ("src/world/line.h", "LineEnds::operator=="): _OWN_FIELDS,
    ("src/nav/nav_draw.h", "Rect::operator=="): _OWN_FIELDS,
    ("src/nav/nav_rules.h", "Box::operator=="): _OWN_FIELDS,
    ("src/shell/geometry.h", "Rect::operator=="): _OWN_FIELDS,
    ("src/world/view.h", "ViewRect::operator=="): _OWN_FIELDS,
    ("src/desk/gdi_desk.cpp", "GdiDesk::text_extent"): _HANDS_ON,
    ("src/hud/visit_win32.cpp", "VisitGdi::text_extent"): _HANDS_ON,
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


def test_the_body_scan_reads_members():
    # 41 characters in the normalised form, and 40: a parameter counts as two whatever it is called.
    over, under = "return table_.at(%s).words.word(0, seven);", "return table_.at(%s).words.word(0, seve);"
    inside = ("namespace is {\nclass A final : public B<int> {\npublic:\n    // the word\n"
              f"    int word(int index) const override {{\n        {over % 'index'}\n    }}\n"
              f"    int less(int k) const {{ {under % 'k'} }}\nprivate:\n    int n_ = 0, m_{{1}};\n}};\n}}\n")
    outside = f"int C::D::word_of(const int k) const {{ {over % 'k'} }}\nint C::less(int k) {{ {under % 'k'} }}\n"
    free = f"static int word_of(int i) {{ {over % 'i'} }}\nint less(int i) {{ {under % 'i'} }}\n"
    assert repeated_bodies({"a.h": inside, "c.cpp": outside}) == [("a.h", 5, "A::word"), ("c.cpp", 1, "C::D::word_of")]
    # A free function is compared at any length, but not with a short member.
    assert repeated_bodies({"a.h": inside, "f.cpp": free}) == [("a.h", 5, "A::word"), ("f.cpp", 1, "word_of")]
    assert repeated_bodies({"a.h": inside, "b.h": inside.replace("seven", "eight")}) == []
    # Constructors with initialisers, destructors, operators, nested classes, templates.
    end = "if (hwnd_ && !modal_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }"
    classes = ("template <class T>\nstruct S : B {\n    enum class E { a, b }; private:\n"
               "    struct In { int a = 0; ~In() { END } };\n    explicit S(int x) : B(x), v_{x}, w_(2) { END }\n"
               "    bool operator==(const S& o) const { END }\n    template <class U> void f(U u = {}) noexcept { END }\n"
               "    int z() { return 0; }\n};\nvoid g() { END }\n").replace("END", end)
    assert [(line, name) for line, name, _body in function_bodies(classes)] == [
        (4, "S::In::~In"), (5, "S::S"), (6, "S::operator=="), (7, "S::f"), (10, "g")]
    assert len(repeated_bodies({"s.h": classes, "t.cpp": f"S::~S()\n{{\n    {end}\n}}\n"})) == 6


# The Win32 layer by name: src/app/, src/platform/, *_win32.*, gdi_*.*, *_gdi.* and the hooks files.
WIN32_LAYER = re.compile(
    r"^src/(?:app|platform)/"
    r"|/(?:\w+_win32|gdi_\w+|\w+_gdi|(?:\w+_)?hooks)\.(?:cpp|h)$")
# The host's twins at the end of a file of the layer, after `#else  // the host`: stubs that give
# nothing and share their one-line bodies. A body over several lines there is read like any other.
_HOST_PART = re.compile(r"^#else  // the host\b[^\n]*\n(.*?)^#endif", re.MULTILINE | re.DOTALL)
_ONE_LINE_STUB = re.compile(r"^[^\s{}#/][^{};]*\{(?:[^{}\n]|\{[^{}\n]*\})*\}", re.MULTILINE)


def without_host_stubs(name: str, text: str) -> str:
    """`text` without the host's one-line stubs in a file of the Win32 layer, its line numbers kept."""
    if not WIN32_LAYER.search(name):
        return text

    def blank(m: re.Match) -> str:
        return "\n" * m.group().count("\n")

    return _HOST_PART.sub(lambda m: _ONE_LINE_STUB.sub(blank, m.group()), text)


def test_only_the_one_line_stubs_of_a_host_part_are_left_out():
    stub = "int f(int a,\n      int b) { return {}; }\n"
    copy = "int g(int v) {\n    if (v) { v = 1; }\n    return v;\n}\n"
    text = f"#ifdef _WIN32\nint f() {{ return h(); }}\n#else  // the host\n{stub}{copy}#endif  // _WIN32\nint h();\n"
    left = without_host_stubs("src/hud/watch_win32.cpp", text)
    assert left == text.replace(stub, "\n\n")
    assert without_host_stubs("src/hud/watch.cpp", text) == text
    assert repeated_bodies({"src/hud/watch_win32.cpp": left, "src/hud/watch.cpp": copy}) == [
        ("src/hud/watch_win32.cpp", 6, "g"), ("src/hud/watch.cpp", 1, "g")]


def test_no_function_body_is_defined_in_two_files():
    files = {name: without_host_stubs(name, (REPO_ROOT / name).read_text(encoding="utf-8")) for name in code_files()}
    read = {(f, name) for f, text in files.items() for _line, name, _body in function_bodies(text)}
    assert {("src/base/arith16.h", "lo16"), ("src/world/pilot_guards.h", "ship_or_zero"),
            ("src/dialogs/template_dialog_win32.cpp", "TemplateDialog::~TemplateDialog"),
            ("src/hud/hud_host_win32.cpp", "AppHost::ship"), ("src/formats/bytes.h", "Reader::u16")} <= read
    check(repeated_bodies(files), REPEATED_BODIES_ALLOWED,
          "a function body defined in two files; give it one home in a shared header")


# ---- names: no identifier is an address or an offset (CLAUDE.md, "Names say what a thing does")

_DIGIT = r"(?=[0-9a-f]*\d)"  # the hex digits that follow hold a decimal one: turn_acc and palette_fade are words
# Words, the 16- and 32-bit widths of the helpers' names, and s1234, the text of the string with that id.
_PLAIN = (r"(?!(?:bad|bade|bead|bed|bee|beef|dab|dace|dad|dead|deaf|deb|dec|dee|deed|def|fab|face|fad|fade|fed|fee"
          r"|feed|race|read|rec|red|reed|reef|ref|wad|wade|wdc|web|wed|wee|weed|(?:add|be|rd)(?:16|32)|s\d{4})\b)")
ADDRESS_NAME = re.compile(
    r"\b" + _PLAIN + r"(?:"
    r"\w*seg\d+_[0-9a-f]{2,4}(?![0-9a-z])\w*"  # seg12_7006, seg18_7b2_due
    r"|(?:\w+_)?dg(?:roup)?_[0-9a-f]{3,4}"  # dg_1048, g_dg_5a4
    rf"|[a-z]_?{_DIGIT}[0-9a-f]{{4}}"  # w9e49, ba193, wa1cd
    rf"|(?!0x)[A-Za-z]\w*_{_DIGIT}[0-9a-f]{{3,4}}"  # case_3fd4, k6_7c14
    rf"|a{_DIGIT}[0-9a-f]{{3}}|[bdfrw]{_DIGIT}[0-9a-f]{{2,3}}"  # a14d, b5d, w2a, r98
    r"|[bdfrw]_[0-9a-f]{2,3}|[bdfrw][a-f]{2,3}"  # b_ac, wde
    rf"|(?:s?byte|d?word|stack)_{_DIGIT}[0-9a-f]{{2,3}}"  # byte_1c
    rf"|k(?:[BDRW]|Dir){_DIGIT}[0-9a-f]{{2,3}}"  # kW6c
    r")\b")


def _names(reason: str, files: dict[str, str]) -> dict[tuple[str, str], str]:
    """The allow-list entries of `files`, {file: its names}, that share one reason."""
    return {(file, name): reason for file, names in files.items() for name in names.split()}


_RACE = "[OPEN]: a routine of the race, needs RE (M6)"
_DEMON = "[OPEN]: a routine of the Inner Demon mode or of the visit's end, needs RE (M6)"
_WAVE_WORDS = "[OPEN]: DGROUP:0x913a and 0x913c with their move and frame call; the writers are unknown, needs RE"
_SHIP_82 = "[OPEN]: ship word +0x82 (roster word +0x06) and seg13:0x4eec, which raises and lowers it, needs RE"
_SHIP_2E = "[OPEN]: ship word +0x2e, why the vanish effect runs, needs RE"
_SHIP_WORDS = "[OPEN]: ship words +0x04, +0x1a, +0x20, +0x22 and +0x42, which nothing is known to read, needs RE"
_DEMON_STAGE = "[OPEN]: DGROUP:0x1318; its values above 1 are set in seg18, needs RE"
_GLOBAL = "[OPEN]: a DGROUP word whose writer or reader is unknown, needs RE"
_SAVED = "[OPEN]: a DGROUP word that is saved with the game; its use is unknown, needs RE"
_RECORD_WORD = "[OPEN]: a record's word or byte that no known instruction gives a meaning, needs RE"
_TITLE_MOVER = "[OPEN]: a mover of the title's particle scene, needs RE"
_DEAD = "a dead word of the original: written at most, never read, so there is no purpose to name"
_STACK = "the stack word [bp-0x1e] that seg8:0x6f3c reads without setting it"
_READER = "a field of the file readers (src/formats/), whose spellings re/isre and isview share"
_NUMBER = "a decimal number or an index, not an address"
# (file, name): why the name is still an address.
ADDRESS_NAMES_ALLOWED: dict[tuple[str, str], str] = {
    **_names(_RACE, {
        "src/world/flight.cpp": "seg4_144c seg4_277a seg11_4108",
        "src/world/flight.h": "seg4_144c seg4_277a seg11_4108",
        "src/world/pilot_steer.cpp": "seg4_144c",
        "src/world/pilot_steer.h": "seg4_144c",
        "src/world/update.cpp": "seg12_4d8e",
        "src/world/update.h": "seg12_4d8e",
    }),
    **_names(_DEMON, {
        "src/hud/visit_hooks.cpp": "seg18_7b2",
        "src/world/collide.h": "seg18_633c",
        "src/world/damage.cpp": "seg18_633c",
        "src/world/effects.cpp": "seg18_5350",
        "src/world/effects.h": "seg18_5350",
        "src/world/flight_runtime_win32.h": "seg18_551a seg18_59ec",
        "src/world/shots.cpp": "seg18_3f02 seg18_49d8 seg18_4dc4",
        "src/world/shots.h": "seg18_3f02 seg18_49d8 seg18_4dc4",
        "src/world/state_digest.cpp": "w959a w9662",
        "src/world/update.cpp": "seg18_551a seg18_59ec",
        "src/world/update.h": "seg18_551a seg18_59ec",
        "src/world/visit.cpp": "seg18_7b2 w959a w9662",
        "src/world/visit.h": "seg18_7b2 w959a w9662",
    }),
    **_names(_WAVE_WORDS, {
        "src/hud/wave_win32.cpp": "dg_913a dg_913c w913a w913c",
        "src/world/ambulance.cpp": "w913a w913c",
        "src/world/flight.cpp": "dg_913a dg_913c seg13_3b88",
        "src/world/flight.h": "dg_913a dg_913c seg13_3b88",
        "src/world/pilot_goal.cpp": "dg_913a dg_913c",
        "src/world/pilot_tick.cpp": "dg_913a dg_913c",
        "src/world/setup.cpp": "w913a w913c",
        "src/world/sprite.cpp": "dg_913a dg_913c",
        "src/world/sprite.h": "dg_913a dg_913c",
        "src/world/state_digest.cpp": "dg_913a dg_913c w913a w913c",
        "src/world/update.cpp": "dg_913a dg_913c seg18_d94",
        "src/world/update.h": "seg18_d94",
        "src/world/world.h": "w913a w913c",
    }),
    **_names(_SHIP_82, {
        "src/world/capture.cpp": "seg13_4eec w82",
        "src/world/capture.h": "seg13_4eec",
        "src/world/combat_host_win32.cpp": "seg13_4eec",
        "src/world/commands.cpp": "seg13_4eec",
        "src/world/commands.h": "seg13_4eec",
        "src/world/missile.cpp": "seg13_4eec",
        "src/world/missile.h": "seg13_4eec",
        "src/world/pilot_steer.cpp": "seg13_4eec",
        "src/world/pilot_steer.h": "seg13_4eec",
        "src/world/reactions.cpp": "w82",
        "src/world/records.cpp": "w82",
        "src/world/records.h": "w82",
        "src/world/relations.cpp": "seg13_4eec",
        "src/world/roster.cpp": "w06 w82",
        "src/world/roster_build.cpp": "w06",
        "src/world/shots.cpp": "seg13_4eec",
        "src/world/shots.h": "seg13_4eec",
        "src/world/update.cpp": "seg13_4eec",
        "src/world/update.h": "seg13_4eec",
    }),
    **_names(_SHIP_2E, {
        "src/world/collide.cpp": "w2e",
        "src/world/entry_effect.cpp": "w2e",
        "src/world/gate_exit.cpp": "w2e",
        "src/world/input.cpp": "w2e",
        "src/world/purchases.cpp": "w2e",
        "src/world/records.cpp": "w2e",
        "src/world/records.h": "w2e",
        "src/world/shots.cpp": "w2e",
        "src/world/update.cpp": "w2e",
    }),
    **_names(_SHIP_WORDS, {
        "src/world/damage.cpp": "w20 w22",
        "src/world/input.cpp": "w20 w22",
        "src/world/purchases.cpp": "w20 w22",
        "src/world/records.cpp": "w04 w1a w20 w22 w42",
        "src/world/records.h": "w04 w1a w20 w22 w42",
        "src/world/roster.cpp": "w04 w20 w22",
    }),
    **_names(_DEMON_STAGE, {
        "src/dialogs/save_game.cpp": "w1318",
        "src/formats/savegame.cpp": "w1318",
        "src/formats/savegame.h": "w1318",
        "src/world/capture.cpp": "w1318",
        "src/world/cheats.cpp": "w1318",
        "src/world/effects.cpp": "dg_1318",
        "src/world/effects.h": "dg_1318",
        "src/world/flight_runtime_win32.h": "w1318",
        "src/world/lightning.cpp": "w1318",
        "src/world/roster.cpp": "w1318",
        "src/world/state_digest.cpp": "w1318",
        "src/world/world.h": "w1318",
    }),
    **_names(_GLOBAL, {
        "src/gfx/pad.h": "d92dc",
        "src/hud/activity.cpp": "w967a",
        "src/hud/activity.h": "w967a",
        "src/hud/watch_win32.cpp": "w967a",
        "src/world/ambulance.cpp": "w94b2 w9596",
        "src/world/ambulance.h": "w9596",
        "src/world/capture.cpp": "w94b2",
        "src/world/collide.cpp": "ba198",
        "src/world/collide.h": "ba198 w8e30",
        "src/world/damage.cpp": "w8e30",
        "src/world/pilot.h": "due_1d12",
        "src/world/pilot_steer.cpp": "w8e3c",
        "src/world/pilot_steer.h": "w8e3c",
        "src/world/pilot_tick.cpp": "due_1d12",
        "src/world/player_tick.cpp": "w94b2",
        "src/world/roster.cpp": "d8e08",
        "src/world/setup.cpp": "w8e34 w9348",
        "src/world/state_digest.cpp": "ba198 d8e08 dg_588 dg_5a4 due_1d12 w8e30 w8e34 w9330 w9348 w93b2 w94b2 w9596",
        "src/world/update.cpp": "dg_588 dg_5a4",
        "src/world/update.h": "dg_588 dg_5a4",
        "src/world/wave_end.cpp": "w9330 w93b2",
        "src/world/world.h": "d8e08 w8e34 w9330 w9348 w93b2 w94b2",
    }),
    **_names(_SAVED, {
        "src/dialogs/save_game.cpp": "a193 a1cf ba193 w93ac w94ca w967c wa1cd wa1cf",
        "src/formats/savegame.cpp": "a193 a1cf w93ac w94ca w967c",
        "src/formats/savegame.h": "a193 a1cf w93ac w94ca w967c",
        "src/world/setup.cpp": "ba18f ba193 w93ac w94ca w967c wa1cd wa1cf",
        "src/world/setup_generate.cpp": "w94ca w967c",
        "src/world/state_digest.cpp": "ba18f ba193 w93ac w94ca w967c wa1cd wa1cf",
        "src/world/world.h": "ba18f ba193 w93ac w94ca w967c wa1cd wa1cf",
    }),
    **_names(_RECORD_WORD, {
        "src/nav/dir_offsets.h": "kDir1d1",
        "src/world/debris.h": "w20",
        "src/world/defender_mover.cpp": "kW80",
        "src/world/missile.cpp": "w18",
        "src/world/pilot_steer.cpp": "b52",
        "src/world/pilot_weapon.cpp": "kW2c",
        "src/world/records.cpp": "b52 w06 w14 w16 w18 w2a",
        "src/world/records.h": "b52 kW2c w06 w14 w16 w18 w2a",
        "src/world/setup_icons.cpp": "kDir1d1",
        "src/world/shots.cpp": "kW80",
        "src/world/shots.h": "kW80",
        "src/world/state_digest.cpp": "w20",
    }),
    **_names(_TITLE_MOVER, {
        "src/world/update.cpp": "k6_73f6 k6_7c14",
        "src/world/update.h": "k6_73f6 k6_7c14",
    }),
    **_names(_DEAD, {
        "src/world/collide.h": "w10",
        "src/world/defender_mover.cpp": "w0e",
        "src/world/defenders.cpp": "w04 w06 w08 w0c w0e w10",
        "src/world/defenders.h": "w04 w06 w08 w0c w0e w10",
        "src/world/effects.h": "w14 w16",
        "src/world/fuel_balls.cpp": "w10",
        "src/world/shots.cpp": "kW6c kW6e",
        "src/world/shots.h": "kW6c kW6e",
        "src/world/world.h": "w0c",
    }),
    **_names(_STACK, {
        "src/world/shots.cpp": "stack_1e",
        "src/world/shots.h": "stack_1e",
        "src/world/state_digest.cpp": "stack_1e",
    }),
    **_names(_READER, {
        "src/desk/hooks.cpp": "byte_07 byte_08 byte_19 byte_1a",
        "src/dialogs/dialogs_win32.cpp": "byte_07 byte_08 byte_1a",
        "src/formats/records.cpp": "byte_50 byte_51 dword_5c dword_60",
        "src/formats/records.h": "byte_50 byte_51 dword_5c dword_60",
        "src/formats/ships.cpp": "byte_07 byte_08 byte_19 byte_1a byte_1c byte_1d byte_1e byte_1f word_15 word_17",
        "src/formats/ships.h": "byte_07 byte_08 byte_19 byte_1a byte_1c byte_1d byte_1e byte_1f word_15 word_17",
        "src/hud/rescale_host_win32.cpp": "byte_19",
        "src/hud/roster_host_win32.cpp": "byte_07 byte_08 byte_19",
        "src/hud/ship_sheets_win32.cpp": "byte_07 byte_08 byte_19",
        "src/hud/visit_hooks.cpp": "byte_07 byte_08 byte_19 byte_1a",
        "src/world/hooks.cpp": "byte_1a byte_1c byte_1d byte_1e byte_1f",
        "src/world/rating.cpp": "byte_1d",
        "src/world/roster_build.cpp": "byte_19 byte_1a byte_1c byte_1d byte_1e byte_1f",
        "tools/isview/views.inc": "byte_07 byte_08 byte_19 byte_1a byte_1c byte_1d byte_1e byte_1f word_15 word_17",
    }),
    **_names(_NUMBER, {
        "src/desk/scene.cpp": "w13 w32",
        "src/gfx/gfx.cpp": "set_colours_5500",
        "src/gfx/gfx.h": "set_colours_5500",
        "src/gfx/palette.h": "set_colours_5500",
        "src/help/png.cpp": "append_be32",
        "src/world/callin.cpp": "r02",
        "src/world/effects.cpp": "d10 r32",
        "src/world/flight.cpp": "d32",
        "src/world/input.cpp": "within_150",
        "src/world/viruses.cpp": "r100",
    }),
}


def test_the_name_scan_tells_addresses_from_words_and_numbers():
    found = ("seg12_7006 g_seg18_7b2 dg_1048 g_dg_5a4 w9e49 ba193 case_3fd4 k6_7c14 b5d w2a r98 b_ac wde rc2 a14d "
             "byte_1c kW6c kDir1d1").split()
    passed = ("turn_acc palette_fade shop_add race dead read rec fade add16 be32 s2341 wdc 0x3fd4 1'000 near_miss "
              "kWing0 kDirPath kBlock x1 v32 hit_frame ambulance").split()
    assert [name for _f, _line, name in find(ADDRESS_NAME, {"t.cpp": " ".join(found + passed)})] == found


def test_no_identifier_is_an_address():
    check(find(ADDRESS_NAME, code_files()), ADDRESS_NAMES_ALLOWED,
          "an identifier named by an address or an offset; name it for what it does, or allow-list it as [OPEN]")


# ---- fields: a record's offset is a named constant (CLAUDE.md, "Fields have names")

# The accessors that take a byte offset into a record: the templates of record_bytes.h, pilot.h's
# ship_ family, the word and byte methods of the record classes and of the hosts, and w, set_w, at.
_ACCESSOR = re.compile(
    r"\b(?:(?:set_)?(?:\w+_)?(?:s?byte|d?word)(?:_ref|_at|_b|_or_zero)?"
    r"|(?:set_)?ship_s?[bwd]|sb_at|(?:set_)?w|at)(?:<\w+>)? ?\(")
_HEX = re.compile(r"\b0x[0-9a-fA-F]")
# The homes of raw offsets: the file readers, which state each offset once, and the templates.
_OFFSET_HOMES = ("src/formats/", "src/world/record_bytes.h")
# (file, accessor): why its literals stay.
HEX_OFFSETS_ALLOWED: dict[tuple[str, str], str] = {
    ("src/audio/opl3_driver.cpp", "w"): "writes a register of the OPL3 chip, not a record",
    ("src/desk/scene.cpp", "raw_word"): "reads a scene resource's header; its three callers state each offset once",
}


def _arguments(code: str, start: int) -> list[str]:
    """The arguments of the call whose list opens before `start`; a blanked literal is empty."""
    args, depth, i = [""], 0, start
    while i < len(code):
        c = code[i]
        depth += (c in "([{") - (c in ")]}")
        if depth < 0:
            break
        if c == "," and depth == 0:
            args.append("")
        else:
            args[-1] += c
        i += 1
    return [a.strip() for a in args]


def hex_offsets(files: dict[str, str]) -> list[tuple[str, int, str]]:
    """(file, line, accessor) of every accessor call with a hex literal in its offset: the last
    argument of a reader, the last but one of a setter (a guard's address after them is a
    literal, which the scan blanks). A value being written and a record's index are not
    offsets."""
    found = []
    for file, code in files.items():
        for m in _ACCESSOR.finditer(code):
            name = re.match(r"\w+", m.group()).group()
            args = [a for a in _arguments(code, m.end()) if a]
            at = len(args) - (2 if name.startswith("set_") else 1)
            if at >= 0 and _HEX.search(args[at]):
                found.append((file, code.count("\n", 0, m.start()) + 1, name))
    return found


def test_the_offset_scan_reads_the_offset_argument_only():
    code = ("ship_w(s, 0x82);\nset_ship_b(s, pw::kReaction, 0xff);\nset_ship_w(s, 0x82 + 2 * j, v);\n"
            "weapon_word(0x10, ww::kSlot);\nd.set_byte(0x1d0, f(1, 2));\nset_record_word<ShipRecord>(s, 0x82, 1);\n"
            "roster_byte(r, static_cast<int>(0x65 + k)) = 0;\nsb_at(S, 0x5d,  );\nd.word(\n    0x152);\n")
    assert hex_offsets({"t.cpp": code}) == [
        ("t.cpp", 1, "ship_w"), ("t.cpp", 3, "set_ship_w"), ("t.cpp", 5, "set_byte"), ("t.cpp", 6, "set_record_word"),
        ("t.cpp", 7, "roster_byte"), ("t.cpp", 8, "sb_at"), ("t.cpp", 9, "word")]


def test_no_record_offset_is_a_hex_literal_at_the_point_of_use():
    files = {name: code for name, code in code_files().items() if not name.startswith(_OFFSET_HOMES)}
    assert any("ship_w(" in code for code in files.values()), "the ship_ accessors are gone: mend _ACCESSOR"
    check(hex_offsets(files), HEX_OFFSETS_ALLOWED,
          "a record accessor called with a hex literal as the offset; use the member or a named constant")


# A file holds one subject (CLAUDE.md "Maintainability"): over FILE_LINES lines it is split.
FILE_LINES = 1500
# (file, "lines"): why it is not split. Empty: no file is longer.
LONG_FILES_ALLOWED: dict[tuple[str, str], str] = {}


def long_files(files: dict[str, str], limit: int) -> list[tuple[str, int, str]]:
    """(file, line count, "lines") of every file with more lines than `limit`."""
    return [(name, code.count("\n"), "lines") for name, code in files.items() if code.count("\n") > limit]


def test_the_length_scan_counts_lines():
    assert long_files({"a.cpp": "x\n" * 4, "b.cpp": "x\n" * 3}, 3) == [("a.cpp", 4, "lines")]


def test_no_source_file_is_over_1500_lines():
    check(long_files(code_files(), FILE_LINES), LONG_FILES_ALLOWED,
          "a source file over 1,500 lines; split it by subject")


# A routine is split into named steps (CLAUDE.md "Maintainability"): a function body has at most
# BODY_LINES lines, counted from the line of its opening brace to the line of its closing one.
BODY_LINES = 150
_SCOPE_HEAD = re.compile(r"(?:template ?<[^{}]*> ?)?(?:inline )?(?:namespace|class|struct|union|enum|extern)\b")
_BODY_TAIL = re.compile(r"\)(?: ?(?:const|noexcept|override|final|mutable|-> ?[\w:<>,&* ]+))* ?$")
# (file, function): why it is not cut into steps. Empty: no body is longer.
LONG_BODIES_ALLOWED: dict[tuple[str, str], str] = {}


def _body_name(head: str) -> str:
    """The name of the function whose head (the text before its opening brace) this is."""
    depth, cut = 0, len(head)
    for i, c in enumerate(head):  # a constructor's initialiser list is not part of the name
        depth += c == "("
        depth -= c == ")"
        if c == ":" and depth == 0 and head[i - 1:i + 2] not in ("::", ":: ") and head[i + 1:i + 2] != ":" \
                and head[i - 1:i] != ":" and ")" in head[:i]:
            cut = i
            break
    head = head[:cut].rstrip()
    end = head.rfind(")")
    depth = 0
    for i in range(end, -1, -1):
        depth += head[i] == ")"
        depth -= head[i] == "("
        if depth == 0:
            m = re.search(r"([~\w:]+) ?$", head[:i])
            return m.group(1) if m else "?"
    return "?"


def body_lengths(code: str) -> list[tuple[int, str, int]]:
    """(line, name, lines) of every function body at namespace or class scope; `code` is code_only text.
    Lambdas and blocks inside a function belong to it; initialisers and tables are not bodies."""
    code = _DIRECTIVE.sub(lambda m: "\n" * m.group().count("\n"), code)  # an #include has no ';' to end it
    found, stack, last = [], [], 0
    for i, c in enumerate(code):
        if c == ";":
            last = i + 1
        elif c == "{":
            head = " ".join(code[last:i].split())
            before = i - 1
            while before >= 0 and code[before] in " \t\n":
                before -= 1
            initialisers = re.search(r"\) ?: ?[\w:<>]+ ?[({]", head)
            if not all(kind == "scope" for kind, _o, _h in stack):
                kind = "other"
            elif _SCOPE_HEAD.match(head) and not _BODY_TAIL.search(head):
                kind = "scope"
            elif initialisers and (code[before].isalnum() or code[before] in "_>"):
                kind = "initialiser"  # a member's braces in a constructor's list: the head goes on
            elif _BODY_TAIL.search(head) or initialisers:
                kind = "body"
            else:
                kind = "other"
            stack.append((kind, i, head))
            if kind != "initialiser":
                last = i + 1
        elif c == "}":
            kind = "other"
            if stack:
                kind, opened, head = stack.pop()
                if kind == "body":
                    first = code.count("\n", 0, opened) + 1
                    found.append((first, _body_name(head), code.count("\n", 0, i) + 1 - first + 1))
            if kind != "initialiser":
                last = i + 1
    return found


def long_bodies(files: dict[str, str], limit: int) -> list[tuple[str, int, str]]:
    return [(name, line, body) for name, code in files.items()
            for line, body, lines in body_lengths(code) if lines > limit]


def test_the_body_scan_measures_functions_members_and_constructors():
    code = code_only(
        "namespace a {\nstruct S {\n    int m() const {\n        return 1;\n    }\n    int t[2] = {1, 2};\n};\n"
        "S::S(int x) : v_(x), w_{2} {\n}\ntemplate <typename T> void each(T f) {\n    auto g = [&] {\n        f();\n"
        "    };\n    g();\n}\nstd::function<int()> make(int x)\n{\n    return [x] { return x; };\n}\n"
        "const int table[] = {\n    1,\n    2,\n};\n}  // namespace a\n")
    assert body_lengths(code) == [(3, "m", 3), (8, "S::S", 2), (10, "each", 6), (17, "make", 3)]


def test_no_function_body_is_over_150_lines():
    read = long_bodies(code_files(), 100)
    assert any(body == "HlpFile::parse_topics" for _f, _line, body in read), \
        "the scan reads no member function: mend body_lengths"
    check(long_bodies(code_files(), BODY_LINES), LONG_BODIES_ALLOWED,
          "a function body over 150 lines; split it into named steps")


# ---- the platform stays at the edge (CLAUDE.md, "Maintainability")

# WIN32_LAYER above names the layer's files.
# The headers of src/platform/ that logic may include: they name no Win32 type and include no
# header of Windows or of the rest of the layer.
PORTABLE_PLATFORM = re.compile(r"^src/platform/(?!\w+_win32\.h$)\w+\.h$")
# A build test and a Win32 type: what only the layer may hold.
PLATFORM_TEST = re.compile(
    r"\b(?:_WIN32|_WIN64|WIN32|__MINGW32__|__MINGW64__|_MSC_VER|__WINE__|__linux__|__unix__|__CYGWIN__"
    r"|_WIN32_WINNT|WINVER|UNICODE|_UNICODE|__has_include)\b")
WIN32_TYPE = re.compile(
    r"\b(?:HWND|HDC|HINSTANCE|HMODULE|HANDLE|HBITMAP|HBRUSH|HPEN|HFONT|HRGN|HICON|HCURSOR|HMENU|HACCEL"
    r"|HPALETTE|HGDIOBJ|HHOOK|HGLOBAL|HRSRC|HWAVEOUT|HMIDIOUT|HRESULT|COLORREF|BOOL|WORD|DWORD|DWORD_PTR"
    r"|UINT|UINT_PTR|LONG_PTR|WPARAM|LPARAM|LRESULT|INT_PTR|WNDPROC|DLGPROC|RECT|POINT|SIZE|MSG|PAINTSTRUCT"
    r"|BITMAPINFO|BITMAPINFOHEADER|RGBQUAD|WNDCLASSW|WNDCLASSEXW|DRAWITEMSTRUCT|MEASUREITEMSTRUCT"
    r"|CREATESTRUCTW|LPSTR|LPWSTR|LPCSTR|LPCWSTR|WINAPI|CALLBACK"
    r"|ACCEL|BYTE|CBT_CREATEWNDW|DLGTEMPLATE|FARPROC|INT|JOYINFO|LARGE_INTEGER|LONG|MCI_GENERIC_PARMS"
    r"|MCI_OPEN_PARMSW|MCI_PLAY_PARMS|MCI_SEEK_PARMS|MCI_SET_PARMS|MCI_STATUS_PARMS|MENUTEMPLATEW|MINMAXINFO"
    r"|MMRESULT|OPENFILENAMEW|PWSTR|SHELLEXECUTEINFOW|TEXTMETRICW|ULARGE_INTEGER|ULONGLONG|WAVEFORMATEX"
    r"|WAVEHDR|WAVEOUTCAPSA|WIN32_FIND_DATAW)\b")
# An include: what follows the word, over a continued line too.
_INCLUDE = re.compile(r"^[ \t]*#[ \t]*include\b((?:\\\n|[^\n])*)", re.MULTILINE)
_STANDARD_HEADER = re.compile(r"<\w+>")  # C++'s own headers have no suffix; every <....h> is the system's
_OWN_HEADER = re.compile(r'"([^"]+)"')
# The headers of third_party/ and of the build that the logic includes.
THIRD_PARTY_HEADERS = {"opl3.h", "tsf.h", "audio/fatman_2op_wopl.h"}
# (file, name): why the logic needs it. Empty: the logic compiles the same text on every platform.
PLATFORM_IN_LOGIC_ALLOWED: dict[tuple[str, str], str] = {}


def _uncommented(text: str) -> str:
    """`text` without its comments; the literals, an include's path among them, and the lines kept."""
    return _NOT_CODE.sub(lambda m: " " + "\n" * m.group().count("\n") if m.group().startswith("/") else m.group(),
                         text)


def _logic_may_include(name: str, included: str, texts: dict[str, str]) -> bool:
    """Whether the file `name` outside the Win32 layer may include `included`, the text after the
    word: a C++ header, a third-party one, or a file of `texts` that is itself outside the layer."""
    if _STANDARD_HEADER.fullmatch(included):
        return True
    own = _OWN_HEADER.fullmatch(included)
    if not own:
        return False
    beside, from_src = (posixpath.normpath(f"{top}/{own.group(1)}") for top in (posixpath.dirname(name), "src"))
    path = beside if beside in texts else from_src
    if path in texts:
        return not WIN32_LAYER.search(path) or bool(PORTABLE_PLATFORM.search(path))
    return own.group(1) in THIRD_PARTY_HEADERS


def platform_in_logic(texts: dict[str, str]) -> list[tuple[str, int, str]]:
    """(file, line, name) of everything of Windows in the files of src/ outside the Win32 layer, and
    of the Windows types and the includes that logic may not have in the portable headers of
    src/platform/. `texts` holds the files whole."""
    found = []
    for name, text in texts.items():
        portable = PORTABLE_PLATFORM.search(name)
        if not name.startswith("src/") or (WIN32_LAYER.search(name) and not portable):
            continue
        code, directives = code_only(text), _uncommented(text)

        def line(where: str, m: re.Match) -> int:
            return where.count("\n", 0, m.start()) + 1

        for m in _INCLUDE.finditer(directives):
            included = m.group(1).replace("\\\n", " ").strip()
            if not _logic_may_include(name, included, texts):
                found.append((name, line(directives, m), included.strip('<>"')))
        found += [(name, line(code, m), m.group()) for m in WIN32_TYPE.finditer(code)]
        if not portable:
            found += [(name, line(code, m), m.group()) for m in PLATFORM_TEST.finditer(code)]
    return found


def test_the_platform_scan_tells_the_layer_from_the_logic():
    bad = ('// HWND in a comment, "_WIN32"\n#ifdef _WIN32\n#include <windows.h>\n#endif\n'
           '#include "gfx/gfx_win32.h"\n#include "platform/unique_file.h"\nHWND w; const char* s = "HDC";\n')
    portable = {"src/platform/unique_file.h": "#include <cstdio>\n"}
    names = [(line, name) for _f, line, name in platform_in_logic({"src/nav/tree.h": bad, **portable})]
    assert sorted(names) == [(2, "_WIN32"), (3, "windows.h"), (5, "gfx/gfx_win32.h"), (7, "HWND")]
    for layer in ("src/app/main.cpp", "src/nav/fs_win32.h", "src/intro/gdi_canvas.h", "src/desk/scene_gdi.cpp",
                  "src/hud/hooks.cpp", "src/world/flight_hooks.h", "src/platform/text_win32.h"):
        assert platform_in_logic({layer: bad}) == [], layer
    assert {name for _f, _line, name in platform_in_logic({"src/platform/unique_file.h": bad})} == {
        "windows.h", "gfx/gfx_win32.h", "HWND"}
    for logic in ("src/hud/hud.cpp", "src/gfx/font.h", "src/world/win32.cpp", "src/nav/gdi.h"):
        assert platform_in_logic({logic: bad}), logic


def test_the_platform_scan_reads_every_form_of_include():
    def found(name: str, text: str) -> list[str]:
        others = {"src/app/app.h": "", "src/nav/fs.h": "", "src/platform/handles_win32.h": "",
                  "src/platform/unique_handle.h": ""}
        return [what for _f, _line, what in platform_in_logic({**others, name: text})]

    for good in ("<vector>", '"nav/fs.h"', '"fs.h"', '"../nav/fs.h"', '"platform/unique_handle.h"', '"opl3.h"'):
        assert found("src/nav/tree.h", f"#include {good}  // why\n") == [], good
    for bad in ("<knownfolders.h>", "<Windows.h>", '"windows.h"', "SYS", '"../app/app.h"', '"app/app.h"',
                "\\\n<windows.h>"):
        assert len(found("src/nav/tree.h", f"#include {bad}\n")) == 1, bad
    # A portable header of src/platform/ passes nothing of the layer on; its own build test is allowed.
    chain = '#ifdef _WIN32\n#include "platform/handles_win32.h"\n#include "app/app.h"\n#endif\n'
    assert found("src/platform/process_env.h", chain) == ["platform/handles_win32.h", "app/app.h"]
    assert found("src/nav/tree.h", "#ifndef __linux__\nWAVEHDR h;\n#endif\n") == ["WAVEHDR", "__linux__"]
    assert found("src/nav/tree.h", "#if __has_include(<windows.h>)\n#endif\n") == ["__has_include"]


def test_windows_stays_in_the_win32_layer():
    files = {name: (REPO_ROOT / name).read_text(encoding="utf-8") for name in code_files()}
    check(platform_in_logic(files), PLATFORM_IN_LOGIC_ALLOWED,
          "Windows outside the Win32 layer; move it behind a function or a file of the layer")


# ---- the doors to the system (ADR 0018; src/base/doors.h)

# A question to the system about the time, the date, a held key, the pointer, the joystick or the
# user's answer, and a wait, stand only in the doors' own implementations; everything else asks
# App::doors. src/ only: the programs of tools/ have no app and no doors.
DOOR_HOMES = ("src/base/calendar.cpp", "src/platform/system_doors_win32.cpp")
# The name alone, not only a call: a function handed over by its address counts too. The last two
# lines keep a dialog from being opened past the door: run_modal called on an object, by a dialog's
# own member or through its class, and its address; its declarations and definitions pass.
# Left out: SetTimer (its message comes through the program's own loop) and the modeless
# CreateDialog family (it waits for no answer).
DOOR_CALL = re.compile(
    r"\b(?:GetTickCount(?:64)?|timeGetTime|GetCurrentTime|GetMessageTime|QueryPerformance(?:Counter|Frequency)"
    r"|timeBeginPeriod|timeEndPeriod|(?:steady|system|high_resolution)_clock"
    r"|timeSetEvent|timeGetSystemTime|SetWaitableTimer(?:Ex)?|QueryUnbiasedInterruptTime(?:Precise)?"
    r"|Sleep(?:Ex)?|MsgWaitForMultipleObjects(?:Ex)?|WaitForSingleObject(?:Ex)?|WaitForMultipleObjects(?:Ex)?"
    r"|WaitMessage|sleep_(?:for|until)|wait_for"
    r"|GetLocalTime|GetSystemTime(?:AsFileTime|PreciseAsFileTime)?|localtime(?:_[sr])?|gmtime(?:_[sr])?|mktime"
    r"|_time(?:32|64)|_(?:localtime|gmtime|mktime|ftime)(?:32|64)?(?:_s)?|timespec_get|random_device"
    r"|Get(?:Date|Time)Format(?:Ex|[AW])?"
    r"|GetKeyState|GetAsyncKeyState|[GS]etKeyboardState|[GS]etCursorPos|GetMessagePos|joyGetPos(?:Ex)?"
    r"|joyGetDevCaps[AW]?|joy(?:Set|Release)Capture|XInputGet\w+|GetRawInput\w*|GetLastInputInfo"
    r"|GetInputState|GetQueueStatus|GetCursorInfo|[GS]etPhysicalCursorPos|SendInput|mouse_event|keybd_event"
    r"|[GS]etCapture|ReleaseCapture|ClipCursor|GetForegroundWindow"
    r"|MessageBox(?:Ex|Indirect|Timeout)?[AW]?|DialogBox(?:Indirect)?(?:Param)?[AW]?|Get(?:Open|Save)FileName[AW]?"
    r"|Choose(?:Color|Font)[AW]?|SHBrowseForFolder[AW]?|TrackPopupMenu(?:Ex)?|GetMessage[AW]?|PeekMessage[AW]?"
    r"|TaskDialog(?:Indirect)?|ShellAbout[AW]?|ShellMessageBox[AW]?|PrintDlg(?:Ex)?[AW]?"
    r"|(?:IFile|CLSID_File)(?:Open|Save)Dialog)\b"
    r"|\bstd::(?:time|clock)\b|(?:\.|->)\s*wait_until\b"
    r"|(?<![\w.>:])(?:::\s*)?time(?=\s*\(\s*(?:nullptr|NULL|0|&))"
    r"|(?<!\bint )(?<!::)\brun_modal\b|&\s*(?:\w+::)+run_modal\b"
    r"|\w+::run_modal(?=\s*\(\s*\)(?!\s*\{))")
_OWN_LOOP = "the program's own message loop"
_OUTPUT_THREAD = "the sound output thread keeps the device's timing (ADR 0018 decision 1)"
_RUN_MODAL = "the body of run_modal, which only a DialogDoor calls"
_INSTALLER = "the installer's dialogs; a script answers them at install::Ui"
_PROGRESS = "pump(): keeps the installer's modeless progress window alive; asks the user nothing"
# (file, name): why it does not go through a door. An entry lets the name pass anywhere in its file,
# so a new use beside an allowed one is the reviewer's to see.
DOOR_CALLS_ALLOWED: dict[tuple[str, str], str] = {
    ("src/app/main.cpp", "PeekMessageW"): _OWN_LOOP,
    ("src/app/main.cpp", "GetMessageW"): _OWN_LOOP,
    ("src/app/debug_run.cpp", "PeekMessageW"): _OWN_LOOP,
    ("src/platform/scripted_dialogs_win32.cpp", "PeekMessageW"):
        "hands a dialog the commands it posted to itself; waits for nothing",
    ("src/app/wndproc.cpp", "GetForegroundWindow"): "the timer's focus test, which pauses the game",
    ("src/hud/focus_win32.h", "GetForegroundWindow"):
        "gives the foreground back to the main window; the answer decides that call only, no game logic",
    ("src/audio/wave_out.cpp", "steady_clock"): _OUTPUT_THREAD,
    ("src/audio/wave_out.cpp", "sleep_until"): _OUTPUT_THREAD,
    ("src/audio/wave_out_win32.cpp", "WaitForSingleObject"): _OUTPUT_THREAD,
    ("src/dialogs/dialogs_win32.cpp", "DialogBoxIndirectParamW"): _RUN_MODAL,
    ("src/dialogs/audio_options_win32.cpp", "DialogBoxIndirectParamW"): _RUN_MODAL,
    ("src/install/install_win32.cpp", "DialogBoxIndirectParamW"): _INSTALLER,
    ("src/install/install_win32.cpp", "PeekMessageW"): _PROGRESS,
}


def test_the_door_scan_tells_the_calls_from_the_doors_own_words():
    code = code_only("// Sleep(5)\nSleep(1);\nx.run_modal();\nstd::time(nullptr);\np->run_modal();\n"
                     "t = time(nullptr);\nstd::chrono::steady_clock::now();\nf(&::MessageBoxW);\n")
    assert [(line, name) for _f, line, name in find(DOOR_CALL, {"t.cpp": code})] == [
        (2, "Sleep"), (3, "run_modal"), (4, "std::time"), (5, "run_modal"), (6, "time"),
        (7, "steady_clock"), (8, "MessageBoxW")]
    for call in ("x = ::time(nullptr);", "return ::time(&t);", "std::clock();", "_time64(&t);",
                 "_localtime64_s(&a, &b);", "cv.wait_for(l, d);", "fut.wait_until(t);", "timeSetEvent(1, 1, f, 0, 0);",
                 "return run_modal();", "return Dialog::run_modal();", "(d.*(&ModalDialog::run_modal))();",
                 "d-> run_modal();", "GetLastInputInfo(&i);", "SendInput(1, &i, n);", "XInputGetState(0, &s);",
                 "joyGetDevCapsW(0, &c, n);", "TaskDialog(a, b, c, d, e, f, g, h);", "ShellAboutW(a, b, c, d);"):
        assert len(find(DOOR_CALL, {"t.cpp": code_only(call)})) == 1, call
    passed = ("int Dialog::run_modal() {}\nint run_modal() override;\nvirtual int run_modal() = 0;\n"
              "a::time(0);\nwait_until(t);\nSetTimer(w, 1, 1000, nullptr);\n"
              "std::time_t t;\nMessageBeep(0);\nrest(Rest::kSleep, 1);\n"
              "host.time(0);\nstd::time_t time() const;\nmessage_box_ids(w, 1, 2);\nDispatchMessageW(&m);\n")
    assert find(DOOR_CALL, {"t.cpp": code_only(passed)}) == []


def test_the_system_is_asked_through_the_doors():
    found = find(DOOR_CALL, {name: code for name, code in code_files().items() if name.startswith("src/")})
    assert {f for f, _line, _name in found} >= set(DOOR_HOMES), "a door's implementation moved: mend DOOR_HOMES"
    check([hit for hit in found if hit[0] not in DOOR_HOMES], DOOR_CALLS_ALLOWED,
          "the system asked past the doors; go through App::doors (src/base/doors.h)")


# ---- exceptions: one that the program goes on from ends a debug run

CATCH = re.compile(r"\bcatch\s*\([^)]*\)\s*\{")
# What a block may do with it: tell the debug run (app.h log_caught, caught_exception and the `caught` of the
# hosts), hand it on, or end the run itself.
CATCH_TELLS = re.compile(r"\b(?:log_caught|log_caught_once|caught_exception|caught|log_exception|failed|throw|stop|guard_todo|"
                         r"guard_todo_site)\b")
_START_UP = "the program does not start, or looks in the next place"
_TOLD_BY_TODO = "a picture that does not load is told as an unported path is, which the soak's report lists"
_TOLD_BY_CALLER = "the caller tells it"
CATCHES_ALLOWED: dict[tuple[str, str], str] = {
    ("src/app/main.cpp", "return std::nullopt;"): _START_UP,
    ("src/app/main.cpp", "usage_box(std::string( ) + x.what()); return"): _START_UP,
    ("src/app/startup.cpp", "if (why) *why = x.what(); return false;"): _START_UP,
    ("src/briefing/gdi_canvas.cpp", "strip_.reset();"): "the intro loads the same strip first and tells it",
    ("src/desk/gdi_desk.cpp", "todo_(std::string( ) + e.what(), );"): _TOLD_BY_TODO,
    ("src/desk/scene_gdi.cpp", "if (todo) todo(std::string( ) + e.what(), );"): _TOLD_BY_TODO,
    ("src/help/hooks.cpp", "fail(name + + e.what()); return false;"): "the manual's file may lack, and the log says so",
    ("src/hud/gdi_canvas_win32.cpp", "if (why) *why = x.what(); return false;"): _TOLD_BY_CALLER,
    ("src/install/install_win32.cpp", "close_progress(c); c.log(std::string( ) + x."): "the installer runs without a script",
    ("src/intro/gdi_canvas.cpp", "fail( , x);"): "its log is app.h's log_caught (src/app/main.cpp)",
}


def quiet_catches(texts: dict[str, str]) -> list[tuple[str, int, str]]:
    """(file, line, start of the body) of every catch in the Win32 layer from which the program goes on without a word
    to a debug run, and without a comment "Ignored:" that says why. `texts` holds the files whole."""
    found = []
    for name, text in texts.items():
        if not WIN32_LAYER.search(name):
            continue
        code, lines = code_only(text), text.split("\n")
        for m in CATCH.finditer(code):
            depth, end = 1, m.end()
            while depth and end < len(code):
                depth += {"{": 1, "}": -1}.get(code[end], 0)
                end += 1
            first, last = code.count("\n", 0, m.start()), code.count("\n", 0, end)
            body = " ".join(code[m.end():end - 1].split())
            if CATCH_TELLS.search(body) or any("// Ignored:" in line for line in lines[first:last + 1]):
                continue
            found.append((name, first + 1, body[:44].rstrip()))
    return found


def test_the_catch_scan_tells_a_quiet_block_from_one_that_tells():
    text = ("void f() {\n    try { g(); } catch (const std::exception& x) {\n        log(x.what());\n    }\n"
            "    try { g(); } catch (const std::exception& x) {\n        app::log_caught(x.what());\n    }\n"
            "    try { g(); } catch (...) {\n        // Ignored: a line of the log alone.\n    }\n"
            "    try { g(); } catch (const Fault&) { throw; }\n}\n")
    assert quiet_catches({"src/hud/hooks.cpp": text}) == [("src/hud/hooks.cpp", 2, "log(x.what());")]
    assert quiet_catches({"src/hud/activity.cpp": text}) == []  # logic, which knows no debug run


def test_an_exception_that_the_program_goes_on_from_ends_a_debug_run():
    """A soak sees how a run ends: a catch that only logs would hide the fault from it (docs/debug-mode.md)."""
    files = {name: (REPO_ROOT / name).read_text(encoding="utf-8") for name in code_files() if name.startswith("src/")}
    check(quiet_catches(files), CATCHES_ALLOWED,
          "a catch of the Win32 layer that no debug run hears of; call app.h log_caught, or say why with \"Ignored:\"")


# ---- state: a variable with static storage has an owner (CLAUDE.md, "State has an owner")

# The types that remember only which log line was said (src/base/guard.h, src/app/todo_once.h). A
# variable of one of them, or a std::array of them, passes without an entry, and so does one of a struct
# that holds nothing but LogOnce flags and is named for it.
LOG_ONCE_TYPES = {"LogOnce", "LogOncePerText", "TodoOncePerText", "TodoOncePerSite"}
LOG_ONCE_HOMES = ("src/base/guard.h", "src/app/todo_once.h")
_FLAG_STRUCT = re.compile(r"\bstruct (\w+LogOnce) ?\{(?:\s*(?:\w+::)*LogOnce\s[\w\s,]+;)+\s*\}")
# The one question to such an object.
_FIRST_CALL = re.compile(r"(?:\.|->)\s*first(?=\s*\()")

_PARENS = r"\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)"
# What a declaration may carry that says nothing about its object, and decltype(...), which is a type.
_ATTRIBUTE = re.compile(rf"\[\[.*?\]\]|\b(?:alignas|__attribute__|__declspec)\s*{_PARENS}", re.DOTALL)
_DECLTYPE = re.compile(rf"\bdecltype\s*{_PARENS}")
# What may stand before a declaration in the same statement: labels, a condition, a macro's line.
_BEFORE = re.compile(
    r"^(?:(?:(?!class|struct|union|enum)\w+|case\b[^;]*?[^:]) ?:(?!:) ?|(?:else|do) "
    rf"|(?:if|for|while|switch)(?: constexpr)? ?{_PARENS} ?|[A-Z][A-Z0-9_]+ ?\([^()]*\) (?=\w))+")
_SPECIFIER = r"(?:static|thread_local|inline|constexpr|constinit|const|volatile|mutable|extern|typedef)"
_CLASS_KEY = r"(?:class|struct|union|enum(?: class| struct)?)"
_NAMESPACE_OPENS = re.compile(r"^(?:(?:inline )?namespace\b[\w: ]*|extern)$")  # extern "C": the literal is blanked
_TYPE_OPENS = re.compile(rf"^(?:template ?<.*> ?)?(?P<specifiers>(?:{_SPECIFIER} )*){_CLASS_KEY}"
                         r"(?: (?P<name>(?:\w+::)*\w+)(?: ?<.*>)?)?(?: final)?(?: ?:(?!:).*)?$")
_TYPE_DECLARED = re.compile(rf"^{_CLASS_KEY} (?:\w+::)*\w+(?: ?<.*>)?(?: ?: ?[\w: ]+)?$")
_NO_OBJECT = re.compile(r"^(?:using|namespace|typedef|friend|extern|static_assert|return|goto)\b|^[^={]*?\boperator\b")
# `auto [a, b] = pair();`
_BINDING = re.compile(rf"(?P<declared>(?:{_SPECIFIER} )*auto\b(?: const\b)? ?&{{0,2}}) ?\[(?P<names>[\w, ]+)\]")
# A static in the head of an if, a switch or a for, which is no statement of _statements().
_IN_HEAD = re.compile(r"\b(?:if|switch|for)(?:\s+constexpr)?\s*\(\s*((?=[^;()]*\b(?:static|thread_local)\b)[^;]*);")
# The labels before a declaration in its statement.
_LABELS = re.compile(r"(?:\s*(?:case\b(?:[^;:{}]|::)*|\w+)\s*:(?!:))*\s*")
# After its closing brace a body or a block is over; an initialiser is followed by punctuation.
_NEW_STATEMENT = re.compile(r"\s*(?:[\w~}]|::|\Z)")
# `(*name)(int)`, `(World::*name)(int)`, `(CALLBACK* name[4])(int)`: a pointer to a function or an array.
_POINTER = re.compile(r"\( ?(?:[\w:]+ ?)?[*&]+ ?(const )?(\w+) ?(?:\[[^\]]*\] ?)*\) ?[(\[]")
# An argument that no parameter of a function can be; a literal's text is blanked.
_VALUE = re.compile(r"[-+!~]? ?\d|[&*({]|(?:nullptr|true|false|new|this)\b")
_FURTHER = re.compile(r"([*& ]*(?:const )?)(\w+) ?(?:\[[^\]]*\] ?)*(?:$|[={(])")
_OWNS = re.compile(r"\b(?:(?:unique|shared|weak)_ptr|reference_wrapper) ?<(?! ?const\b)")


def _past(code: str, i: int, pair: str) -> int:
    """The index past the bracket that closes the one at `i`; the end of `code` if none does. In
    parentheses `<` and `>` are operators: `std::array<int, (1 << 3)>`."""
    depth = 0
    while i < len(code):
        if pair == "<>" and code[i] == "(":
            i = _past(code, i, "()")
            continue
        depth += (code[i] == pair[0]) - (code[i] == pair[1])
        i += 1
        if depth == 0:
            break
    return i


def _statements(code: str) -> list[tuple[int, str, str]]:
    """(offset, text, scope) of every statement of `code` that ends in a ';'. The scope is "namespace",
    "class", or "function" for every other pair of braces: a body, a block, a lambda, an initialiser. In
    the text braces that hold statements are empty, since these are listed for themselves."""
    found, outer = [], []
    scope, start, depth, text, read = "namespace", 0, 0, "", 0  # `text` holds the statement as far as `read`
    for m in re.finditer(r"[()\[\]{};]", code):
        c, i = m.group(), m.start()
        if c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        elif c == "{":
            head = _BEFORE.sub("", " ".join((text + code[read:i]).split()))
            outer.append((scope, start, depth, text + code[read:i] + "{", i + 1))
            scope = ("function" if depth else "namespace" if _NAMESPACE_OPENS.match(head)
                     else "class" if _TYPE_OPENS.match(head) else "function")
            start, depth, text, read = i + 1, 0, "", i + 1
        elif c == "}":
            inner, last = scope, text + code[read:i]
            scope, start, depth, text, opened = outer.pop()
            text += (last if inner == "function" and ";" not in code[opened:i] else "") + "}"
            read = i + 1
            if inner == "namespace" or (inner == "function" and not depth and _NEW_STATEMENT.match(code, i + 1)):
                start, text = i + 1, ""
        elif depth == 0:  # a ';', but not one of a for statement's head
            found.append((start, text + code[read:i], scope))
            start, text, read = i + 1, "", i + 1
    return found


def _bare(head: str) -> str:
    """`head` without its template arguments and array bounds."""
    flat, i = "", 0
    while i < len(head):
        if head[i] in "<[":
            i = _past(head, i, "<>" if head[i] == "<" else "[]")
            flat += "" if head.startswith("::", i) else " "
        else:
            flat += head[i]
            i += 1
    return " ".join(flat.split())


def _kind(declared: str, value: str, once: set[str]) -> str:
    """What an object is: "const", "log-once" or "mutable". `declared` is its declaration as far as the
    name, `value` its initialiser."""
    flat = _bare(declared)
    element = re.search(r"((?:\w+::)*\w+)$", _bare(re.sub(r"\bstd::array ?<([^<>]*),[^<>,]*>", r"\1", declared)))
    if element and element.group(1).split("::")[-1] in once:
        return "log-once"
    if re.search(r"\bconstexpr\b", flat):
        return "const"
    # A pointer or a reference is const when what it leads to is: `T* const` and `T&` lead to state.
    to, sign, own = (re.match(r"(.*)([*&])([^*&]*)$", flat) or re.match(r"(.*)()()$", flat)).groups()
    if not re.search(r"\bconst\b", to) or (sign == "*" and "const" not in own) or _OWNS.search(declared):
        return "mutable"
    # A const object that exists to run its initialiser once: `const bool wired = [] { ...; return true; }();`,
    # `static const int wired = (f(), 0);`.
    if re.search(r"\bbool$", flat) and re.search(r"\w ?\(|\[", value):
        return "mutable"
    return "mutable" if re.match(r"= ?\(", value) and len(_arguments(value, value.index("(") + 1)) > 1 else "const"


def _objects(text: str, scope: str, once: set[str]) -> list[tuple[str, str]]:
    """(name, kind) of every object with static storage that one statement of _statements() declares."""
    text = _BEFORE.sub("", " ".join(text.split()))
    braces = text.find("{")
    defined = _TYPE_OPENS.match(text[:braces].rstrip()) if braces >= 0 else None
    if defined and _NO_OBJECT.match(text) is None:  # `struct P {} x;` declares what `P x;` does
        text = f"{defined['specifiers']}{defined['name'] or 'unnamed'} {text[braces:].lstrip('{} ')}"
    while text.startswith("template"):
        text = text[_past(text, text.index("<"), "<>"):].lstrip() if re.match(r"template ?<", text) else text[9:]
    if _NO_OBJECT.match(text) or _TYPE_DECLARED.match(text):
        return []
    binding = _BINDING.match(text)
    if binding:
        kind = _kind(binding["declared"], text[binding.end():].lstrip(), once)
        return [(name, kind) for name in re.findall(r"\w+", binding["names"])] if scope == "namespace" else []
    stop = 0
    while stop < len(text) and text[stop] not in "={(,":
        stop = _past(text, stop, "<>" if text[stop] == "<" else "[]") if text[stop] in "<[" else stop + 1
    head, rest = text[:stop], text[stop:]
    if scope != "namespace" and not re.search(r"\b(?:static|thread_local)\b", head):
        return []
    pointer = _POINTER.match(rest)
    if pointer:
        return [(pointer.group(2), "const" if pointer.group(1) or "constexpr" in head else "mutable")]
    name = re.match(r"(.*[\w*&]) ?\b((?:\w+::)*\w+)$", _bare(head))
    if not name or not re.sub(rf"\b{_SPECIFIER}\b", "", name.group(1)).strip():
        return []  # no type: a constructor, a macro's line
    if rest.startswith("("):  # a function, or an object with its constructor's arguments
        values = _arguments(_bare(rest), 1)
        if scope == "class" or (scope == "namespace" and "thread_local" not in head and not any(
                _VALUE.match(a) or (not a and len(values) > 1) for a in values)):
            return []
    first, *further = _arguments(rest, 0)
    declared = head[:head.rindex(name.group(2).split("::")[-1])]
    found = [(name.group(2), _kind(declared, first, once))]
    for piece in further:
        m = _FURTHER.match(piece)
        if m:
            found.append((m.group(2), _kind(declared.rstrip("*& ") + m.group(1), piece[m.end(2):].lstrip(), once)))
    return found


def log_once_types(files: dict[str, str]) -> set[str]:
    return LOG_ONCE_TYPES | {m.group(1) for code in files.values() for m in _FLAG_STRUCT.finditer(code)}


def static_objects(files: dict[str, str]) -> list[tuple[str, int, str, str]]:
    """(file, line, name, kind) of every object with static storage that `files` (code_only text) define:
    at namespace scope, and declared static or thread_local in a class or a function."""
    once, found = log_once_types(files), []
    for file, code in files.items():
        code = _DIRECTIVE.sub(lambda m: "\n" * m.group().count("\n"), code)
        code = _ATTRIBUTE.sub(lambda m: re.sub(r"[^\n]", " ", m.group()), code)
        code = _DECLTYPE.sub(lambda m: "decltype_" + re.sub(r"[^\n]", "", m.group()), code)
        for start, text, scope in _statements(code):
            first = start + _LABELS.match(text).end()
            found += [(file, code.count("\n", 0, first) + 1, *o) for o in _objects(text, scope, once)]
        for m in _IN_HEAD.finditer(code):
            found += [(file, code.count("\n", 0, m.start(1)) + 1, *o) for o in _objects(m.group(1), "function", once)]
    return found


def other_log_once_types(files: dict[str, str]) -> list[tuple[str, int, str]]:
    """(file, line, name) of every type that has a log-once type's name, stands outside their two headers
    and holds something else than LogOnce flags. The scan knows the types by name."""
    names = "|".join(sorted(log_once_types(files)))
    defined = re.compile(rf"\b(?:class|struct|union|enum(?:\s+class)?)\s+({names})\b\s*(?:final\b\s*)?(?:\{{|:(?!:))"
                         rf"|\busing\s+({names})\s*=|\btypedef\b[^;{{}}]*\b({names})\s*;")
    return [(file, code.count("\n", 0, m.start()) + 1, m.group(m.lastindex))
            for file, code in files.items() if file not in LOG_ONCE_HOMES
            for m in defined.finditer(code) if not _FLAG_STRUCT.match(code, m.start())]


def first_calls(files: dict[str, str]) -> list[tuple[str, int, str]]:
    return [(file, line, "first") for file, line, _call in find(_FIRST_CALL, files)]


def doubled(found: list[tuple[str, int, str]]) -> list[str]:
    """The places of the variables that share a file and a name, so that one allow-list entry covers them."""
    times = Counter((file, name) for file, _line, name in found)
    return [f"{file}:{line} {name}" for file, line, name in found if times[file, name] > 1]


def mutable_statics(files: dict[str, str]) -> list[tuple[str, int, str]]:
    return [(file, line, name) for file, line, name, kind in static_objects(files) if kind == "mutable"]


# In every line the names g_... and no others are mutable objects with static storage.
_MUTABLE = """int g_a; int g_b = 1, *g_c = nullptr, g_d[4];
static bool g_a; inline std::map<std::string, bool> g_b; constinit int g_c = 0; App g_d;
std::function<bool(int, const char*)> g_a; std::unique_ptr<Host> g_b;
const char* g_a = nullptr; static const T* g_b; const char *const kA = "", *g_c = kA; T g_d = {1, {2}};
RECT g_a{1, 2, kA + kB, 4}; std::array<int, 3> g_b = {1, 2, 3}, g_c{}; int S::g_d = 0;
std::map<int, std::vector<int>> g_a = {{1, {2, 3}}, {4, {}}}; int g_b[(kA < 3) ? 1 : 2];
struct S { static int g_a; inline static bool g_b = false; int member = 0; static thread_local T g_c; };
Links& links() { static Links g_a; return g_a; }
template <class T> T& slot() { static T g_a; return g_a; }
template <class T> int g_a = 0; template <> int S<int>::g_b = 0;
void f() { if (a < b) { static std::set<std::string> g_a; } else { x(); } static T g_b(1, 2); }
void f() { for (int i = 0; i < 3; ++i) { static int g_a = 0; } switch (k) { case 1: static int g_b; } }
void f() { int static g_a = 0; static const Seam* g_b = nullptr; static thread_local int g_c; }
struct S { S() : a_(1), b_{2} { static bool g_a = false; } void f() { static T g_b(1, 2); } int a_, b_; };
S::S(T a = {}) : x_{1}, y_(2) { static bool g_a = false; }  int g_b;
void f(T a = {}, U b); int g_a; void f(T a = {}, U b = {}) { } int g_b; App::App() = default; int g_c;
auto f() -> std::array<int, 2> { return {}; } int g_a; bool operator<(A a, B b) { return true; } int g_b;
auto g_a = [] { static int g_b; return g_b; }; void f() { run([] { static int g_c = 0; ++g_c; }); }
const Entry kTable[] = {{1, [] { static int g_a; return g_a; }}};
struct S { int a = [] { static int g_a; return 1; }(); }; struct { int x; } g_b; struct T { int a; } g_c, *g_d;
enum E { kA } g_a; static union { int i; } g_b; void f() { struct L { int a; }; static L g_c; }
void f() { static struct { int a; } g_a; static struct P { int a; } g_b; static struct P { int a; } g_c{1}; }
void (*g_a)(int) = nullptr; static LRESULT (CALLBACK* g_b)(int); int (World::*g_c)(int); void (*g_d[2])();
T g_a(1, 2); static T g_b(kA, nullptr); T g_c(&x), g_d; T g_e([](int a) { return a; }); thread_local T g_f(kA);
alignas(16) int g_a[4]; __attribute__((aligned(4))) static int g_b; [[maybe_unused]] static T g_c; decltype(kX) g_d = 1;
namespace a::b { inline namespace c { namespace { int g_a; } } int g_b; } extern "C" { int g_c; }
struct tm g_a; struct tm g_b{}; unsigned long g_c; std::atomic<int> g_d{0}; SOME_MACRO(1) int g_e;
static T& g_a = *new T; T* const g_b = new T; const std::unique_ptr<T> g_c = make(); auto& g_d = links();
const bool g_a = [] { slot() = f; return 1; }(); void f() { static const bool g_b = (wire(), true); }
static const int g_a = (wire(), 0); static const bool g_b{wire()}; base::LogOnce* g_c; std::vector<LogOnce> g_d;
struct OtherLogOnce { LogOnce a; int count; }; OtherLogOnce g_a;
void f() { if (static int g_a = 0; ++g_a > 3) { return; } for (static T g_b{}; go(g_b);) { } }
std::array<int, (1 << 3)> g_a; std::array<int, (kA > 3 ? 1 : 2)> g_b{}; auto [g_c, g_d] = pair();
auto& [g_a, g_b] = pair();"""
_NOT_MUTABLE = """constexpr int kA = 1; inline constexpr const wchar_t* kB = L"Space"; const bool kC = true, kD{kC};
const std::array<int, 2> kT = {1, 2}; static const char* const kNames[] = {"a", "b"}; const static int kB[1] = {1};
extern App a; extern "C" T header; int f(int a); static int f2(int a, int b = 3) { int c = 0; return c; }
int f(const std::array<int, 4>& a); void g(int a = 3, const T& b = {}, void (*c)(int) = nullptr);
struct S { static T invalid() noexcept { return nullptr; } static S make(int n); static constexpr int kB = 2; int m; };
struct S { S& operator=(const S&) = delete; unsigned a : 3; friend bool operator==(S a, S b) { return true; } };
class T; struct U<int>; enum class E : int { kA, kB = 2 }; enum { kC, kD }; enum F : int; template class V<int>;
using X = std::function<void(int)>; typedef int Y; typedef struct { int a; } Z; typedef void (*G)(int);
void f() { static const std::vector<int> t = make(); static constexpr int k[] = {1, 2}; int x = static_cast<int>(y); }
void f() { static base::LogOnce once; static std::array<base::LogOnce, 13> each; app::TodoOncePerSite todo; }
struct TickLogOnce { LogOnce a, b; base::LogOnce c; }; TickLogOnce flags; static LogOncePerText texts;
void f() { struct L { static int g(int a) { return a; } static int h(int a); int b; }; L l; int a = 0, b = 1; }
void f() { if (const int a = g(); a > 1) { return; } auto h = [](int a) { int b = a; return b; }; h(1); }
template <class T> struct Traits { static void close(T h) noexcept { CloseHandle(h); } }; S(int) -> S<int>;
S::S(int x) : v_(x), w_{2} { int z = 0; } friend_macro(1); namespace a = b::c; int main() try { } catch (...) { }
const Entry kTable[] = {{1, [] { return 2; }}, {3, nullptr}}; int (*fn(int))(int);
static_assert(sizeof(int) == 4); const T& kR = kTable[0]; static const T kS[] = {{f(1), 2}, {3, 4}};
const auto [kA, kB] = pair(); const std::array<int, (1 << 3)> kC = {}; void f() { auto [a, b] = pair(); }
void f() { if (auto [a, b] = pair(); a) { } if (static const int kA = 3; b < kA) { } for (int i = 0; i < 3;) { } }"""


def test_the_static_scan_tells_mutable_objects_from_the_rest():
    pairs = zip_longest(_MUTABLE.splitlines(), _NOT_MUTABLE.splitlines(), fillvalue="")
    lines = [line for pair in pairs for line in pair]
    want = sorted({(at, name) for at, line in enumerate(lines, 1) for name in re.findall(r"\bg_\w+", line)})
    # One file, so that each line is also read after all the forms above it.
    found = mutable_statics({"t.cpp": code_only("\n".join(lines))})
    assert sorted((line, name.split("::")[-1]) for _f, line, name in found) == want


def test_a_static_is_told_at_its_own_line():
    code = ("struct S {\npublic:\n    static int g_a;\nprivate: static T g_b;\n};\nvoid f(int k) {\n    switch (k) {\n"
            "    case ns::kA:\n    case 2:\n        static int g_c;\n    }\n"
            "    if (\n        static int g_d = 0; g_d) { }\n}\n")
    found = mutable_statics({"t.cpp": code})
    assert [(line, name) for _f, line, name in found] == [(3, "g_a"), (4, "g_b"), (10, "g_c"), (13, "g_d")]
    assert doubled(found) == []
    assert doubled([*found, ("u.cpp", 1, "g_a"), ("t.cpp", 20, "g_a")]) == ["t.cpp:3 g_a", "t.cpp:20 g_a"]


# (file, name): why the variable stays static. One entry is one variable.
STATICS_ALLOWED: dict[tuple[str, str], str] = {
    ("src/app/main.cpp", "g"): "the program itself, the owner of all the rest",
    ("src/base/guard.h", "g_guard_sink"): "the guard log's one sink, set at the start; it reaches nothing but the log",
    ("src/dialogs/dialogs_win32.cpp", "g_creating"):
        "a dialog's WM_MEASUREITEM comes before WM_INITDIALOG hands the procedure its object",
    ("src/gfx/win16_edit_win32.cpp", "t_edit"): "Windows gives a hook procedure no context pointer",
}


def port_files() -> dict[str, str]:
    return {name: code for name, code in code_files().items() if name.startswith("src/")}


def test_no_mutable_variable_has_static_storage():
    for name, code in port_files().items():  # a brace that an #else closes twice would hide what follows
        code = _DIRECTIVE.sub("", code)
        assert code.count("{") == code.count("}") and code.count("(") == code.count(")"), f"{name}: unbalanced brackets"
    found = mutable_statics(port_files())
    check(found, STATICS_ALLOWED,
          "a mutable variable with static storage; give it an owner (App, World, a part, a window's state)")
    assert not doubled(found), "two variables of an allowed name in one file: " + ", ".join(doubled(found))


# A log-once object passes because it reaches a log line only. first() is what could make it state: a file
# that asks it needs an entry, and that the answer decides a log call alone there is the reviewer's to see.
FIRST_CALLS_ALLOWED: dict[tuple[str, str], str] = {
    **_names("the types' own use", {file: "first" for file in LOG_ONCE_HOMES}),
    **_names("the answer decides a log line and nothing else", {
        "src/app/main.cpp": "first",
        "src/app/startup.cpp": "first",
        "src/app/wndproc.cpp": "first",
        "src/desk/main_ship.cpp": "first",
        "src/nav/nav_win32.cpp": "first",
        "src/world/ambulance.cpp": "first",
        "src/world/cheats.cpp": "first",
        "src/world/rescale.cpp": "first",
    }),
}


def test_the_log_once_scan_tells_a_flag_from_state():
    flags = "struct TickLogOnce { LogOnce a, b; };\nusing base::LogOnce;\nclass LogOnce;\nstatic LogOnce once;\n"
    home = "class LogOnce {\n};\n"
    assert other_log_once_types({"src/base/guard.h": home, "src/world/a.cpp": flags}) == []
    for state in ("struct LogOnce { int visits = 0; };", "struct TickLogOnce { int visits; };",
                  "class LogOnce final : public B { int n; };", "enum class LogOnce : int { kA };",
                  "using LogOnce = int;", "typedef int LogOnce;"):
        assert len(other_log_once_types({"src/world/a.cpp": flags, "src/world/b.cpp": state})) == 1, state
    asked = "if (seen.first()) return;\nvisited.at(i).first();\np->first (key);\n"
    asked += "pair.first = 1; x.first_one(); first();\n"
    assert first_calls({"t.cpp": asked}) == [("t.cpp", 1, "first"), ("t.cpp", 2, "first"), ("t.cpp", 3, "first")]


def test_a_log_once_object_reaches_a_log_line_only():
    check(other_log_once_types(port_files()), {},
          "another type under a log-once type's name, which the static scan would pass")
    check(first_calls(port_files()), FIRST_CALLS_ALLOWED,
          "a log-once object asked first(); if the answer decides more than a log line, it is state and has an owner")


# What the text does not show: a static that a macro makes; `T name(arg);` at namespace scope where the
# argument reads as a parameter or is a literal; and whether a const object is constant from the start or
# got its value from the run, as a const pointer to state does. The objects of the Debug Windows build show
# it, as long as they are newer than what they were compiled from. They are told apart by the last part of
# their names, so a macro's inline variable under the name of a header's stays unseen.
WINDOWS_BUILD = REPO_ROOT / "build/mingw-x64"
NM = "x86_64-w64-mingw32-nm"
_FILLED_TABLE = "a table or an all-zero record, filled from constants at its first use and only read from then on"
# (file, name): what it is.
OBJECT_STATICS_ALLOWED: dict[tuple[str, str], str] = {
    ("src/audio/tsf_impl.cpp", "genMetas"): "a table of TinySoundFont (third_party/)",
    **_names(_FILLED_TABLE, {
        "src/assets/known_files.cpp": "rows",
        "src/audio/opl3_bank.cpp": "bank",
        "src/desk/main_ship.cpp": "zero",
        "src/formats/bytes.cpp": "table",
        "src/formats/zip.cpp": "table",
        "src/gfx/surface.cpp": "table",
        "src/gfx/wing_cut.cpp": "m",
        "src/help/export.cpp": "kSymbol kWingdings",
        "src/nav/boxes.cpp": "t",
        "src/settings/settings.cpp": "f",
        "src/shell/command_table.cpp": "t",
        "src/world/roster_build.cpp": "e zero",
    }),
}


def _output(*command: str) -> str:
    return subprocess.run(command, cwd=WINDOWS_BUILD, capture_output=True, text=True, check=True).stdout


def current_objects() -> dict[str, str]:
    """Object -> source of each file of src/ whose object is newer than all it was compiled from."""
    times: dict[str, float] = {}

    def time(name: str) -> float:
        if name not in times:
            path = WINDOWS_BUILD / name
            times[name] = path.stat().st_mtime if path.is_file() else float("inf")
        return times[name]

    current = {}
    for m in re.finditer(r"^(src/\S+\.obj): .*\n((?:    .+\n)+)", _output("ninja", "-n", "-t", "deps"), re.MULTILINE):
        made_from = [line.strip() for line in m.group(2).splitlines()]  # the source, then its headers
        source = (WINDOWS_BUILD / made_from[0]).resolve()
        if source.is_relative_to(REPO_ROOT) and max(map(time, made_from)) <= time(m.group(1)) < float("inf"):
            current[m.group(1)] = source.relative_to(REPO_ROOT).as_posix()
    return current


_LISTED = re.compile(r"^(\S+\.obj):[0-9a-f]* +([bBdD]) (?!\.|guard variable |std::)(.+)$", re.MULTILINE)


def _without_arguments(name: str) -> str:
    """A listed name without its template arguments and parameter lists: one text for all instances."""
    flat, i = "", 0
    while i < len(name):
        if name[i] in "<(":
            i = _past(name, i, "<>" if name[i] == "<" else "()")
        else:
            flat += name[i]
            i += 1
    return flat


def object_statics(listing: str, sources: dict[str, str]) -> Counter:
    """(source, last part of the name, external) -> how many variables in writable memory the output of
    nm -A -C lists. The instances of one template count as one variable, as do overloads."""
    listed = Counter((sources[m.group(1)], m.group(3).replace("[abi:cxx11]", ""), m.group(2).isupper())
                     for m in _LISTED.finditer(listing))
    variables: Counter = Counter()  # as many as one instance has
    for (file, name, external), count in listed.items():
        key = (file, _without_arguments(name), name.split("::")[-1], external)
        variables[key] = max(variables[key], count)
    found: Counter = Counter()
    for (file, _whole, name, external), count in variables.items():
        found[file, name, external] += count
    return found


def unseen_statics(found: Counter, objects: list[tuple[str, int, str, str]]) -> list[tuple[str, int, str]]:
    """(file, 0, name) of the variables of object_statics() that `objects`, of static_objects(), do not
    account for: more of a name than the file's text shows as mutable or log-once. A const object that is
    constant from the start is in .rdata, which is not listed; one that is listed was filled by the run. A
    header's name excuses an external variable only, as an inline function's or an inline variable is."""
    shown = Counter((file, name.split("::")[-1]) for file, _line, name, kind in objects if kind != "const")
    in_headers = {name for file, name in shown if not file.endswith(".cpp")}
    left: Counter = Counter()
    for (file, name, external), count in found.items():
        if not (external and name in in_headers):
            left[file, name] += count
    return [(file, 0, name) for (file, name), count in sorted(left.items()) if count > shown[file, name]]


def test_the_object_scan_reads_the_variables_of_a_listing():
    listing = ("a.obj:0000000000000000 b .bss\na.obj:0000000000000010 b is::(anonymous namespace)::g_a\n"
               "a.obj:0000000000000000 D is::base::sink[abi:cxx11]()::g_b[abi:cxx11]\na.obj:0000000000000000 r is::kT\n"
               "a.obj:0000000000000000 D guard variable for is::base::sink()::g_b\na.obj:0000000000000000 T is::f()\n"
               "a.obj:                 U is::g_c\na.obj:0000000000000000 b std::__ioinit\n"
               "a.obj:0000000000000020 b is::each<is::f(int)::{lambda(A&)#1}>(is::f(int)::{lambda(A&)#1})::once\n"
               "a.obj:0000000000000021 b is::each<2ull>(int)::once\n"
               "a.obj:0000000000000022 b is::f()::once\na.obj:0000000000000023 b is::f()::once\n")
    assert object_statics(listing, {"a.obj": "src/a.cpp"}) == {
        ("src/a.cpp", "g_a", False): 1, ("src/a.cpp", "g_b", True): 1, ("src/a.cpp", "once", False): 3}


def test_the_object_scan_tells_what_the_text_does_not_account_for():
    def unseen(text: str, *listed: tuple[str, str]) -> list[str]:
        listing = "".join(f"a.obj:0000000000000000 {section} is::{name}\n" for section, name in listed)
        header = "inline void log() { static LogOnce once; }\ninline const T& table() { static const T kT = make(); }\n"
        objects = static_objects({"src/a.cpp": text, "src/a.h": header})
        return [name for _f, _line, name in unseen_statics(object_statics(listing, {"a.obj": "src/a.cpp"}), objects)]

    keep = "KEEP(int, once);"
    assert unseen("static LogOnce once; int g_a;", ("b", "once"), ("B", "g_a"), ("D", "log()::once")) == []
    assert unseen(f"void f() {{ {keep} }}", ("b", "f()::once")) == ["once"], "a header's name, not its variable"
    assert unseen(f"void f() {{ static LogOnce once; {keep} }}", ("b", "f()::once"), ("b", "f()::once")) == ["once"]
    assert unseen("", ("D", "table()::kT")) == ["kT"]
    for state in ("static const PMut m;", "static const auto m = std::make_unique<State>();",
                  "static const P m = make();", "static const std::array<State*, 2> m = {f(), g()};",
                  "static const int m = a;"):
        assert unseen(state, ("b", "f(int)::m")) == ["m"], state
        assert unseen(state) == [], "constant from the start: in .rdata"


def test_the_built_objects_hold_no_static_that_the_text_scan_misses():
    if not all((shutil.which("ninja"), shutil.which(NM), (WINDOWS_BUILD / ".ninja_deps").is_file(),
                (WINDOWS_BUILD / "build.ninja").is_file())):
        pytest.skip("no build/mingw-x64, or no ninja or nm to read it with")
    objects = current_objects()
    found = object_statics(_output(NM, "-A", "-C", *objects) if objects else "", objects)
    check(unseen_statics(found, static_objects(port_files())),
          {entry: why for entry, why in OBJECT_STATICS_ALLOWED.items() if entry[0] in objects.values()},
          "a variable with static storage that the text does not show, or a const one that the run fills; give state "
          "an owner, and a table an entry")
    sources = {name for name in port_files() if name.endswith(".cpp")}
    if sources - set(objects.values()):
        pytest.skip(f"{len(sources - set(objects.values()))} of {len(sources)} objects of build/mingw-x64 are missing "
                    "or older than their sources: build it first; the others pass")


# ---- the layout: .clang-format (maintainability pass, step 7)

CLANG_FORMAT_MAJOR = 23  # the release .clang-format was written against; another one lays a few constructs out differently
FORMATTED_DIRS = ("src", "tests", "tools")


def clang_format_major() -> int | None:
    exe = shutil.which("clang-format")
    if not exe:
        return None
    m = re.search(r"version (\d+)\.", subprocess.run([exe, "--version"], capture_output=True, text=True).stdout)
    return int(m.group(1)) if m else None


def unformatted(files: list[str]) -> list[str]:
    """Those of `files` (paths from the repository's root) that clang-format would change."""
    bad: set[str] = set()
    for i in range(0, len(files), 60):
        run = subprocess.run(["clang-format", "--style=file", "--dry-run", "-Werror", *files[i:i + 60]],
                             cwd=REPO_ROOT, capture_output=True, text=True)
        if run.returncode != 0:
            found = set(re.findall(r"^([^:\n]+):\d+:\d+: error", run.stderr, flags=re.M))
            bad |= found or set(files[i:i + 60])  # a failure without a place names its whole batch
    return sorted(bad)


def test_the_sources_are_formatted(tmp_path):
    """Every C++ file of src/, tests/ and tools/ is as clang-format leaves it under the repository's .clang-format:
    `clang-format -i <file>` settles a finding. The scan's own check first: a file with a doubled blank and a
    misplaced brace is found. It skips where clang-format 23 is not installed, so at a stage's end a skip here counts
    as a failure."""
    major = clang_format_major()
    if major != CLANG_FORMAT_MAJOR:
        pytest.skip(f"clang-format {CLANG_FORMAT_MAJOR} is not installed (found {major})")
    probe = REPO_ROOT / "work" / "format-probe" if (REPO_ROOT / "work").is_dir() else tmp_path
    probe.mkdir(parents=True, exist_ok=True)
    (probe / ".clang-format").write_text((REPO_ROOT / ".clang-format").read_text(encoding="utf-8"), encoding="utf-8")
    (probe / "good.cpp").write_text("int f(int a) {\n    return a + 1;\n}\n", encoding="utf-8")
    (probe / "bad.cpp").write_text("int f(int a)\n{\n  return a+1 ;\n}\n", encoding="utf-8")
    seen = subprocess.run(["clang-format", "--style=file", "--dry-run", "-Werror", "good.cpp", "bad.cpp"],
                          cwd=probe, capture_output=True, text=True)
    assert "bad.cpp" in seen.stderr and "good.cpp" not in seen.stderr, seen.stderr
    files = sorted(p.relative_to(REPO_ROOT).as_posix() for d in FORMATTED_DIRS for p in (REPO_ROOT / d).rglob("*")
                   if p.suffix in (".cpp", ".h"))
    assert len(files) > 700, "the sources were not found"
    bad = unformatted(files)
    assert not bad, "not as clang-format leaves it (run clang-format -i on each): " + ", ".join(bad)
