#!/usr/bin/env python3
"""Play the port by itself for hours and report what went wrong (ADR 0018; docs/debug-mode.md, "The soak").

    tools/debug/soak.py NAME [--hours H | --until HH:MM | --runs N] [--jobs K] [--game-hours G]
                        [--presets LIST | --program PATH] [--trees LIST] [--seed S] [--keys PERCENT]
                        [--races PERCENT] [--duels PERCENT] [--scripts LIST] [--checks FILE]
                        [--silence SECONDS] [--timeout SECONDS] [--floor GB] [--game DIR [--registration FILE]]
                        [--prefix NAME] [--work DIR]
    tools/debug/soak.py --replay NAME RUN      play one kept run again and say whether it ends the same
    tools/debug/soak.py --report NAME          write the report again from summary.json

A soak is many debug runs side by side. Each plays G hours of game time with a driver (src/debug/), over one of the
trees of make_trees.py, with a date, a screen, INI keys, saved games and answers drawn from the soak's seed
(soak_plan.py): the same seed plans the same runs. A run that ends well leaves its summary and nothing else; one in
fifty of them is played again from its record first, and must be the same run. One that does not end well is kept,
played once more from its record, and reported under its signature, which is the same for runs that ended the same way
(soak_log.py).

It begins with a short run per program and tree, and with the scripts of tests/debug that --scripts names. If one of
them is refused or reaches no wave the set-up is wrong, and the soak ends there. Ctrl+C stops the runs and writes the report of what has ended.

    work/soak/NAME/plan.json        the seed, the settings and every run as it was planned
    work/soak/NAME/bin/             the programs as they were at the start; a build may go on beside the soak
    work/soak/NAME/run-0007/        while it runs, and kept when it did not end well: script.txt, INSPACE.INI,
                                    start/ with the INI and the saved games as they were, record.txt, run.log (its
                                    last 2 MB)
    work/soak/NAME/again-0007/      the same run played from its record
    work/soak/NAME/summary.json     one line per run, written when it has ended
    work/soak/NAME/report.md        written at the end (soak_report.py)

A registered copy is one by its INSPACE.EXE and by three values of the INI (ADR 0008). --registration names an INI under
work/ that has them in its section [Registration]. Every run gets the section while it runs; nothing that the soak keeps
or writes has a value of it or the name of the copy's owner (soak_registration.py).

A Windows program runs under Wine in the prefix work/wine/PREFIX, which the soak has for itself while it runs; any
other program is started as it is (soak_programs.py). A soak removes only what it made under work/soak/NAME, and stops
only the processes it started.

Exit code: 0 every run ended well, 1 some did not (with --replay: it ended another way), 2 the soak could not run or
its first round failed, 130 it was stopped by Ctrl+C.
"""
from __future__ import annotations

import argparse
import hashlib
import re
import shutil
import signal
import subprocess
import sys
import time
from collections import Counter
from collections.abc import Iterable
from contextlib import nullcontext
from dataclasses import asdict, dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))  # python -I leaves the script's own directory out
from soak_files import GAME_LINK, REGISTRATION_LINK, Fault, RunList, SoakDirectory, trim_log  # noqa: E402
from soak_log import (UNREPEATED, WAVE, Cleaner, End, difference, ends_the_same, outcome_of, read_log,  # noqa: E402
                      summary_of)
from soak_plan import (RunPlan, Settings, drivers_of, first_round, ini_text, plan_run, script_file)  # noqa: E402
from soak_programs import (POLL_S, ROOT, Job, Player, Prefix, Program, cached_value, place_of,  # noqa: E402
                           place_of_abort, stop_jobs)
from soak_registration import NONE, Registration, read_registration  # noqa: E402
from soak_report import findings_of, with_finding, write_report  # noqa: E402

PLAIN_NAME = re.compile(r"[A-Za-z0-9_][A-Za-z0-9._-]*")

