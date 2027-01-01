"""What the log of a debug run says and how the run ended (tools/debug/soak.py): the facts of a log, the outcome of a
process, and the signature, which is the same for runs that ended the same way. No text of these holds a directory of
the machine or the account's name.

    python3 -I tools/debug/soak_log.py RUN.LOG     prints the facts of one log as JSON
"""
from __future__ import annotations

import json
import os
import re
import sys
from collections import Counter
from collections.abc import Callable, Iterator
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import TYPE_CHECKING, BinaryIO

if TYPE_CHECKING:
    from soak_plan import RunPlan


# ---- texts without the machine in them

class Cleaner:
    """Takes the machine's directories and the account's name out of a text of the program. `hide` goes over it first:
    what else no text may hold (soak_registration.py)."""

    def __init__(self, *roots: Path, hide: Callable[[str], str] = str):
        self.roots = roots
        self.hide = hide
        self.rules = [(self.pattern(root), "") for root in roots if len(root.parts) > 1]
        self.rules.append((self.pattern(Path.home()), "~/"))
        self.rules.append((re.compile(r"(?i)(?:\b[a-z]:)?[\\/]{1,2}(?:home|users)[\\/]{1,2}[^\\/\s\"']+"), "~"))
        account = Path.home().name
        if len(account) > 2 and account != "root":  # which is a word of the program's too
            self.rules.append((re.compile(rf"(?i)(?<![a-z0-9]){re.escape(account)}(?![a-z0-9])"), "user"))

    @staticmethod
    def pattern(path: Path) -> re.Pattern[str]:
        """The directory in Unix's form and in the one Wine gives it (Z:\\...), with the slash behind it."""
        parts = "".join(r"[\\/]{1,2}" + re.escape(part) for part in path.parts[1:])
        return re.compile(rf"(?i)(?:\b[a-z]:)?{parts}(?![\w.-])[\\/]{{0,2}}")

    def __call__(self, text: str) -> str:
        text = self.hide(text)
        for pattern, stand_in in self.rules:
            text = pattern.sub(stand_in, text)
        return text


# An address of the original and the number of a screen keep their digits: they say what a text is about.
NUMBER = re.compile(r"((?:seg\d+|DGROUP):0x[0-9a-fA-F]+|\bstate \d+)|0x[0-9a-fA-F]+|\d+")


def without_numbers(text: str) -> str:
    return NUMBER.sub(lambda m: m[1] or "N", text)


def without_line(text: str) -> str:
    """A run's text without the number of the script's line, which is another one in the record."""
    return re.sub(r"\b(by )?line \d+(: )?", "", text).replace("debug run: note: ", "debug run: ")


def shortened(text: str, most: int = 200) -> str:
    return text if len(text) <= most else text[:most - 3] + "..."


def shortened_before_address(text: str, most: int) -> str:
    """A text of the log, "WHAT (ADDRESS)", with its address whole."""
    what, bracket, address = text.rpartition(" (")
    if len(text) <= most or not bracket or len(address) > most // 2:
        return shortened(text, most)
    return shortened(what, most - len(bracket + address)) + bracket + address


# ---- the log of a run

# The screens (src/shell/game_state.h) and the line that the log has of each, should it have none of the state's.
SCREENS = {
    0: ("intro", "intro: phase "), 1: ("wave", "world: wave start "), 2: ("debriefing", "the debriefing page"),
    3: ("briefing", "briefing: wave "), 4: ("game over", "GAME OVER drawn"), 5: ("high scores", "high scores: "),
    6: ("ambulance", "debug run: dialog 194 "), 7: ("help", None), 8: ("Hall of Justice", "hall: phase "),
    9: ("ending", None),
}
UNPORTED_SCREENS = (7, 9)
# The wave kinds DGROUP:0x9320 that have a name here; 0 ... 5 are the ordinary waves (world.md "Categories").
RACE, DUEL = "6", "7"
KINDS = {RACE: "races", DUEL: "duels"}
TEST_TRACKS = ("Lazy Loop", "SDi Speedway", "Grand Prix")
# What the driver of whole games says of the end of a race or a duel (src/debug/race_wave.cpp, duel_wave.cpp), and the
# column of the report that counts it.
CONTEST_ENDS = {"finished": "finished", "won": "finished", "left by the gate": "left", "left by the exit box": "left",
                "died": "died", "not finished in its time": "given up"}
