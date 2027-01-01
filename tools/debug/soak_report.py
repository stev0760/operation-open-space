"""The report of a soak (tools/debug/soak.py), written from its summary.json alone."""
from __future__ import annotations

import re
import textwrap
from collections import Counter
from collections.abc import Iterable
from dataclasses import dataclass, field
from pathlib import Path

from soak_files import Fault, RunList
from soak_log import (AIMS, CONTEST_ENDS, ENTERED, KINDS, SCREENS, UNPORTED_SCREENS, shortened_before_address,
                      without_numbers)
from soak_plan import FIRST_ROUND_MS

ROOT = Path(__file__).resolve().parents[2]


# ---- the replays

def findings_of(runs: Iterable[dict]) -> dict[int, dict]:
    """The replays by the run that they played."""
    return {run["run"]: run for run in runs if "replay" in run}


def with_finding(run: dict, findings: dict[int, dict]) -> dict:
    """A run with what its replay found: whether it ends the same, for a crash its place, and for a run that ended well
    and does not play the same again, the failure that this is."""
    again = findings.get(run["run"])
    if again is None or "replay" in run:
        return run
    if run["signature"] is None and not again["repeats"]:
        run = run | {"kept": again["kept"], "detail": again["difference"]}
    named_by_replay = run["signature"] is None or (again["repeats"] and run["outcome"] == "crash")
    return run | {"repeats": again["repeats"], "again": again["replay"],
                  "signature": again["signature"] if named_by_replay else run["signature"]}


# ---- the report

EDITIONS = ((0, "Limited edition"), (1, "Trial"), (2, "35-day edition"), (-1, "Full game"))  # src/shell/edition.h
MOST_ROWS = 50  # of a table: the rare paths at its end are the ones a reader has not met


def guard_texts() -> set[str]:
    """The texts that the ADR 0016 guards log: the first literal of each call of a guard in src/. The program logs them
    as it logs an unported path."""
    literal = r'"(?:[^"\\\n]|\\.)*"'
    wrapper = re.compile(r"\b(\w+)\([^()]*const char ?\* ?(?:what|text)\b[^()]*\)\s*(?:const\s*)?\{[^{}]*?guard_todo")
    sources = [path.read_text(encoding="utf-8", errors="replace")
               for pattern in ("*.cpp", "*.h") for path in sorted((ROOT / "src").rglob(pattern))]
    names = {"guard_todo", "guard_todo_site"}.union(*(wrapper.findall(text) for text in sources))
    call = re.compile(rf"\b(?:{'|'.join(sorted(names))})\(([^;\"]*?)({literal}(?:\s*{literal})*)")
    # Not the routines of a host's base class: what they stand for was not linked, and that is all their text says.
    unlinked = re.compile(r"\b\w*Host::\w+\([^()]*\)\s*(?:const\s*)?\{[^{}]*\}")
    texts = set()
    for source in sources:
        for _before, literals in call.findall(unlinked.sub("", source)):
            joined = "".join(part[1:-1] for part in re.findall(literal, literals))
            texts.add(re.sub(r"\\(.)", r"\1", joined))
    return texts


def is_guard(line: str, guards: set[str]) -> bool:
    """Whether a counted text, "TEXT (ADDRESS)", is a guard's and not an unported path's."""
    text = line.rpartition(" (")[0]
    decided = "ADR 0016" in text or "[DESIGN ADR " in text  # that of the saved games has some too
    return not re.search(r"\bM\d\d?\b", text) and (decided or text in guards)


@dataclass
class Totals:
    """What the report adds up over the runs, one after the other."""
    sums: Counter[str] = field(default_factory=Counter)   # of the numbers of SUMMED
    ends: Counter[str] = field(default_factory=Counter)   # the runs by outcome
    kinds: Counter[str] = field(default_factory=Counter)  # the waves by kind
    contests: dict[str, Counter[str]] = field(default_factory=dict)  # of each race and duel, how often it came to what
    stops: Counter[str] = field(default_factory=Counter)  # why some were given up
    states: Counter[int] = field(default_factory=Counter)
    drivers: Counter[str] = field(default_factory=Counter)
    lines: Counter[str] = field(default_factory=Counter)  # the runs that logged each
    editions: set[int] = field(default_factory=set)
    reached: set[str] = field(default_factory=set)
    failures: dict[str, list[dict]] = field(default_factory=dict)
    memory: dict[tuple[str, bool], list[int]] = field(default_factory=dict)  # by program, and of the first round or not
    repeated: int = 0  # the runs that ended well and played the same again from their records

    SUMMED = ("first", "game_ms", "waves", "games", "deaths", "captured")

    def add(self, run: dict) -> None:
        self.sums.update({key: run[key] for key in self.SUMMED})
        self.ends[run["outcome"]] += 1
        self.kinds.update(run["waves_by_kind"])
        for name, counts in run["contests"].items():
            self.contests.setdefault(name, Counter()).update(counts)
        self.stops.update(run["stops"])
        self.states.update(run["states"])
        self.drivers[run["driver"]] += 1
        self.lines.update(run["lines"].keys())
        self.editions.update({run["edition"]} - {None})
        self.reached.update(run["reached"])
        if run["signature"]:
            self.failures.setdefault(run["signature"], []).append(run)
        elif run["repeats"]:
            self.repeated += 1
        if run["outcome"] == "ended" and run["memory_mb"] is not None:
            memory = [*self.memory.get((run["preset"], run["first"]), []), run["memory_mb"]]
            self.memory[run["preset"], run["first"]] = [min(memory), max(memory)]