GRACE_S = 1800              # a run that writes on may go on so long after the soak's time
KEPT_LOG_BYTES = 2_000_000
KEPT_WHOLE = 10             # runs of one signature that keep so much of the log; the others keep the last lines
SHORT_LOG_BYTES = 100_000
REPLAYS_PER_SIGNATURE = 3
CRASH_REPLAYS = 20          # a crash has its place, and so its signature, from its replay alone
REPEAT_ONE_IN = 50          # so many of the runs that end well are played again, and all of the first round
NO_STARTS = ("refused", "bad-script", "crash")  # the ends of a run that did not play, if it reached no wave
ROW_OF_NO_STARTS = 5        # so many runs in a row that did not play: the set-up or Wine is broken
MOST_SERVER_DEATHS = 5
REGISTERED = -1             # the edition that the log says of a registered copy (src/shell/edition.h)
PROBE_S = 120               # real time for a script that ends at once, with Wine's start in it
NEWS_EVERY_S = 300


# ---- what a program knows

# What a program of an older build may not know: the word, and a line of a script that has it.
PROBES = (("invariants", "set invariants on"), ("trial-day", "set trial-day 3"), ("any", "+0 answer dialog 378 always with any 101 1; press 1"))


class Interrupt:
    """Ctrl+C, and the two other signals that ask a program to end. The handler only notes them, so that they come
    neither between two steps nor to the runs, which have sessions of their own."""

    def __enter__(self) -> Interrupt:
        self.asked = False
        self.before = {number: signal.signal(number, self.note)
                       for number in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP)}
        return self

    def note(self, *_: object) -> None:
        self.asked = True

    def __exit__(self, *_: object) -> None:
        for number, handler in self.before.items():
            signal.signal(number, handler)


def play_probe(player: Player, program: Program, lines: Iterable[str], clean: Cleaner,
               interrupt: Interrupt) -> tuple[str, str]:
    """Plays a script that ends at once. How it ended, and the detail."""
    directory = player.where.make(f"probe-{program.name}")
    (directory / "INSPACE.INI").write_text(ini_text({}), encoding="ascii")
    (directory / "script.txt").write_text("\n".join(["open-space script 1", *lines, "+0 end", ""]), encoding="ascii")
    job = player.start(program, directory)
    while not job.ended() and time.monotonic() - job.began < PROBE_S and not interrupt.asked:
        time.sleep(POLL_S)
    stop_jobs([job], "hang")
    end, facts = job.collect(), read_log(directory / "run.log", clean)
    player.where.remove(directory)
    return outcome_of(end, facts), facts.result[4] if facts.result else facts.last_line


def probe(player: Player, program: Program, drivers: Iterable[str], clean: Cleaner, interrupt: Interrupt) -> None:
    """Asks a program for the words that the runs use, and fills `program.lacks`."""
    asked = [*PROBES, *((driver, f"+0 driver {driver} 1") for driver in drivers)]
    while not interrupt.asked:
        outcome, detail = play_probe(player, program, [line for _word, line in asked], clean, interrupt)
        if outcome == "ended" or interrupt.asked:
            return
        at = re.match(r"line (\d+): ", detail)  # the first of `asked` stands in line 2
        unknown = int(at[1]) - 2 if outcome == "bad-script" and at else -1
        if not 0 <= unknown < len(asked):
            raise Fault(f"the program {program.name} does not start: {outcome}: {detail}")
        word, _line = asked.pop(unknown)
        if word in drivers:
            raise Fault(f"the program {program.name} has no driver {word}"
                        + {"keys": "", "races": ": --races 0 leaves it out", "duels": ": --duels 0 leaves it out"}.get(
                            word, ": --keys 100 plays with the random keys alone"))
        program.lacks.append(word)


# ---- the soak

@dataclass
class Limits:
    jobs: int
    silence_s: float
    timeout_s: float
    floor_bytes: float
    runs: int | None = None        # after the first round
    deadline: float | None = None  # time.time() at which the soak's time is over