ENTERED = "entered"
WAVE = 1
DEATHS = (4, 5)  # where a wave leads that the player did not live through

# What the runs aim to reach: what the report calls it, the log's line, and whether it takes the full game.
AIMS = tuple((label, re.compile(pattern), full) for label, pattern, full in (
    ("the intro's end (dialog 267)", r"debug run: dialog 267 ", False),
    ("New Game (321)", r"debug run: dialog 321 ", False),
    ("the exit box (244)", r"debug run: dialog 244 ", False),
    ("the ambulance's shop (194)", r"debug run: dialog 194 ", False),
    ("the sale dialog (378)", r"debug run: dialog 378 ", False),
    ("the options (100)", r"debug run: dialog 100 ", False),
    ("the ambulance's refusal", r"debug run: box ambulance-refusal ", False),
    ("a death's box", r"debug run: box string-box ", False),
    ("the audio options (999)", r"debug run: dialog 999 ", False),
    ("the popup menu", r"debug run: popup popup-menu ", False),
    ("the save dialog (167)", r"debug run: dialog 167 ", False),
    ("the save's message", r"debug run: box save-message ", False),
    ("the refusal of a saved game", r"debug run: box restore-refused ", False),
    ("the ambulance's left screen, clicked", r"seg16:0x68d6: MessageBox 2322 ", False),
    ("the new demo (589)", r"debug run: dialog 589 ", False),
    ("the order form (693)", r"debug run: dialog 693 ", False),
    ("the end of the program (799)", r"debug run: dialog 799 ", False),
    ("the manual", r"help: seg2:0x190a", False),
    ("a window in place of the full screen", r"debug run: the window's client is ", False),
    ("a wave by the ship's own controls", r"debug run: note: action: wave ", False),
    ("the gate reached by hand", r"debug run: note: action: to the gate", False),
    *((f"a wave of kind {kind}", rf"world: load .*; kind {kind},", False) for kind in range(6)),
    ("a race", r"world: load .*; kind 6,", False),
    ("a race on SDi Speedway", r'navigation Enter: hand-over "SDi Speedway" ', True),
    ("a race on the Grand Prix", r'navigation Enter: hand-over "Grand Prix" ', True),
    ("a race finished", r"debug run: note: race: over: .*: finished", False),
    ("a race won", r"debug run: note: race: over: .*: finished, place 1 ", False),
    ("a race ended by Esc", r"debug run: note: race: Esc", False),
    ("a duel", r"world: load .*; kind 7,", True),
    ("a duel won", r"debug run: note: duel: over: .*: won", True),
    ("a directory visited before", r"navigation Enter: record \d+ found for ", False),
    ("a directory in a directory", r'navigation Enter: hand-over "T:\\[^"\\]+\\[^"\\]+\\', False),
    ("a wave with 8 ships", r"hud: seg14:0x0\(-?\d+\) wave \d+: 8 ships", False),
    ("wave 20 of a game", r"world: wave start seg9:0x60bc wave (?:[2-9]\d|\d{3,}),", False),
    ("a rescale in a wave", r"hud: seg10:0x9a2a's ", False),
    ("an icon captured", r"message seg3:0x6ec\(.*, 0x55\)", False),
    ("repairs by the ambulance", r"message seg3:0x6ec\(.*, 0x54\)", False),
    ("an arrest", r"hall: text ", False),
    ("a score list of ten or more", r"score list seg6:0x6576: \d{2,} entries", False),
))