def counted(number: int, one: str) -> str:
    return f"{number:,} {one}{'s' * (number != 1)}"


def duration(seconds: float) -> str:
    minutes = round(seconds / 60)
    if minutes < 2:
        return f"{seconds:.0f} s"
    return f"{minutes} min" if minutes < 60 else f"{minutes // 60} h {minutes % 60} min"


def wrapped(text: str) -> str:
    return textwrap.fill(text, 116, break_long_words=False, break_on_hyphens=False)


def headline(head: dict, totals: Totals) -> str:
    name, ended = head["name"], head.get("closed") or "the tool did not write its end"
    if not totals.ends:
        return f"# Soak {name}: did not play: {ended}"
    if head.get("broken_off"):
        return f"# Soak {name}: broken off: {ended}"
    if not totals.failures:
        return f"# Soak {name}: no failure"
    line = f"# Soak {name}: {counted(len(totals.failures), 'kind')} of failure"
    runs, most = totals.ends.total(), max(map(len, totals.failures.values()))
    if most * 3 > runs:
        line += f"; {most} of {counted(runs, 'run')} ended at one of them, which hides what lies behind it"
    return line


def opening(head: dict, totals: Totals) -> list[str]:
    sums, runs, well, cut = totals.sums, totals.ends.total(), totals.ends["ended"], totals.ends["cut"]
    wall = head.get("wall_s")  # a tool that was killed has not written it
    time_taken = f" in {duration(wall)} ({sums['game_ms'] / 1000 / wall:.0f} times real time)" if wall else ""
    names = [name for edition, name in EDITIONS if edition in totals.editions]
    drivers = ", ".join(f"{count:,} by {name}" for name, count in totals.drivers.most_common())
    lines = [
        f"{counted(runs, 'run')}, {sums['game_ms'] / 3_600_000:,.1f} hours of game time{time_taken}. "
        f"{well:,} ended well, {runs - well - cut:,} did not"
        + (f", {cut:,} cut off by the tool." if cut else "."),
        f"{' and '.join(names) or 'No run said which edition it plays'}. {counted(sums['waves'], 'wave')} begun in "
        f"{counted(sums['games'], 'game')}, {counted(sums['captured'], 'icon')} captured; "
        f"{counted(sums['deaths'], 'wave')} ended in the player's death.",
        f"Started {head['started']} with seed {head['settings']['seed']}. Runs by driver: {drivers or 'none'}. "
        f"The first round had {counted(sums['first'], 'short run')}."
        + (f" {counted(totals.repeated, 'run')} that ended well played the same again." if totals.repeated else ""),
        f"Ended: {head.get('closed') or 'the tool did not write its end'}."]
    if head.get("server_deaths"):
        lines.append(f"Wine's server died {counted(head['server_deaths'], 'time')} and cut off the runs of the moment.")
    for program in head["programs"]:
        lacks = " It does not check the invariants." if "invariants" in program["lacks"] else ""
        lines.append(f"Program {program['name']}, built {program['built']}.{lacks}")
    return lines


def failure_lines(name: str, failures: dict[str, list[dict]]) -> list[str]:
    lines = []
    ordered = sorted(failures.items(), key=lambda item: -len(item[1]))
    for number, (signature, runs) in enumerate(ordered[:MOST_ROWS], 1):
        tried = [run["repeats"] for run in runs if run["repeats"] is not None]
        repeats = f"{sum(tried)} of {len(tried)} played again ended the same" if tried else "not played again"
        shown = next((run for run in runs if run["repeats"]), runs[0])
        lines.append(f"{number}. **{signature}** ({counted(len(runs), 'run')}, {repeats})")
        detail = f"{shown['detail']}, " if shown["detail"] and shown["detail"] not in signature else ""
        lines.append(textwrap.indent(wrapped(
            f"Run {shown['run']}: {detail}after {shown['game_ms'] / 1000:,.0f} s of game time, tree {shown['tree']}, "
            f"build {shown['preset']}, driver {shown['driver']}."), "   "))
        lines.append(f"   `tools/debug/soak.py --replay {name} {shown['run']}`")
        if shown.get("kept"):
            lines.append(f"   Beside this report: {shown['kept']}/" + (f", its replay {shown['again']}/" if shown.get("again") else ""))
        if shown["outcome"] == "hang":  # they are one kind: the logs' last lines tell whether it is one fault
            last_lines = Counter(without_numbers(run["last_line"]) for run in runs)
            lines.append("   The last lines of their logs:")
            lines += [f"   - {text} ({counted(count, 'run')})" for text, count in last_lines.most_common(5)]
        if len(runs) > 1:
            others = ", ".join(map(str, sorted(run["run"] for run in runs)[:20])) + ", ..." * (len(runs) > 20)
            lines.append(textwrap.indent(wrapped(f"All: {others}"), "   "))
    if len(ordered) > MOST_ROWS:
        lines.append(f"And {len(ordered) - MOST_ROWS} more kinds, in summary.json.")
    return lines