class Soak:
    def __init__(self, settings: Settings, limits: Limits, player: Player, programs: list[Program], clean: Cleaner,
                 head: dict, interrupt: Interrupt):
        self.settings = settings
        self.limits = limits
        self.player = player
        self.programs = {program.name: program for program in programs}
        self.clean = clean
        self.head = head
        self.where = player.where
        self.planned = RunList(self.where.root / "plan.json", head)
        self.summaries = RunList(self.where.root / "summary.json", head)
        self.began = time.monotonic()
        self.running: list[Job] = []
        self.waiting: list[tuple[RunPlan, dict]] = []  # the replays to come, with the summaries of their runs
        self.next_run = 1
        self.first_round = first_round(settings)
        self.first_round_open = set(range(1, self.first_round + 1))
        self.closed: str | None = None    # why no run starts any more
        self.broken_off = False           # closed by a fault of the set-up
        self.interrupt = interrupt
        self.wall_and_game = {program.name: [0.0, 0.0] for program in programs}
        self.signatures: Counter[str] = Counter()  # the runs of each
        self.replays: Counter[str] = Counter()     # the replays started for each
        self.no_starts = 0
        self.server_deaths = 0
        self.ended = self.failed = 0
        self.game_ms = 0
        self.next_news = time.monotonic() + NEWS_EVERY_S

    @staticmethod
    def say(text: str) -> None:
        try:
            print(f"{time.strftime('%H:%M:%S')} {text}", flush=True)
        except OSError:
            pass  # Ignored: the terminal has gone. The soak goes on, and its report says the same.

    # ---- what starts

    def close(self, why: str, broken_off: bool = False) -> None:
        if self.closed is None:
            self.closed = why
            self.broken_off = broken_off
            self.say(f"no more runs: {why}")

    def expected_s(self, preset: str) -> float:
        """How long a run of this program takes, by the ones so far."""
        wall, game = self.wall_and_game[preset]
        return wall / game * self.settings.game_hours * 3_600_000 if game else 0.0

    def time_is_over(self, seconds: float) -> bool:
        return self.limits.deadline is not None and time.time() + seconds > self.limits.deadline

    def start_next(self) -> bool:
        """Starts a run if one may start now."""
        if len(self.running) >= self.limits.jobs or self.interrupt.asked:
            return False
        free = shutil.disk_usage(self.where.root).free
        if free < self.limits.floor_bytes and (self.closed is None or self.waiting):
            floor = self.limits.floor_bytes / 1e9
            self.close(f"the disk has {free / 1e9:.0f} GB free, less than the floor of {floor:.0f} GB")
            self.drop_waiting()
        if self.waiting:
            plan, summary = self.waiting.pop(0)
            # A replay may use the time that a run has to end after the soak's.
            if not self.time_is_over(summary["wall_s"] - GRACE_S):
                self.running.append(self.player.play_again(self.programs[plan.preset], plan, summary))
            elif summary["signature"] is None:
                self.where.remove(self.where.root / f"run-{plan.run:04}")
            return True
        if self.closed is not None:
            return False
        if self.next_run > self.first_round:
            if self.first_round_open:
                return False
            if self.limits.runs is not None and self.next_run > self.first_round + self.limits.runs:
                self.close("all runs are done")
                return False
        plan = plan_run(self.settings, self.next_run)
        if self.time_is_over(0 if plan.first else self.expected_s(plan.preset)):
            self.close("the time is over")
            return False
        self.next_run += 1
        self.planned.add(asdict(plan))
        self.running.append(self.player.play(self.programs[plan.preset], plan))
        return True

    # ---- what ends

    def watch(self) -> None:
        """Stops the runs that take too long or write too much, and the ones that have lost Wine's server."""
        prefix = self.player.prefix
        if prefix and prefix.server_died():
            self.server_deaths += 1
            self.say("Wine's server died, and the runs of the moment with it")
            stop_jobs(self.running, "cut")
            for job in self.running:
                job.stopped = "cut"  # the ones too that ended with the server
            prefix.serve_again()
            if self.server_deaths == MOST_SERVER_DEATHS:
                self.close(f"Wine's server died {self.server_deaths} times", broken_off=True)
        for job in self.running:
            job.watch()
        now = time.monotonic()
        stop_jobs([job for job in self.running if job.log_is_full()], "log-flood")
        stop_jobs([job for job in self.running if job.silent_s() > self.limits.silence_s
                   or now - job.began > self.limits.timeout_s], "hang")
        if self.limits.deadline is not None and time.time() > self.limits.deadline + GRACE_S:
            self.close("the time is over")
            self.drop_waiting()
            stop_jobs([job for job in self.running if job.replay_of is None], "overrun")
            stop_jobs([job for job in self.running if job.replay_of is not None], "cut")
        free = shutil.disk_usage(self.where.root).free
        if self.running and free < self.limits.floor_bytes / 2:
            self.close(f"the runs in play have used the disk up to {free / 1e9:.0f} GB, half of the floor")
            self.drop_waiting()
            stop_jobs(self.running, "cut")

    def drop_waiting(self) -> None:
        """No replay starts any more. What was kept of a run that ended well goes."""
        for plan, summary in self.waiting:
            if summary["signature"] is None:
                self.where.remove(self.where.root / f"run-{plan.run:04}")
        self.waiting.clear()

    def take_ended(self) -> bool:
        """Takes the runs that have ended. Whether there was one."""
        ended = [job for job in self.running if job.ended()]
        for job in ended:
            self.running.remove(job)
            end = job.collect()
            if job.replay_of is not None:
                self.take_replay(job, end, job.replay_of)
            else:
                self.take_run(job, end)
        return bool(ended)

    def take_run(self, job: Job, end: End) -> None:
        plan = job.plan
        summary = summary_of(plan, end, read_log(job.directory / "run.log", self.clean), job.directory / "record.txt")
        self.ended += 1
        self.game_ms += summary["game_ms"]
        if summary["outcome"] == "ended":
            wall_and_game = self.wall_and_game[plan.preset]
            wall_and_game[0] += end.wall_s
            wall_and_game[1] += summary["game_ms"]
        signature = summary["signature"]
        if signature is not None:
            self.keep(job, summary, signature)
        else:
            self.summaries.add(summary)
            if summary["outcome"] == "ended" and (plan.first or plan.run % REPEAT_ONE_IN == 0):
                self.waiting.append((plan, summary))
            else:
                self.where.remove(job.directory)
        no_start = summary["outcome"] in NO_STARTS and WAVE not in summary["states"]
        self.no_starts = self.no_starts + 1 if no_start else 0
        if self.no_starts >= ROW_OF_NO_STARTS:
            self.close(f"{self.no_starts} runs in a row did not play; the last: {signature}", broken_off=True)
            self.drop_waiting()
        if plan.first:
            self.take_first_round(plan, summary)

    def trim(self, log: Path, most: int) -> None:
        trim_log(log, most, self.player.registration.of_bytes)

    def keep(self, job: Job, summary: dict, signature: str) -> None:
        self.failed += 1
        self.signatures[signature] += 1
        whole = self.signatures[signature] <= KEPT_WHOLE
        self.trim(job.directory / "run.log", KEPT_LOG_BYTES if whole else SHORT_LOG_BYTES)
        summary["kept"] = job.directory.name
        self.summaries.add(summary)
        self.say(f"run {job.plan.run} ({job.plan.preset}, tree {job.plan.tree}): {signature}")
        most = CRASH_REPLAYS if summary["outcome"] == "crash" else REPLAYS_PER_SIGNATURE
        if self.replays[signature] < most:
            self.replays[signature] += 1
            self.waiting.append((job.plan, summary))

    def take_first_round(self, plan: RunPlan, summary: dict) -> None:
        self.first_round_open.discard(plan.run)
        why = "it ended well" if summary["outcome"] == "ended" else summary["signature"]
        fault = f"reached no wave: {why}"
        if self.player.registration.section and summary["edition"] not in (None, REGISTERED):
            fault = "did not play the registered edition: the copy and the section [Registration] do not fit"
        elif summary["outcome"] == "cut" or WAVE in summary["states"]:
            return
        self.close(f"the first round, run {plan.run} ({plan.preset}, tree {plan.tree}) {fault}", broken_off=True)
        self.drop_waiting()
        stop_jobs(self.running, "cut")

    def take_replay(self, job: Job, end: End, summary: dict) -> None:
        first, good = self.where.root / f"run-{job.plan.run:04}", summary["signature"] is None
        if end.stopped == "cut":
            self.where.remove(job.directory)
            if good:
                self.where.remove(first)
            return
        again = replay_summary(job, end, summary, self.programs[job.plan.preset], self.clean)
        if good and again["repeats"]:
            self.summaries.add(again)
            self.where.remove(job.directory)
            self.where.remove(first)
            return
        if good:
            again |= {"kept": first.name, "signature": UNREPEATED}
            self.failed += 1
            self.trim(first / "run.log", KEPT_LOG_BYTES)
        self.trim(job.directory / "run.log", KEPT_LOG_BYTES)
        self.summaries.add(again)
        now = "the same end" if again["repeats"] else f"another run, {again['difference']}" if good \
            else f"another end, {again['signature'] or again['outcome']}"
        self.say(f"run {job.plan.run} again: {now}")

    # ---- the whole of it

    def play(self) -> None:
        """Plays until the runs, the time or the disk are over, or until Ctrl+C."""
        while True:
            while self.start_next():
                pass
            if self.interrupt.asked:
                self.close("stopped by Ctrl+C")
                self.drop_waiting()
                stop_jobs(self.running, "cut")
            if not self.running and self.closed is not None and not self.waiting:
                return
            self.watch()
            if not self.take_ended():
                time.sleep(POLL_S)
            if time.monotonic() > self.next_news:
                self.next_news += NEWS_EVERY_S
                self.say(self.news())

    def news(self) -> str:
        free = shutil.disk_usage(self.where.root).free
        return (f"{self.ended} runs, {self.failed} of them failed, {self.game_ms / 3_600_000:.0f} hours of game time; "
                f"{len(self.running)} running, {free / 1e9:.0f} GB free")

    def finish(self) -> int:
        """Writes the summary's head and the replays' findings, and the report. The program's exit code."""
        free = shutil.disk_usage(self.where.root).free
        self.head |= {"wall_s": round(time.monotonic() - self.began, 1), "closed": self.closed,
                      "broken_off": self.broken_off, "server_deaths": self.server_deaths, "free_gb": round(free / 1e9)}
        path = self.where.root / "summary.json"
        findings = findings_of(RunList.read(path)[1])
        self.summaries.finish(self.head, (with_finding(run, findings) for run in RunList.read(path)[1]))
        if not self.failed:  # there is nothing to play again
            self.where.remove(self.where.root / "bin")
            self.where.unlink_game()
        write_report(self.where.root)
        self.say(f"{self.news()}; the report: {self.where.root.name}/report.md")
        if self.interrupt.asked:
            return 130
        return 2 if self.broken_off or not self.ended else 1 if self.failed else 0