RESULT = re.compile(r"inspace: debug run: ([a-z][a-z-]*) after (\d+) ms and (\d+) frames, at tick (\d+)(?:: (.*))?")
STATE = re.compile(r"inspace: debug run: state (\d+) -> (\d+) at tick \d+(?:,.*?(?:, (\d+) captured)?)?$")
WAVE_START = re.compile(r"inspace: world: wave start \S+ wave (\d+),")
WAVE_KIND = re.compile(r"inspace: world: load .*; kind (-?\d+),(?:.* opponents (\d+),)?")
CONTEST_STOPPED = re.compile(r"inspace: debug run: note: (?:race|duel): stopped: (.*)")
HAND_OVER = re.compile(r'inspace: navigation Enter: hand-over "([^"]*)"')
CONTEST_OVER = re.compile(rf"inspace: debug run: note: (?:race|duel): over: [^:]*: ({'|'.join(CONTEST_ENDS)})\b")
QUESTION = re.compile(r"inspace: debug run: (box|dialog|popup|pick) (\S+) (?:not )?answered")
EDITION = re.compile(r"inspace: edition check \(.*?\): 920c (-?\d+),")
GAVE_UP = re.compile(r"inspace: debug run: note: .*?no way out of (.{1,60}) after \d+ s")
KEY = re.compile(r"\bkey 0x[0-9a-fA-F]+")
# The checks of the standard library, and an exception that nothing caught. The checked build's text goes on over
# the next lines and names the container's type below them; the other builds have both in one line.
LIBRARY_CHECK = re.compile(r"Error: (attempt .*)|(Assertion '.*' failed)|(terminate called .*)")
LIBRARY_TYPE = re.compile(r"^\s*type = (std::.*);$|\[with _Tp = ([^;\]]+)")
MOST_CHECK_LINES = 4
# Where the program was when a check of the library ended it (src/app/debug_run.cpp tell_abort).
ABORT = re.compile(r"inspace: debug run: aborted at((?: 0x[0-9a-f]{1,16})+)$")
CRASH = re.compile(r"seh:dispatch_exception code=(c[0-9a-f]{7})\b.*?\baddr=([0-9a-fA-F]{8,16})")
TRACE_LINE = re.compile(rb"[0-9a-f]{4,8}:(?:trace|warn|fixme|err):")
MOST_LINE_BYTES = 1 << 16
MOST_TEXTS = 200
MOST_SIGNATURE = 360
UNREPEATED = "a run that ended well does not repeat"  # the signature that its replay gives it
MOST_MEMORY_MB = 1024  # a run takes a quarter of it; one that takes more keeps what it should give back


@dataclass
class LogFacts:
    result: tuple[str, int, int, int, str] | None = None  # outcome, ms, frames, tick, detail
    edition: int | None = None
    states: set[int] = field(default_factory=set)
    waves: int = 0
    kinds: Counter[str] = field(default_factory=Counter)
    contests: dict[str, Counter[str]] = field(default_factory=dict)  # of each race and duel, ENTERED and how it ended
    stops: Counter[str] = field(default_factory=Counter)  # why the driver gave some of them up
    games: int = 0
    captured: int = 0
    deaths: int = 0
    lines: Counter[str] = field(default_factory=Counter)      # of the unported paths and the guards
    questions: Counter[str] = field(default_factory=Counter)  # "dialog 194", "box string-box"
    reached: list[str] = field(default_factory=list)          # labels of AIMS
    last_line: str = ""
    gave_up: str | None = None        # the screen that the driver found no way out of
    library_check: str | None = None
    library_type: str | None = None   # of the container that the check is about
    callers: list[str] = field(default_factory=list)  # the addresses of an abort, the innermost first
    crash: tuple[str, str] | None = None  # the code and the address of the last exception of the machine


def log_lines(file: BinaryIO) -> Iterator[str]:
    """The lines of a file that may hold anything. Of a line longer than MOST_LINE_BYTES, its start."""
    going_on = False
    while raw := file.readline(MOST_LINE_BYTES):
        if not going_on:
            yield raw.rstrip(b"\r\n").decode("utf-8", errors="replace").replace("\0", " ")
        going_on = not raw.endswith(b"\n")


def type_text(name: str) -> str:
    """A container's type as its author wrote it: without the allocator and the library's own name spaces."""
    return shortened(re.sub(r"std::(?:__)?debug::", "std::", re.sub(r", std::allocator<.*", ">", name)), 80)


