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
    assert {("src/base/arith16.h", "lo16"), ("src/world/pilot_guards.h", "ship_or_zero")} <= read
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
        "src/hud/hooks.cpp": "seg18_7b2",
        "src/world/collide.h": "seg18_633c",
        "src/world/damage.cpp": "seg18_633c",
        "src/world/effects.cpp": "seg18_5350",
        "src/world/effects.h": "seg18_5350",
        "src/world/flight_hooks.cpp": "seg18_551a seg18_59ec",
        "src/world/shots.cpp": "seg18_3f02 seg18_49d8 seg18_4dc4",
        "src/world/shots.h": "seg18_3f02 seg18_49d8 seg18_4dc4",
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
        "src/world/update.cpp": "dg_913a dg_913c seg18_d94",
        "src/world/update.h": "seg18_d94",
        "src/world/world.h": "w913a w913c",
    }),
    **_names(_SHIP_82, {
        "src/world/capture.cpp": "seg13_4eec w82",
        "src/world/capture.h": "seg13_4eec",
        "src/world/commands.cpp": "seg13_4eec",
        "src/world/commands.h": "seg13_4eec",
        "src/world/flight_hooks.cpp": "seg13_4eec",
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
        "src/world/flight_hooks.cpp": "w1318",
        "src/world/lightning.cpp": "w1318",
        "src/world/roster.cpp": "w1318",
        "src/world/world.h": "w1318",
    }),
    **_names(_GLOBAL, {
        "src/gfx/pad.h": "d92dc",
        "src/hud/activity.cpp": "w967a",
        "src/hud/activity.h": "w967a",
        "src/hud/watch_win32.cpp": "w967a",
        "src/world/ambulance.cpp": "w94b2 w9596",
        "src/world/ambulance.h": "w9596",
        "src/world/capture.cpp": "w05c0 w94b2",
        "src/world/collide.cpp": "ba198",
        "src/world/collide.h": "ba198 w8e30",
        "src/world/damage.cpp": "w8e30",
        "src/world/gate_exit.cpp": "w05c0",
        "src/world/input.cpp": "w05c0",
        "src/world/pilot.h": "due_1d12",
        "src/world/pilot_steer.cpp": "w8e3c",
        "src/world/pilot_steer.h": "w8e3c",
        "src/world/pilot_tick.cpp": "due_1d12",
        "src/world/player_tick.cpp": "w94b2",
        "src/world/roster.cpp": "d8e08",
        "src/world/setup.cpp": "w8e34 w9348",
        "src/world/update.cpp": "dg_588 dg_5a4",
        "src/world/update.h": "dg_588 dg_5a4",
        "src/world/wave_end.cpp": "w9330 w93b2",
        "src/world/world.h": "d8e08 w05c0 w8e34 w9330 w9348 w93b2 w94b2",
    }),
    **_names(_SAVED, {
        "src/dialogs/save_game.cpp": "a193 a1cf ba193 w93ac w94ca w967c wa1cd wa1cf",
        "src/formats/savegame.cpp": "a193 a1cf w93ac w94ca w967c",
        "src/formats/savegame.h": "a193 a1cf w93ac w94ca w967c",
        "src/world/setup.cpp": "ba18f ba193 w93ac w94ca w967c wa1cd wa1cf",
        "src/world/setup_generate.cpp": "w94ca w967c",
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
    }),
    **_names(_READER, {
        "src/desk/hooks.cpp": "byte_07 byte_08 byte_19 byte_1a",
        "src/dialogs/dialogs_win32.cpp": "byte_07 byte_08 byte_1a",
        "src/formats/records.cpp": "byte_50 byte_51 dword_5c dword_60",
        "src/formats/records.h": "byte_50 byte_51 dword_5c dword_60",
        "src/formats/ships.cpp": "byte_07 byte_08 byte_19 byte_1a byte_1c byte_1d byte_1e byte_1f word_15 word_17",
        "src/formats/ships.h": "byte_07 byte_08 byte_19 byte_1a byte_1c byte_1d byte_1e byte_1f word_15 word_17",
        "src/hud/hooks.cpp": "byte_07 byte_08 byte_19 byte_1a",
        "src/hud/wave_win32.cpp": "byte_07 byte_08 byte_19",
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
_WIRING = ("a wiring file with its state at file scope: split by subject once that state has owners "
           "(docs/PLAN.md, maintainability pass, step 6)")
LONG_FILES_ALLOWED = {
    ("src/hud/hooks.cpp", "lines"): _WIRING,
    ("src/hud/wave_win32.cpp", "lines"): _WIRING,
    ("src/world/flight_hooks.cpp", "lines"): _WIRING,
}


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
_WIRING_STATE = ("wiring that installs a window's state held at file scope: split when that state has owners "
                 "(docs/PLAN.md, maintainability pass, step 6)")
LONG_BODIES_ALLOWED = {
    ("src/hud/hooks.cpp", "install_hud_hooks"): _WIRING_STATE,
    ("src/hud/wave_win32.cpp", "install_wave"): _WIRING_STATE,
}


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
    assert any(body == "HlpFile::parse_topics" or f == "src/hud/hooks.cpp" for f, _line, body in read), \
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