def replay_summary(job: Job, end: End, summary: dict, program: Program, clean: Cleaner) -> dict:
    """The line of a replay in summary.json: how it ended and whether that is how the run `summary` ended. The replay of
    a run that ended well tells in what the two differ, if they do."""
    facts = read_log(job.directory / "run.log", clean)
    place = None
    if facts.callers:
        place = place_of_abort(program, facts.callers)
    elif facts.crash:
        place = place_of(program, facts.crash[1]) or f"a library, address 0x{facts.crash[1].lower().lstrip('0')}"
    again = summary_of(job.plan, end, facts, job.directory / "record.txt", place)
    keys = ("run", "exit", "outcome", "detail", "game_ms", "frames", "signature", "last_line")
    line = {key: again[key] for key in keys} | {"replay": job.directory.name}
    if summary["signature"] not in (None, UNREPEATED):
        return line | {"repeats": ends_the_same(summary, again)}
    other = difference(summary, again)
    return line | {"repeats": other is None, "difference": other}


# ---- the command line

def names_of(text: str) -> list[str]:
    names = [name for name in text.split(",") if name]
    if not names or len(set(names)) != len(names) or not all(PLAIN_NAME.fullmatch(name) for name in names):
        raise argparse.ArgumentTypeError(f"not a list of plain names: {text}")
    return names