class LogReader:
    """Reads one log into LogFacts, line by line."""

    def __init__(self) -> None:
        self.facts = LogFacts()
        self.aims = list(AIMS)
        self.signs = {state: sign for state, (_name, sign) in SCREENS.items() if sign}
        self.kind = "?"
        self.opponents = 0
        self.directory = ""  # where the last wave was entered
        self.has_states = False
        self.captured_before = 0
        self.shown_deaths = self.shown_captures = 0
        self.check_lines = 0  # so many more may belong to the text of a library's check

    def read(self, file: BinaryIO) -> LogFacts:
        for line in log_lines(file):
            if line.startswith("inspace: "):
                self.facts.last_line = line[9:]
                if not line.startswith(("inspace: sound ", "inspace: music ")):  # most of the lines
                    self.of_program(line)
            elif ":dispatch_exception" in line:
                if crash := CRASH.search(line):
                    self.facts.crash = (crash[1], crash[2])
            else:
                self.of_library(line)
        if not self.has_states:
            self.facts.deaths, self.facts.captured = self.shown_deaths, self.shown_captures
        return self.facts

    def of_library(self, line: str) -> None:
        if check := LIBRARY_CHECK.search(line):
            self.facts.library_check = next(filter(None, check.groups())).strip()
            self.check_lines = MOST_CHECK_LINES if check[1] else 0
        elif self.check_lines and line.strip():
            self.facts.library_check += " " + line.strip()
            self.check_lines -= 1
        else:
            self.check_lines = 0
        if self.facts.library_check and not self.facts.library_type and (kind := LIBRARY_TYPE.search(line)):
            self.facts.library_type = type_text(kind[1] or kind[2])

    def of_program(self, line: str) -> None:
        self.reached_by(line)
        if line.startswith("inspace: unimplemented: "):
            self.count_text(KEY.sub("key NN", line[24:]))
        elif line.startswith("inspace: debug run: "):
            self.of_debug_run(line)
        elif start := WAVE_START.match(line):
            self.facts.waves += 1
            self.facts.kinds[self.kind] += 1
            self.facts.games += start[1] == "1"
            self.count_contest(ENTERED)
        elif kind := WAVE_KIND.match(line):
            self.kind, self.opponents = kind[1], int(kind[2] or 0)
        elif entered := HAND_OVER.match(line):
            self.directory = entered[1]
        elif edition := EDITION.match(line):
            self.facts.edition = int(edition[1])
        self.shown_deaths += line.endswith("GAME OVER drawn")
        self.shown_captures += ", 0x55): " in line

    def of_debug_run(self, line: str) -> None:
        if state := STATE.match(line):
            before, now, captured = int(state[1]), int(state[2]), int(state[3] or 0)
            self.has_states = True
            self.facts.states |= {before, now}
            self.facts.deaths += before == WAVE and now in DEATHS
            # The game counts on over the waves. A number that is less was counted from 0 again.
            self.facts.captured += captured - self.captured_before * (captured >= self.captured_before)
            self.captured_before = captured
        elif question := QUESTION.match(line):
            self.facts.questions[shortened(f"{question[1]} {question[2]}", 60)] += 1
        elif result := RESULT.match(line):
            self.facts.result = (result[1], int(result[2]), int(result[3]), int(result[4]), result[5] or "")
        elif gave_up := GAVE_UP.match(line):
            self.facts.gave_up = gave_up[1]
        elif abort := ABORT.match(line):
            self.facts.callers = abort[1].split()
        elif over := CONTEST_OVER.match(line):
            self.count_contest(CONTEST_ENDS[over[1]])
        elif stopped := CONTEST_STOPPED.match(line):
            self.facts.stops[without_numbers(stopped[1])] += 1

    def count_contest(self, what: str) -> None:
        """Counts what the wave of the moment came to, when it is a race or a duel."""
        if self.kind == RACE:
            name = self.directory if self.directory in TEST_TRACKS else "a race in a directory"
        elif self.kind == DUEL:
            name = f"a duel against {self.opponents}"
        else:
            return
        self.facts.contests.setdefault(name, Counter())[what] += 1

    def reached_by(self, line: str) -> None:
        for state in [state for state, sign in self.signs.items() if sign in line]:
            self.facts.states.add(state)
            del self.signs[state]
        for aim in [aim for aim in self.aims if aim[1].search(line)]:
            self.facts.reached.append(aim[0])
            self.aims.remove(aim)

    def count_text(self, text: str) -> None:
        text = shortened(text, 400)
        if text not in self.facts.lines and len(self.facts.lines) >= MOST_TEXTS:
            text = "(more texts than a summary holds)"
        self.facts.lines[text] += 1