def table_lines(rows: Counter[str]) -> list[str]:
    if not rows:
        return ["None."]
    ordered = sorted(rows.items(), key=lambda item: (-item[1], item[0]))
    lines = ["```", "runs  what", *(f"{count:4}  {shortened_before_address(text, 108)}" for text, count in ordered[:MOST_ROWS]), "```"]
    if len(ordered) > MOST_ROWS:
        lines.append(f"And {len(ordered) - MOST_ROWS} more, in summary.json.")
    return lines


def contest_lines(contests: dict[str, Counter[str]], stops: Counter[str]) -> list[str]:
    """The races and duels, by kind. How one ended is known from the drivers that play them to an end."""
    if not contests:
        return ["None."]
    why = [f"- {text} ({counted(count, 'time')})" for text, count in stops.most_common()]
    columns = [ENTERED, *dict.fromkeys(CONTEST_ENDS.values())]
    rows = [f"{'  '.join(f'{counts[column]:{len(column)}}' for column in columns)}  {name}"
            for name, counts in sorted(contests.items())]
    return ["```", "  ".join([*columns, "what"]), *rows, "```", *(["", "Given up because:", "", *why] if why else [])]


def coverage_lines(totals: Totals) -> list[str]:
    reached = [f"{SCREENS[state][0]} {totals.states[state]:,}" for state in SCREENS if totals.states[state]]
    missing = [name + " (unported)" * (state in UNPORTED_SCREENS) for state, (name, _sign) in SCREENS.items()
               if not totals.states[state]]
    lines = ["Screens, with the runs that reached them: " + (", ".join(reached) or "none") + "."]
    if missing:
        lines.append("Never: " + ", ".join(missing) + ".")
    kinds = ", ".join(f"{count:,} {KINDS.get(kind, f'of kind {kind}')}" for kind, count in sorted(totals.kinds.items()))
    lines.append(f"Waves: {kinds or 'none'}.")
    full_game = any(edition != 0 for edition in totals.editions)
    aimed = [label for label, _pattern, full in AIMS if label not in totals.reached and (full_game or not full)]
    lines.append("Not reached though aimed at: " + (", ".join(aimed) or "nothing") + ".")
    if not full_game:
        lines.append("Only the full game has: " + ", ".join(label for label, _pattern, full in AIMS if full) + ".")
    return lines


def memory_lines(head: dict, totals: Totals) -> list[str]:
    lines = []
    for (preset, first), (least, most) in sorted(totals.memory.items()):
        what = f"of the first round, {duration(FIRST_ROUND_MS / 1000)} long" if first else "after the first round"
        lines.append(f"Peak memory of {preset}, runs {what}: {least} to {most} MB.")
    if head.get("free_gb") is not None:
        lines.append(f"Disk: {head['free_gb']} GB free at the end.")
    return lines or ["Nothing was measured."]


def report_text(head: dict, runs: Iterable[dict], findings: dict[int, dict], guards: set[str]) -> str:
    totals = Totals()
    for run in runs:
        if "replay" not in run:
            totals.add(with_finding(run, findings))
    unported = Counter({text: count for text, count in totals.lines.items() if not is_guard(text, guards)})
    fired = totals.lines - unported
    first, second, *others = opening(head, totals)
    parts = [[headline(head, totals)], [wrapped(f"{first} {second}"), "", *map(wrapped, others)]]
    if totals.failures:
        parts.append(["## Failures", "", *failure_lines(head["name"], totals.failures)])
    parts += [["## Unported paths the game reached", "", *table_lines(unported)],
              ["## Guards that fired", "", "The original reads or writes outside its data here (ADR 0016).", "",
               *table_lines(fired)],
              ["## Races and duels", "",
               wrapped("Left: by the gate or the exit box before the finish. Given up: the driver's time for it was "
                       "over. The random keys do not tell how theirs ended."), "", *contest_lines(totals.contests, totals.stops)],
              ["## Coverage", "", *map(wrapped, coverage_lines(totals))],
              ["## Speed and memory", "", *memory_lines(head, totals)]]
    return "\n\n".join("\n".join(part) for part in parts) + "\n"


def write_report(root: Path) -> None:
    """report.md of the soak in `root`, from its summary.json alone."""
    path = root / "summary.json"
    head, runs = RunList.read(path)
    try:
        text = report_text(head, runs, findings_of(RunList.read(path)[1]), guard_texts())
    except (KeyError, TypeError, ValueError, AttributeError) as error:
        raise Fault(f"{root.name}/summary.json is not of this version: {error!r}") from error
    (root / "report.md").write_text(text, encoding="utf-8")