def number_in(low: float, high: float, kind: type = float):
    def read(text: str) -> float:
        value = kind(text)
        if not low <= value <= high:
            raise argparse.ArgumentTypeError(f"not from {low} to {high}: {text}")
        return value
    read.__name__ = "number"
    return read


def next_time(text: str) -> float:
    """The next moment at which the clock shows HH:MM."""
    try:
        wanted = time.strptime(text, "%H:%M")
    except ValueError:
        raise argparse.ArgumentTypeError(f"not a time of day such as 06:30: {text}") from None
    now = time.localtime()
    day = [now.tm_year, now.tm_mon, now.tm_mday, wanted.tm_hour, wanted.tm_min, 0, 0, 0, -1]
    today = time.mktime(tuple(day))
    day[2] += 1  # the clock may change in the night, so this is not a day's seconds later
    return today if today > time.time() else time.mktime(tuple(day))


def read_command_line(argv: list[str] | None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        prog="soak.py", description="Play the port by itself for hours and report what went wrong.",
        epilog="Exit code: 0 every run ended well, 1 some did not, 2 the soak could not run, 130 Ctrl+C.")
    parser.add_argument("name", nargs="?", metavar="NAME", help="the soak's directory is work/soak/NAME")
    parser.add_argument("--replay", nargs=2, metavar=("NAME", "RUN"), help="play a kept run again")
    parser.add_argument("--report", metavar="NAME", help="write the report again")
    length = parser.add_mutually_exclusive_group()
    length.add_argument("--hours", type=number_in(0.001, 1000), default=1.0, help="how long it runs (default 1)")
    length.add_argument("--until", type=next_time, metavar="HH:MM", help="it runs until then")
    length.add_argument("--runs", type=number_in(0, 1_000_000, int), help="so many runs after the first round")
    parser.add_argument("--jobs", type=number_in(1, 256, int), default=8, help="runs side by side (default 8)")
    parser.add_argument("--game-hours", type=number_in(0.01, 500), default=2.0, help="game time of a run (default 2)")
    parser.add_argument("--presets", type=names_of, default=["mingw-x64-san"], metavar="LIST",
                        help="the builds that play, with commas between (default mingw-x64-san)")
    parser.add_argument("--program", type=Path, action="append", metavar="PATH",
                        help="this program plays, not a build's; may be repeated")
    parser.add_argument("--trees", type=names_of, metavar="LIST", help="of work/soak-trees (default all)")
    parser.add_argument("--seed", type=number_in(0, 2**63, int), help="of the runs' plans (default from the clock)")
    parser.add_argument("--keys", type=number_in(0, 100), default=15.0, metavar="PERCENT",
                        help="so many of the runs have the driver of random keys (default 15)")
    parser.add_argument("--races", type=number_in(0, 100), default=10.0, metavar="PERCENT",
                        help="of the others, so many look for races (default 10)")
    parser.add_argument("--duels", type=number_in(0, 100), default=10.0, metavar="PERCENT",
                        help="and so many for duels (default 10)")
    parser.add_argument("--scripts", type=names_of, default=[], metavar="LIST",
                        help="of tests/debug, which the first round plays too, such as speedway,grand-prix,duel")
    parser.add_argument("--checks", type=Path, metavar="FILE",
                        help="lines for the script of every run after its driver starts, such as checks")
    parser.add_argument("--silence", type=number_in(1, 1e6), default=300.0, metavar="SECONDS",
                        help="a run whose log and record do not grow for so long hangs (default 300)")
    parser.add_argument("--timeout", type=number_in(1, 1e6), default=3600.0, metavar="SECONDS",
                        help="and so does one of so much real time (default 3600; the tree crowd is slow)")
    parser.add_argument("--floor", type=number_in(0, 1e6), default=20.0, metavar="GB",
                        help="no run starts with less of the disk free (default 20)")
    parser.add_argument("--game", type=Path, metavar="DIR", help="the game's files (default: the builds' tests')")
    parser.add_argument("--registration", type=Path, metavar="FILE",
                        help="an INI under work/ with the section [Registration] of a registered --game")
    parser.add_argument("--prefix", help="the Wine prefix is work/wine/PREFIX (default soak; of a replay, the soak's)")
    parser.add_argument("--work", type=Path, default=ROOT / "work", metavar="DIR", help="in place of work/")
    options = parser.parse_args(argv)
    if sum(value is not None for value in (options.name, options.replay, options.report)) != 1:
        parser.error("give a NAME, --replay or --report")
    if options.replay and not re.fullmatch(r"\d{1,7}", options.replay[1]):
        parser.error(f"not a run's number: {options.replay[1]}")
    name = options.name or options.report or options.replay[0]
    for word in (name, options.prefix):
        if word is not None and not PLAIN_NAME.fullmatch(word):
            parser.error(f"not a plain name: {word}")
    if options.races + options.duels > 100:
        parser.error("--races and --duels come to more than 100")
    if options.registration and not options.game:
        parser.error("--registration needs the --game that it belongs to")
    options.name = name
    options.work = options.work.absolute()
    return options