def read_log(path: Path, clean: Cleaner) -> LogFacts:
    """What a run's log says, without the machine in its texts; what an empty one would for a log that is not there."""
    try:
        with open(path, "rb") as file:
            facts = LogReader().read(file)
    except OSError:
        return LogFacts()
    clean = Cleaner(path.parent, *clean.roots, hide=clean.hide)  # a run and its replay have directories of their own
    if facts.result:
        facts.result = (*facts.result[:4], clean(facts.result[4]))
    facts.last_line = clean(facts.last_line)
    facts.library_check = clean(facts.library_check) if facts.library_check else None
    facts.lines = Counter({clean(text): count for text, count in facts.lines.items()})
    return facts


def last_tick(record: Path) -> int | None:
    """The clock at the last event of a record that may be cut off anywhere."""
    try:
        with open(record, "rb") as file:
            file.seek(max(0, os.fstat(file.fileno()).st_size - 65536))
            ticks = re.findall(rb"^@(\d{1,10}) .*\n", file.read(), re.MULTILINE)
    except OSError:
        return None
    return int(ticks[-1]) if ticks else None


# ---- how a run ended

# The outcomes of src/debug/result.cpp with their exit codes.
EXIT_CODES = {"ended": 0, "refused": 2, "check-failed": 10, "stuck": 11, "limit": 12, "bad-script": 13, "fatal": 14,
              "closed": 15, "unanswered": 16, "broken": 17}
# A process of Windows ends with the exception's code, of which Wine hands on the low byte.
CRASHES = {0: "without a result line", 3: "abort", 5: "access violation", 9: "stack buffer overrun",
           29: "illegal instruction: a trap of the checks", 116: "heap corruption", 148: "integer division by zero",
           253: "stack overflow"}


@dataclass
class End:
    """How a process of a run ended."""
    exit: int  # below 0: the signal that ended it
    wall_s: float = 0.0
    memory_mb: int | None = None  # the most it used, if that is known
    stopped: str | None = None  # why the tool stopped it: "hang", "overrun", "cut" or "log-flood"
    silent_s: float = 0.0  # so long before its end its log and its record had grown for the last time


def crash_word(code: int) -> str:
    if code < 0:
        return f"crash by signal {-code}"
    return f"crash {code} ({CRASHES[code]})" if code in CRASHES else f"crash {code}"


def outcome_of(end: End, facts: LogFacts) -> str:
    if end.stopped:
        return end.stopped
    word = facts.result[0] if facts.result else None
    known = word is not None and EXIT_CODES.get(word, end.exit) == end.exit
    return word if known and (end.exit != 0 or word == "ended") else "crash"


def signature_of(end: End, facts: LogFacts, outcome: str, place: str | None = None) -> str:
    """The same text for runs that ended the same way. `place`: where the program crashed, if that is known."""
    detail = without_line(facts.result[4]) if facts.result else ""
    if outcome == "crash":
        where = f" in {place}" if place else ""
        if facts.library_check:
            kind = f" ({facts.library_type})" if facts.library_type else ""
            return "check of the standard library: " + without_numbers(facts.library_check) + kind + where
        late = " after its end" if facts.result else ""
        return crash_word(end.exit) + late + where
    if outcome == "hang":  # the log's last line is mostly a sound or a key, and says nothing of the place
        return "hang"
    if outcome == "overrun":
        return "in play for too long after the soak's time"
    if outcome == "log-flood":
        return f"a log without end after \"{without_numbers(without_line(facts.last_line))}\""
    if outcome == "fatal":  # the same fault may be met in the loop or in the work on a message
        detail = re.sub(r"^window message 0x[0-9a-f]+: ", "", detail)
    if outcome == "broken":
        return "broken " + detail.split(":")[0]
    if outcome == "check-failed":
        # The number that was found is a run's own; the one that was asked for names the check.
        return f"no way out of {facts.gave_up}" if facts.gave_up else \
            "check failed: " + re.sub(r" is -?\d+, not ", " is N, not ", detail)
    return outcome + (f": {without_numbers(detail)}" if detail else "")