def shown_path(path: str) -> str:
    """A path as a text of the tool shows it: from the repository on where it lies there, else its name alone."""
    whole = Path(path).absolute()
    return whole.relative_to(ROOT).as_posix() if whole.is_relative_to(ROOT) else whole.name


def shown_word(word: str) -> str:
    """A word of the command line as a text of the tool shows it: a path, also behind an option's `=`, loses the
    machine's directories."""
    if "/" not in word:
        return word
    option, equals, value = word.partition("=")
    if equals and option.startswith("-"):
        return option + equals + (shown_path(value) if "/" in value else value)
    return shown_path(word)


def program_of_build(preset: str) -> Path:
    windows = ROOT / "build" / preset / "src" / "inspace.exe"
    return windows if windows.is_file() or not windows.with_suffix("").is_file() else windows.with_suffix("")


def find_programs(options: argparse.Namespace) -> list[tuple[str, Path]]:
    """The programs that play, by name: files that are there."""
    if options.program:
        found = [(path.stem, path.absolute()) for path in options.program]
        names_of(",".join(name for name, _path in found))
    else:
        found = [(preset, program_of_build(preset)) for preset in options.presets]
    for name, path in found:
        if not path.is_file():
            advice = "" if options.program else f": build the preset {name} first"
            raise Fault(f"there is no program {shown_path(path)}{advice}")
    return found


def copy_program(name: str, path: Path, directory: Path) -> tuple[Program, dict]:
    """The soak's own copy of a program, and its line in plan.json."""
    copy = directory / (name + path.suffix)
    shutil.copy2(path, copy)
    with open(copy, "rb") as file:
        digest = hashlib.file_digest(file, "sha256").hexdigest()
    built = time.strftime("%Y-%m-%d %H:%M", time.localtime(copy.stat().st_mtime))
    return Program(name, copy), {"name": name, "file": copy.name, "sha256": digest, "built": built}


def find_game(options: argparse.Namespace) -> Path:
    cached = cached_value(options.presets, "IS_ORIGINAL_DIR")
    game = options.game or Path(cached or ROOT / "work" / "extracted" / "game")
    if not game.is_dir():
        raise Fault("the game's files are not there: give --game")
    return game.absolute()


def find_registration(options: argparse.Namespace, game: Path) -> Registration:
    """What registers the copy. Its values stay in the work directory, which no repository holds."""
    if options.registration is None:
        return NONE
    path = options.registration.absolute()
    if not path.resolve().is_relative_to(options.work.resolve()):
        raise Fault(f"{path.name} does not lie under {options.work.name}/, where a registration stays")
    return read_registration(path, game)


def find_trees(options: argparse.Namespace) -> tuple[Path, list[str]]:
    """The directory of the trees, made if it is not there, and the ones that are played."""
    trees = options.work / "soak-trees"
    if options.trees is None or not all((trees / name).is_dir() for name in options.trees):
        maker = str(Path(__file__).with_name("make_trees.py"))
        done = subprocess.run([sys.executable, "-I", maker, "--out", str(trees)], stdin=subprocess.DEVNULL,
                              stdout=subprocess.DEVNULL, check=False)
        if done.returncode:
            raise Fault("the trees cannot be made")
    there = sorted(path.name for path in trees.iterdir() if path.is_dir())
    chosen = options.trees or there
    if missing := [name for name in chosen if name not in there]:
        raise Fault(f"there is no tree {', '.join(missing)}; there are {', '.join(there)}")
    return trees, chosen


def prefix_for(options: argparse.Namespace, programs: list[Program], name: str) -> Prefix | None:
    if not any(program.machine for program in programs):
        return None
    wine = cached_value(options.presets, "IS_WINE") or shutil.which("wine")
    if not wine:
        raise Fault("there is no Wine")
    return Prefix(options.work / "wine" / name, wine)


def checks_of(path: Path | None) -> list[str]:
    if path is None:
        return []
    try:
        return [line for line in path.read_text(encoding="utf-8").splitlines() if line.strip()]
    except (OSError, UnicodeDecodeError) as error:
        raise Fault(f"{path.name} cannot be read: {error}") from error