def fault_of_a_good_end(plan: RunPlan, end: End, facts: LogFacts) -> str | None:
    """The signature of a run that ended well and has a fault all the same."""
    if plan.first and WAVE not in facts.states:
        return "reached no wave"
    if end.memory_mb is not None and end.memory_mb > MOST_MEMORY_MB:
        return f"more than {MOST_MEMORY_MB} MB of memory"
    return None


# What a run from its script and the one from its record have in common, to the last number.
REPEATED = ("game_ms", "frames", "waves", "waves_by_kind", "contests", "games", "states", "captured", "deaths", "lines", "questions")


def difference(a: dict, b: dict) -> str | None:
    """Where the replay `b` of the run `a`, which ended well, is another run; nothing when it is the same."""
    if a["outcome"] != b["outcome"]:
        return f"it ended as {b['outcome']}" + (f": {b['detail']}" if b["detail"] else "")
    return next((f"{key} {b[key]}, not {a[key]}" for key in REPEATED if a[key] != b[key]), None)


def ends_the_same(a: dict, b: dict) -> bool:
    """Whether the replay `b` ended as the run `a` did, which had a fault, from their summaries."""
    if a["outcome"] != b["outcome"]:
        return False
    if a["outcome"] == "ended":
        return a["signature"] == b["signature"] and difference(a, b) is None
    if a["outcome"] in ("hang", "overrun"):
        return without_numbers(without_line(a["last_line"])) == without_numbers(without_line(b["last_line"]))
    text = "last_line" if a["outcome"] in ("crash", "log-flood") else "detail"
    numbers = ("exit",) if text == "last_line" else ("game_ms", "frames")
    return without_line(a[text]) == without_line(b[text]) and all(a[key] == b[key] for key in numbers)


def summary_of(plan: RunPlan, end: End, facts: LogFacts, record: Path, place: str | None = None) -> dict:
    """The run's line in summary.json."""
    outcome = outcome_of(end, facts)
    summary = {key: value for key, value in asdict(plan).items() if key not in ("answers", "extra_lines", "length_ms", "saves")}
    if facts.result:
        game_ms, frames, detail = facts.result[1], facts.result[2], facts.result[4]
    else:
        tick = last_tick(record)
        game_ms, frames, detail = max(0, tick - plan.tick) if tick is not None else 0, None, ""
    if outcome in ("hang", "overrun", "log-flood"):
        silence = f", {end.silent_s:.0f} of them without a line of the log" if outcome == "hang" else ""
        detail = f"stopped after {end.wall_s:.0f} s of real time{silence}"
    signature = fault_of_a_good_end(plan, end, facts) if outcome == "ended" else None
    if outcome not in ("ended", "cut"):
        signature = signature_of(end, facts, outcome, place)
    summary |= {
        "exit": end.exit, "outcome": outcome, "detail": shortened(detail, 400), "game_ms": game_ms,
        "frames": frames, "wall_s": round(end.wall_s, 1), "memory_mb": end.memory_mb, "edition": facts.edition,
        "waves": facts.waves, "waves_by_kind": dict(facts.kinds),
        "contests": {name: dict(counts) for name, counts in facts.contests.items()},
        "stops": dict(facts.stops), "games": facts.games, "states": sorted(facts.states),
        "captured": facts.captured, "deaths": facts.deaths, "gave_up": facts.gave_up,
        "lines": dict(facts.lines), "questions": dict(facts.questions), "reached": facts.reached,
        "last_line": shortened(facts.last_line),
        "signature": shortened(signature, MOST_SIGNATURE) if signature else None,
        "repeats": None}
    return summary


# ---- one log by itself

def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    path = Path(sys.argv[1])
    if not path.is_file():
        print(f"soak_log.py: there is no log {path.name}", file=sys.stderr)
        return 2
    facts = vars(read_log(path, Cleaner()))
    print(json.dumps(facts | {"states": sorted(facts["states"])}, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