def run_soak(options: argparse.Namespace) -> int:
    seed = options.seed if options.seed is not None else time.time_ns() // 1000 % 2**40
    game = find_game(options)
    registration = find_registration(options, game)
    extra_lines = checks_of(options.checks)
    if missing := [name for name in options.scripts if not script_file(name).is_file()]:
        raise Fault(f"there is no script {', '.join(missing)} in tests/debug")
    sources = find_programs(options)
    where = SoakDirectory(options.work / "soak" / options.name)
    where.create()
    try:
        trees, chosen = find_trees(options)
        where.link_game(game, options.registration and options.registration.absolute())
        directory = where.make("bin")
        copies = [copy_program(name, path, directory) for name, path in sources]
        programs, told = [program for program, _line in copies], [line for _program, line in copies]
        settings = Settings(options.name, seed, [program.name for program in programs], chosen, options.game_hours,
                            options.keys, extra_lines, options.races, options.duels, bool(registration.section),
                            options.scripts)
        clean = Cleaner(ROOT, options.work, game, hide=registration)
        head = {"version": 1, "name": options.name, "started": time.strftime("%Y-%m-%d %H:%M"),
                "command": [shown_word(word) for word in sys.argv[1:]],
                "settings": asdict(settings), "programs": told, "jobs": options.jobs, "silence_s": options.silence,
                "timeout_s": options.timeout,
                "floor_gb": options.floor, "prefix": options.prefix or "soak"}
        print(f"soak {options.name}: seed {seed}, {options.jobs} side by side, {', '.join(settings.programs)}, "
              f"trees {', '.join(chosen)}", flush=True)
        with Interrupt() as interrupt, prefix_for(options, programs, head["prefix"]) or nullcontext() as prefix:
            player = Player(where, trees, game, prefix, registration)
            for program, line in zip(programs, told):
                probe(player, program, drivers_of(settings), clean, interrupt)
                line["lacks"] = program.lacks
            deadline = None if options.runs is not None else options.until or time.time() + options.hours * 3600
            limits = Limits(options.jobs, options.silence, options.timeout, options.floor * 1e9, options.runs, deadline)
            soak = Soak(settings, limits, player, programs, clean, head, interrupt)
            try:
                soak.play()
            finally:
                stop_jobs(soak.running, "cut")
            return soak.finish()
    except Fault:
        where.give_up()
        raise


def run_replay(options: argparse.Namespace) -> int:
    where = SoakDirectory(options.work / "soak" / options.name)
    number = int(options.replay[1])
    head, runs = RunList.read(where.root / "summary.json")
    summary = next((run for run in runs if run["run"] == number and "replay" not in run), None)
    plan = next((run for run in RunList.read(where.root / "plan.json")[1] if run["run"] == number), None)
    if summary is None or plan is None:
        raise Fault(f"{options.name} has no run {number}")
    if not summary["signature"]:
        raise Fault(f"run {number} ended well and was not kept")
    told = next(program for program in head["programs"] if program["name"] == summary["preset"])
    program = Program(told["name"], where.root / "bin" / told["file"], told["lacks"])
    if not program.path.is_file():
        raise Fault(f"the program of {options.name} is not there any more")
    game = (where.root / GAME_LINK).resolve()
    told = where.root / REGISTRATION_LINK
    registration = read_registration(told, game) if told.is_symlink() else NONE
    clean = Cleaner(ROOT, options.work, game, hide=registration)
    with prefix_for(options, [program], options.prefix or head["prefix"]) or nullcontext() as prefix:
        player = Player(where, options.work / "soak-trees", game, prefix, registration)
        job = player.play_again(program, RunPlan(**plan), summary)
        try:
            while not job.ended() and job.silent_s() < options.silence and time.monotonic() - job.began < options.timeout:
                job.watch()
                time.sleep(POLL_S)
        finally:
            stop_jobs([job], "hang")
            end = job.collect()
        again = replay_summary(job, end, summary, program, clean)
        trim_log(job.directory / "run.log", KEPT_LOG_BYTES, registration.of_bytes)
    for name, run in (("then", summary), ("now", again)):
        print(f"{name}: {run['signature'] or run['outcome']}" + (f" ({run['detail']})" if run["detail"] else "")
              + f", after {run['game_ms'] / 1000:.3f} s of game time")
    print("the same end" if again["repeats"] else "another end")
    return 0 if again["repeats"] else 1


def main(argv: list[str] | None = None) -> int:
    options = read_command_line(argv)
    try:
        if options.report:
            write_report(options.work / "soak" / options.name)
            return 0
        return run_replay(options) if options.replay else run_soak(options)
    except (Fault, argparse.ArgumentTypeError) as error:
        print(f"soak.py: {error}", file=sys.stderr)
    except KeyboardInterrupt:
        return 130
    except OSError as error:
        print(f"soak.py: {Path(error.filename or 'a file').name}: {error.strerror}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
