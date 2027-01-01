"""tools/debug/soak.py, the tool that plays many debug runs side by side, without Wine and without the port: its parts
on made-up logs, and whole soaks of a stand-in program that ends well, ends badly, hangs and crashes."""
from __future__ import annotations

import importlib.util
import io
import json
import os
import re
import shutil
import signal
import struct
import subprocess
import sys
import time
from collections import Counter
from pathlib import Path

import pytest

from conftest import REPO_ROOT

TOOL = REPO_ROOT / "tools" / "debug" / "soak.py"


def load_tool():
    spec = importlib.util.spec_from_file_location("soak", TOOL)
    module = importlib.util.module_from_spec(spec)
    sys.modules["soak"] = module  # its dataclasses look their module up
    spec.loader.exec_module(module)
    return module


soak = load_tool()
import soak_files  # noqa: E402  the tool has put its directory on the path
import soak_log  # noqa: E402
import soak_plan  # noqa: E402
import soak_programs  # noqa: E402
import soak_registration  # noqa: E402
import soak_report  # noqa: E402


# ---- the plan

def settings(**changes) -> soak_plan.Settings:
    given = {"name": "x", "seed": 5, "programs": ["one", "two"], "trees": ["a", "b", "c"], "game_hours": 2.0,
             "keys_percent": 50.0, "extra_lines": ["+60000 check wave above 0"]}
    return soak_plan.Settings(**given | changes)


def test_one_seed_plans_the_same_runs():
    plans = [soak_plan.plan_run(settings(), n) for n in range(1, 41)]
    assert plans == [soak_plan.plan_run(settings(), n) for n in range(1, 41)]
    others = [soak_plan.plan_run(settings(seed=6), n) for n in range(1, 41)]
    assert all(a.seed != b.seed and a.tick != b.tick for a, b in zip(plans, others))
    assert len({plan.seed for plan in plans}) == 40


def test_the_first_round_has_every_program_and_tree_once():
    plans = [soak_plan.plan_run(settings(), n) for n in range(1, 19)]
    pairs = [(plan.preset, plan.tree) for plan in plans]
    assert len(set(pairs[:6])) == 6 and pairs[6:12] == pairs[:6]
    assert [plan.first for plan in plans] == [True] * 6 + [False] * 12
    assert {plan.length_ms for plan in plans[:6]} == {soak_plan.FIRST_ROUND_MS}
    assert {plan.length_ms for plan in plans[6:]} == {7_200_000}
    assert not plans[0].extra_lines and plans[6].extra_lines


def test_the_scripts_of_the_first_round():
    given = settings(scripts=["race", "duel"])
    plans = [soak_plan.plan_run(given, number) for number in range(1, 12)]
    assert soak_plan.first_round(given) == 10 and [plan.script for plan in plans] == [None] * 6 + ["race"] * 2 + ["duel"] * 2 + [None]
    assert [plan.preset for plan in plans[6:10]] == ["one", "two", "one", "two"] and all(plan.first for plan in plans[:10])
    race = plans[6]
    assert (race.tree, race.driver, race.tick) == ("small", soak_plan.SCRIPTED, 1000)
    assert soak_plan.script_text(race, ["any"]) == (REPO_ROOT / "tests" / "debug" / "race.txt").read_text()
    keys = dict(line.split("=") for line in (REPO_ROOT / "tests" / "debug" / "INSPACE.INI").read_text().split()[2:])
    assert keys == dict(line.split("=") for line in soak_plan.ini_text(race.ini).split()[2:])  # behind [Inner Space]


@pytest.mark.parametrize(("percent", "drivers"), [(0, {"strategy", "action"}), (100, {"keys"}),
                                                  (50, {"strategy", "action", "keys"})])
def test_the_share_of_the_random_keys(percent, drivers):
    given = settings(keys_percent=percent)
    assert {soak_plan.plan_run(given, n).driver for n in range(1, 60)} == drivers == set(soak_plan.drivers_of(given))


def test_the_shares_of_the_races_and_the_duels():
    given = settings(keys_percent=20, races_percent=50, duels_percent=25)
    drawn = Counter(soak_plan.plan_run(given, number).driver for number in range(1, 2001))
    assert set(drawn) == set(soak_plan.drivers_of(given)) == {"keys", "races", "duels", "action", "strategy"}
    assert 330 < drawn["keys"] < 470 and 720 < drawn["races"] < 880 and 330 < drawn["duels"] < 470
    only = settings(keys_percent=0, races_percent=100)
    assert {soak_plan.plan_run(only, number).driver for number in range(1, 60)} == {"races"}


def test_the_choices_of_the_races_and_the_duels():
    plans = [soak_plan.plan_run(settings(races_percent=30, duels_percent=30), number) for number in range(1, 500)]
    for key, rows in soak_plan.BOXES.items():
        drawn = {plan.ini[key] for plan in plans}
        assert set(range(rows)) <= drawn <= {*range(rows), *soak_plan.NO_ROW}
        assert sum(plan.ini[key] not in range(rows) for plan in plans) < 50
    assert {plan.ini["Path"] for plan in plans} == {"", "T:\\", "\\"}
    assert "Path=\\\r\n" in soak_plan.ini_text({"Path": "\\"})


def test_the_day_of_the_trial():
    plans = [soak_plan.plan_run(settings(keys_percent=10, duels_percent=30), number) for number in range(1, 500)]
    assert all(1 <= plan.trial_day <= 14 for plan in plans if plan.driver == "duels")  # only the trial has the duel
    others = [plan.trial_day for plan in plans if plan.driver != "duels"]
    assert 20 < sum(day is not None for day in others) < 120 and max(day or 0 for day in others) == 18
    on_trial = next(plan for plan in plans if plan.trial_day)
    line = f"set trial-day {on_trial.trial_day}"
    assert line in soak_plan.script_text(on_trial) and line not in soak_plan.script_text(on_trial, ["trial-day"])
    registered = [soak_plan.plan_run(settings(duels_percent=50, registered=True), number) for number in range(1, 100)]
    assert all(plan.trial_day is None for plan in registered)


ACT = r"(?:press \d+|(?:any|row|slide) \d+ \d+|check \d+ (?:on|off)|write \d+ \"[A-Z]+\")"
SCRIPT_LINES = [re.compile(pattern) for pattern in (  # as docs/debug-mode.md has them
    r"#.*", r"set tick \d{1,10}", r"set date \d{4}-\d\d-\d\d \d\d:\d\d:\d\d", r"set screen \d{3,4} \d{3,4}",
    r"set invariants on", r"set trial-day \d{1,2}", r'set tree T "tree"', r"\+0 answer box [a-z0-9-]{1,40}(?: always)? with (?:ok|yes|no)",
    r"\+0 answer popup popup-menu with (?:192|208|none)",
    rf"\+0 answer dialog \d+(?: always)? with {ACT}(?:; {ACT})*", r"\+0 driver (?:keys|strategy|action|races|duels) \d{1,10}",
    r"\+60000 check wave above 0", r"@\d{1,10} driver off", r"\+100 close ask", r"\+3000 end closed", r"@\d{1,10} end")]


def test_the_scripts_are_of_the_known_form():
    for number in range(1, 200):
        plan = soak_plan.plan_run(settings(races_percent=20, duels_percent=20), number)
        lines = soak_plan.script_text(plan).splitlines()
        assert lines[0] == "open-space script 1"
        assert [line for line in lines[1:] if not any(form.fullmatch(line) for form in SCRIPT_LINES)] == []
        names = [line.split()[1] for line in lines if line.startswith("set ")]
        assert len(set(names)) == len(names)
        end = f"@{plan.tick + plan.length_ms} "
        assert lines[-1] == end + "end" or lines[-3:] == [end + "driver off", "+100 close ask", "+3000 end closed"]
        assert plan.tick + plan.length_ms < 2**31
        year, month, day, hour, minute, second = map(int, re.findall(r"\d+", plan.date))
        time.strptime(plan.date, "%Y-%m-%d %H:%M:%S")
        assert 1980 <= year <= 2099 and day <= 31 and month <= 12 and hour < 24 and minute < 60 and second < 60
        # Alt+X of the random keys reaches the exit box, whose OK would close the program.
        assert ("answer dialog 244" in "\n".join(lines)) == (plan.driver != "keys")
        for line in lines:  # what may be asked again has a standing answer behind the ones that serve once
            if match := re.match(r"\+0 answer (box command\S+|dialog \d+) with ", line):
                assert any(other.startswith(f"+0 answer {match[1]} always ") for other in lines), line


def test_a_run_that_closes_the_program_has_no_answer_that_keeps_it_open():
    plans = [soak_plan.plan_run(settings(keys_percent=0), number) for number in range(1, 200)]
    closing = [plan for plan in plans if plan.closes]
    assert 20 < len(closing) < 80
    assert all(line == "dialog 244 always with press 1" for plan in closing for line in plan.answers if "244" in line)
    assert any("dialog 244 with press 333" in plan.answers for plan in plans)


def test_the_saved_games():
    plans = [soak_plan.plan_run(settings(), number) for number in range(1, 200)]
    saves = [save for plan in plans for save in plan.saves]
    assert {re.sub(r"\d", "0", name) for name, *_ in saves} == {"GAMES/S00.SAV", "RETIRED/D00.ded", "RETIRED/D00.don"}
    assert any(len(plan.saves) > 10 for plan in plans) and any(not plan.saves for plan in plans)
    assert {len(soak_plan.save_bytes(*save)) for _name, *save in saves} > {576}
    data = soak_plan.save_bytes("ADA", 0x01020304, 1000, 7, 12, 576)  # docs/re/formats.md "Header"
    assert data[:8] == b"\x04\x03\x02\x01ADA\0" and data[0x1E:0x26] == b"\xe8\x03\0\0\x07\0\x0c\0"
    assert soak_plan.save_bytes("ADA", 1, 1, 1, 1, 5) == b"\x01\0\0\0A"


def test_a_script_leaves_out_what_the_program_does_not_know():
    for number in range(1, 40):
        text = soak_plan.script_text(soak_plan.plan_run(settings(), number), ["invariants", "any"])
        assert "invariants" not in text and " any " not in text
        assert "answer dialog 194 always with press 1" in text and "answer dialog 378 always with press 1" in text


def test_the_ini():
    for number in range(1, 60):
        plan = soak_plan.plan_run(settings(keys_percent=0), number)
        lines = soak_plan.ini_text(plan.ini).splitlines()
        assert lines[0] == "[Inner Space]" and "Drive=T" in lines
        assert f"PlayMode={int(plan.driver == 'strategy')}" in lines
        keys = [line.partition("=")[0] for line in lines]
        assert len(set(keys)) == len(keys) and not any("/" in key for key in keys)
    assert soak_plan.ini_text({"Size": 2, "Port/Scale": 1}).endswith("Size=2\r\n[Port]\r\nScale=1\r\n")


# ---- a run's log

START = ["inspace: edition check (1): 920c 0, 11aa 0, 922a 0, 9224 2668, command 2 = 3, name 0 bytes, returns 1",
         "inspace: intro: phase 0 step 0 at 1000 ms, frame 1",
         "inspace: world: load seg9:0x22b4 wave 0: pools 0:8/8 1:2/0; kind 3, categories 0 0 0 0 0, gates 1",
         "inspace: world: wave start seg9:0x60bc wave 1, player at (2088, 8674) heading 0"]


def result(word: str, detail: str = "", ms: int = 5000, frames: int = 180) -> str:
    line = f"inspace: debug run: {word} after {ms} ms and {frames} frames, at tick {1000 + ms}"
    return f"{line}: {detail}" if detail else line


def facts_of(lines: list[str] | bytes) -> soak_log.LogFacts:
    data = lines if isinstance(lines, bytes) else "".join(line + "\r\n" for line in lines).encode()
    return soak_log.LogReader().read(io.BytesIO(data))


NO_WAY = "inspace: debug run: note: strategy: no way out of state 6 after 180 s"
# The texts of the library's checks as the checked build and the other Debug builds have them.
VECTOR_CHECK = """/usr/x86_64-w64-mingw32/include/c++/16.2.0/debug/vector:523:
In function:
    std::debug::vector<_Tp, _Allocator>::reference std::debug::vector<_Tp, 
    _Allocator>::operator[](size_type) [with _Tp = is::world::ObjectRecord; 
    _Allocator = std::allocator<is::world::ObjectRecord>; reference = 
    is::world::ObjectRecord&; size_type = long long unsigned int]

Error: attempt to subscript container with out-of-bounds index 1, but 
container only holds 1 elements.

Objects involved in the operation:
    sequence "this" @ 00007FFFFE912E18 {
      type = std::debug::vector<is::world::ObjectRecord, std::allocator<is::world::ObjectRecord> >;
    }
inspace: debug run: aborted at 0x140001626 0x140d5f607""".splitlines()
ARRAY_CHECK = """Error: attempt to subscript container with out-of-bounds index 8, but 
container only holds 8 elements.

Objects involved in the operation:
    sequence "this" @ 00007FFFFE913268 {
      type = std::array<is::world::ShipRecord, 8ull>;
    }""".splitlines()
ASSERTION = ("/x/stl_vector.h:1263: std::vector<_Tp, _Alloc>::reference std::vector<_Tp, _Alloc>::operator[](size_type) "
             "[with _Tp = is::world::EffectEntry; _Alloc = std::allocator<is::world::EffectEntry>]: "
             "Assertion '__n < this->size()' failed.")
BOUNDS = "check of the standard library: attempt to subscript container with out-of-bounds index N, but container only " \
    "holds N elements. "
ENDS = [  # the exit code, the log's last lines, the outcome and the signature
    (0, [result("ended")], "ended", None),
    (2, [result("refused", "the window is 800 x 600, not 1024 x 768")], "refused",
     "refused: the window is N x N, not N x N"),
    (10, [result("check-failed", "line 30: state is 1, not 9")], "check-failed", "check failed: state is N, not 9"),
    (10, [NO_WAY, result("check-failed", "state is 6, not -1")], "check-failed", "no way out of state 6"),
    (10, [NO_WAY.replace("state 6", "the Navigation window in state 2"), result("check-failed", "state is 2, not -1")],
     "check-failed", "no way out of the Navigation window in state 2"),
    (11, [result("stuck", "state 2, paused")], "stuck", "stuck: state 2, paused"),
    (12, [result("limit")], "limit", "limit"),
    (13, [result("bad-script", 'line 2: "jump" is no verb', 0, 0)], "bad-script", 'bad-script: "jump" is no verb'),
    (14, [result("fatal", "vector::_M_range_check: 45 >= 45")], "fatal", "fatal: vector::_M_range_check: N >= N"),
    (14, [result("fatal", "surface size")], "fatal", "fatal: surface size"),
    (14, [result("fatal", "window message 0x113: surface size")], "fatal", "fatal: surface size"),
    (15, [result("closed")], "closed", "closed"),
    (16, [result("unanswered", "dialog 194 has no answer")], "unanswered", "unanswered: dialog N has no answer"),
    (17, [result("broken", "ship-systems: pool 14 record 2: +0x2a is -3, outside 0 ... 101")], "broken",
     "broken ship-systems"),
    (5, [], "crash", "crash 5 (access violation)"),
    (29, [], "crash", "crash 29 (illegal instruction: a trap of the checks)"),
    (77, [], "crash", "crash 77"),
    (0, [], "crash", "crash 0 (without a result line)"),
    (-11, [], "crash", "crash by signal 11"),
    (5, [result("ended")], "crash", "crash 5 (access violation) after its end"),
    (3, VECTOR_CHECK, "crash", BOUNDS + "(std::vector<is::world::ObjectRecord>)"),
    (3, ARRAY_CHECK, "crash", BOUNDS + "(std::array<is::world::ShipRecord, 8ull>)"),
    (3, [ASSERTION], "crash",
     "check of the standard library: Assertion '__n < this->size()' failed (is::world::EffectEntry)"),
    (3, ["terminate called without an active exception"], "crash",
     "check of the standard library: terminate called without an active exception"),
]


@pytest.mark.parametrize(("code", "lines", "outcome", "signature"), ENDS)
def test_the_end_of_a_run(code, lines, outcome, signature):
    facts, end = facts_of(START + lines), soak_log.End(code)
    assert soak_log.outcome_of(end, facts) == outcome
    if signature:
        assert soak_log.signature_of(end, facts, outcome) == signature


def test_the_end_of_a_run_that_the_tool_stopped():
    facts = facts_of([*START, "inspace: hall: phase 3 -> 4 at 81234 ms", "wine: something of its own"])
    end = soak_log.End(-15, stopped="hang")
    assert soak_log.outcome_of(end, facts) == "hang" and facts.last_line == "hall: phase 3 -> 4 at 81234 ms"
    assert soak_log.signature_of(end, facts, "hang") == "hang"  # one kind, whatever the log's last line is
    assert soak_log.outcome_of(soak_log.End(-15, stopped="cut"), facts) == "cut"
    plan, record = soak_plan.plan_run(settings(), 9), Path("no-record")
    for stopped, signature in (("hang", "hang"), ("overrun", "in play for too long after the soak's time"), ("cut", None)):
        summary = soak_log.summary_of(plan, soak_log.End(-15, 400.0, stopped=stopped, silent_s=301.0), facts, record)
        assert summary["signature"] == signature
        assert (summary["detail"] == "stopped after 400 s of real time, 301 of them without a line of the log") == \
            (stopped == "hang")


def test_a_run_that_ended_well_may_have_a_fault_all_the_same():
    def signature(number: int, lines: list[str], memory_mb: int = 280) -> str | None:
        facts, end = facts_of([*lines, result("ended")]), soak_log.End(0, memory_mb=memory_mb)
        return soak_log.summary_of(soak_plan.plan_run(settings(), number), end, facts, Path("no-record"))["signature"]
    assert signature(1, START) is None and signature(9, START[:1]) is None
    assert signature(1, START[:1]) == "reached no wave"  # of the first round
    assert signature(9, START, 1025) == "more than 1024 MB of memory"


def test_a_replay_of_a_good_run_is_the_same_run():
    plan = soak_plan.plan_run(settings(), 50)
    good = soak_log.summary_of(plan, soak_log.End(0), facts_of([*START, result("ended")]), Path("no-record"))
    assert soak_log.difference(good, dict(good)) is None
    assert soak_log.difference(good, good | {"frames": 181}) == "frames 181, not 180"
    assert soak_log.difference(good, good | {"lines": {"radar brushes (seg13:0x2dcc)": 1}}).startswith("lines ")
    assert soak_log.difference(good, good | {"outcome": "stuck", "detail": "state 2"}) == "it ended as stuck: state 2"


def test_a_signature_is_the_same_for_the_same_end():
    def signature(ship: int, value: int) -> str:
        facts = facts_of([result("broken", f"ship-systems: pool 14 record {ship}: +0x2a is {value}, outside 0 ... 101")])
        return soak_log.signature_of(soak_log.End(17), facts, "broken")
    assert signature(2, -3) == signature(5, 103)
    place = "is::world::hit (src/world/damage.cpp:12)"
    assert soak_log.signature_of(soak_log.End(5), facts_of([]), "crash", place) == f"crash 5 (access violation) in {place}"
    assert soak_log.signature_of(soak_log.End(3), facts_of(ARRAY_CHECK), "crash", place) == \
        f"{BOUNDS}(std::array<is::world::ShipRecord, 8ull>) in {place}"
    floods = [facts_of([f"inspace: sound 0x2b seg10:0x754a({n}, 0, 0) -> 1 at {n} ms"]) for n in (3, 90)]
    texts = {soak_log.signature_of(soak_log.End(-9, stopped="log-flood"), facts, "log-flood") for facts in floods}
    assert texts == {'a log without end after "sound N seg10:0x754a(N, N, N) -> N at N ms"'}


def test_what_a_log_tells():
    facts = facts_of([
        *START,
        "inspace: unimplemented: input msg 0x101 key 0x26 in state 1 (seg11:0x6aa8)",
        "inspace: unimplemented: input msg 0x101 key 0x28 in state 1 (seg11:0x6aa8)",
        "inspace: message seg3:0x6ec(0, 7, 0, 0x55): Ambulance / Good Icon Capture! 1.0 Resource Gained.",
        "inspace: debug run: dialog 194 answered by line 4, result 1",
        "inspace: debug run: box string-box not answered, result 1",
        "inspace: debug run: box string-box not answered, result 1",
        "inspace: debug run: popup popup-menu answered by line 9, result 208",
        "inspace: score list seg6:0x6576: 18 entries, rank 16",
        "inspace: hud: seg9:0xd6c GAME OVER drawn",
        result("ended")])
    assert (facts.edition, facts.waves, facts.games, facts.captured, facts.deaths) == (0, 1, 1, 1, 1)
    assert dict(facts.kinds) == {"3": 1}
    assert dict(facts.lines) == {"input msg 0x101 key NN in state 1 (seg11:0x6aa8)": 2}
    assert dict(facts.questions) == {"dialog 194": 1, "box string-box": 2, "popup popup-menu": 1}
    assert facts.states == {0, 1, 4, 6}
    assert {"an icon captured", "a wave of kind 3", "a death's box", "the popup menu",
            "a score list of ten or more"} <= set(facts.reached)
    assert facts.result == ("ended", 5000, 180, 6000, "")


def race_or_duel(kind: int, opponents: int, *directory: str) -> list[str]:
    """The log's lines of a wave that begins."""
    entered = [f'inspace: navigation Enter: hand-over "{name}" 0x92e8=0 0x94e=2' for name in directory]
    return [*entered, f"inspace: world: load seg9:0x22b4 wave 0: pools 0:8/8; kind {kind}, categories 0 1 0 0 0, gates 1, "
            f"pool-2 units 0, opponents {opponents}, budget 65", "inspace: world: wave start seg9:0x60bc wave 4, player"]


NOTE = "inspace: debug run: note: "


def test_the_races_and_the_duels_of_a_log():
    facts = facts_of([
        *START, *race_or_duel(6, 3, "Lazy Loop"), NOTE + "race: wave 4: course 0, 5 laps, 4 ships, to the finish, then Esc",
        NOTE + "race: over: course 0: finished, place 1 after 90 s",
        *race_or_duel(6, 1, "Lazy Loop"), NOTE + "race: over: course 0: left by the gate",
        *race_or_duel(6, 1, "SDi Speedway"), NOTE + "race: stopped: no gun in 120 s", NOTE + "race: over: course 1: not finished in its time, no gun in 120 s",
        *race_or_duel(6, 2, "T:\\GAMES\\"), NOTE + "race: over: course 2: died",
        *race_or_duel(7, 3, "Dodge City"), NOTE + "duel: over: opponents 3: won after 80 s",
        *race_or_duel(7, 3), NOTE + "duel: over: opponents 3: left by the exit box",
        *race_or_duel(7, 1), *race_or_duel(3, 2, "T:\\"), NOTE + "race: over: no word of such a wave"])
    assert {name: dict(counts) for name, counts in facts.contests.items()} == {
        "Lazy Loop": {"entered": 2, "finished": 1, "left": 1}, "SDi Speedway": {"entered": 1, "given up": 1},
        "a race in a directory": {"entered": 1, "died": 1},
        "a duel against 3": {"entered": 2, "finished": 1, "left": 1}, "a duel against 1": {"entered": 1}}
    assert dict(facts.stops) == {"no gun in N s": 1}
    assert {"a race finished", "a race won", "a duel won", "a race on SDi Speedway"} <= set(facts.reached)
    words = ["finished", "won", "left by the gate", "left by the exit box", "died", "not finished in its time"]
    assert list(soak_log.CONTEST_ENDS) == words
    sources = "".join((REPO_ROOT / "src" / "debug" / name).read_text() for name in ("race_wave.cpp", "duel_wave.cpp"))
    assert all(f'"{word}' in sources for word in words)  # what the drivers say


def test_the_facts_of_one_log_from_the_command_line(tmp_path):
    log = tmp_path / "run.log"
    log.write_text("\n".join([*START, "inspace: debug run: dialog 321 answered by line 4, result 1", result("ended"), ""]))
    reader = [sys.executable, "-I", str(TOOL.parent / "soak_log.py")]
    done = subprocess.run([*reader, str(log)], capture_output=True, text=True, timeout=60, check=True)
    facts = json.loads(done.stdout)
    assert facts["result"] == ["ended", 5000, 180, 6000, ""] and facts["kinds"] == {"3": 1} and facts["states"] == [0, 1]
    assert facts["questions"] == {"dialog 321": 1} and facts["edition"] == 0
    assert subprocess.run([*reader, "no-such-log"], capture_output=True, timeout=60, check=False).returncode == 2


STATE = "inspace: debug run: state {} at tick 5, wave 3, kind 0, 106 s, score 12000, {} captured"


def test_the_lines_of_the_states():
    facts = facts_of([STATE.format("3 -> 1", 0), STATE.format("1 -> 6", 2), STATE.format("6 -> 1", 2),
                      STATE.format("1 -> 2", 5), STATE.format("2 -> 3", 5), STATE.format("3 -> 1", 5),
                      STATE.format("1 -> 5", 6), "inspace: debug run: state 5 -> 4 at tick 9, wave 3, kind -2, 6 captured",
                      "inspace: hud: seg9:0xd6c GAME OVER drawn"])
    assert facts.states == {1, 2, 3, 4, 5, 6}
    assert (facts.captured, facts.deaths) == (6, 1)


def test_the_icons_of_a_count_that_begins_again():
    facts = facts_of([STATE.format("1 -> 2", captured) for captured in (3, 3, 7, 2, 4)])
    assert facts.captured == 7 + 4


@pytest.mark.parametrize("data", [
    b"", b"\0" * 5000, b"\xff\xfe\x80" * 999, b"MZ\x90\0" + bytes(range(256)) * 40, b"x" * 3_000_000,
    b"inspace: " + b"y" * 1_000_000 + b"\ninspace: debug run: ended after 5 ms", b"inspace: debug run: state 1 -> ",
    b"inspace: debug run: ended after 99999999999999999999 ms and 1 frames, at tick 3: \xc3\n",
])
def test_a_log_that_is_cut_off_empty_or_foreign(data, tmp_path):
    (tmp_path / "run.log").write_bytes(data)
    (tmp_path / "record.txt").write_bytes(data)
    clean = soak_log.Cleaner(tmp_path)
    facts = soak_log.read_log(tmp_path / "run.log", clean)
    summary = soak_log.summary_of(soak_plan.plan_run(settings(), 1), soak_log.End(5), facts, tmp_path / "record.txt")
    assert summary["outcome"] == "crash"
    assert len(json.dumps(summary)) < 20_000
    soak_files.trim_log(tmp_path / "run.log", 1000)
    assert (tmp_path / "run.log").stat().st_size <= 1000
    soak_files.trim_log(tmp_path / "missing" / "run.log", 1000)
    assert soak_log.read_log(tmp_path / "missing", clean).last_line == ""
    assert soak_log.last_tick(tmp_path / "missing") is None


def test_a_summary_does_not_grow_with_the_texts():
    facts = facts_of([f"inspace: unimplemented: text {n} (seg1:0x0)" for n in range(5000)])
    assert len(facts.lines) == soak_log.MOST_TEXTS + 1 and sum(facts.lines.values()) == 5000


def test_the_last_tick_of_a_cut_off_record(tmp_path):
    record = tmp_path / "record.txt"
    record.write_bytes(b"open-space script 1\nset tick 1000\n@1000 note \"a\"\n@4000 key down esc\n@99")
    assert soak_log.last_tick(record) == 4000


def test_a_trimmed_log_keeps_the_crash_and_the_end(tmp_path):
    log = tmp_path / "run.log"
    crash = "0024:trace:seh:dispatch_exception code=c0000005 (EXCEPTION_ACCESS_VIOLATION) flags=0 addr=0000000140001234"
    lines = [f"inspace: line {n}\n0024:trace:seh:dispatch_exception code=4001000a flags=0 addr=00006FFFFFBFD887"
             for n in range(500)] + [crash, "0024:trace:seh:dispatch_exception  info[0]=0000000000000000"]
    log.write_text("\n".join(lines) + "\n")
    assert soak_log.read_log(log, soak_log.Cleaner(tmp_path)).crash == ("c0000005", "0000000140001234")
    soak_files.trim_log(log, 1000)
    kept = log.read_text().splitlines()
    assert kept[-2:] == lines[-2:] and kept[-3] == "inspace: line 499"
    assert all(line.startswith("inspace: line ") for line in kept[:-2]) and log.stat().st_size <= 1000


# ---- a replay

def test_whether_a_replay_ends_the_same():
    run = {"outcome": "check-failed", "exit": 10, "detail": "line 30: state is 1, not 9", "game_ms": 5000, "frames": 180,
           "signature": "s", "last_line": "x"}
    assert soak_log.ends_the_same(run, run | {"detail": "line 77: state is 1, not 9", "last_line": "y"})
    for change in ({"outcome": "ended"}, {"detail": "state is 2, not 9"}, {"game_ms": 5001}, {"frames": 181}):
        assert not soak_log.ends_the_same(run, run | change)
    crash = run | {"outcome": "crash", "exit": 5, "frames": None,
                   "last_line": "debug run: box a answered by line 4, result 1"}
    again = crash | {"last_line": "debug run: box a answered by line 9, result 1", "signature": "t"}
    assert soak_log.ends_the_same(crash, again)
    assert not soak_log.ends_the_same(crash, crash | {"exit": 29})
    assert not soak_log.ends_the_same(crash, crash | {"last_line": "z"})
    hang = run | {"outcome": "hang", "last_line": "sound 3 at 5000 ms"}
    assert soak_log.ends_the_same(hang, hang | {"game_ms": 1, "last_line": "sound 3 at 5004 ms"})
    assert not soak_log.ends_the_same(hang, hang | {"last_line": "hall: text 4"})


def test_the_place_of_a_crash(tmp_path):
    compiler, names = shutil.which("x86_64-w64-mingw32-gcc"), shutil.which("x86_64-w64-mingw32-nm")
    if not compiler or not names:
        pytest.skip("there is no MinGW-w64 GCC")
    source, program = tmp_path / "small.c", tmp_path / "small.exe"
    source.write_text("int falls(int *p) { return *p; }\nint main(void) { return falls(0); }\n")
    subprocess.run([compiler, "-g", "-O0", str(source), "-o", str(program)], check=True, timeout=120)
    told = subprocess.run([names, str(program)], check=True, capture_output=True, text=True, timeout=60).stdout
    address = re.search(r"^([0-9a-f]+) T falls$", told, re.MULTILINE)[1]
    assert soak_programs.Program("small", program).machine == "x86_64" and soak_programs.Program("source", source).machine is None
    assert soak_programs.place_of(soak_programs.Program("small", program), address.upper()) == "falls (small.c:1)"
    assert soak_programs.place_of(soak_programs.Program("small", program), "00006FFFFFBFD887") is None


def test_the_place_of_an_abort(tmp_path):
    compiler, names = shutil.which("x86_64-w64-mingw32-gcc"), shutil.which("x86_64-w64-mingw32-nm")
    if not compiler or not names:
        pytest.skip("there is no MinGW-w64 GCC")
    source, program = tmp_path / "small.c", tmp_path / "small.exe"
    # The files' names are those of the port, so that the functions count as its own; `library` is in none of them.
    source.write_text('#line 1 "/x/src/app/debug_run.cpp"\nint tell_abort(int n) { return n + 1; }\n'
                      '#line 1 "/usr/include/vector"\nint library(int n) { return tell_abort(n) + 1; }\n'
                      '#line 556 "/x/src/world/records.h"\nint rec(int n) { return library(n) + 1; }\n'
                      '#line 12 "/x/src/world/smoke.cpp"\nint move_smoke(int n) { return rec(n) + 1; }\n'
                      "int main(void) { return move_smoke(0); }\n")
    subprocess.run([compiler, "-g", "-O0", str(source), "-o", str(program)], check=True, timeout=120)
    told = subprocess.run([names, str(program)], check=True, capture_output=True, text=True, timeout=60).stdout
    # Behind the first instructions of each, as an address to go on at stands behind the call.
    callers = [hex(int(re.search(rf"^([0-9a-f]+) T {name}$", told, re.MULTILINE)[1], 16) + 8)
               for name in ("tell_abort", "library", "rec", "rec", "move_smoke")]
    small = soak_programs.Program("small", program)
    assert soak_programs.place_of_abort(small, callers) == \
        "rec (src/world/records.h:556), called by move_smoke (src/world/smoke.cpp:12)"
    assert soak_programs.place_of_abort(small, callers[:3]) == "rec (src/world/records.h:556)"
    assert soak_programs.place_of_abort(small, callers[:2]) is None and soak_programs.place_of_abort(small, []) is None


# ---- the files

def test_a_soak_removes_only_what_it_made(tmp_path):
    (tmp_path / "outside").mkdir()
    (tmp_path / "outside" / "kept.txt").write_text("x")
    where = soak_files.SoakDirectory(tmp_path / "soak" / "a")
    where.create()
    run = where.make("run-0001")
    (run / "tree").symlink_to(tmp_path / "outside")
    (where.root / "foreign").mkdir()
    linked = where.make("run-0002")
    linked.rmdir()
    linked.symlink_to(tmp_path / "outside")
    for path in (where.root / "foreign", where.root, tmp_path / "outside", tmp_path, where.root / ".." / ".." / "outside",
                 run / "tree", linked, where.root / "run-0009"):
        with pytest.raises(soak_files.Fault, match="refused to remove"):
            where.remove(path)
    where.remove(run)
    assert not run.exists() and (tmp_path / "outside" / "kept.txt").exists() and (where.root / "foreign").exists()
    with pytest.raises(soak_files.Fault, match="refused"):  # once is all
        where.remove(run)
    with pytest.raises(soak_files.Fault, match="already"):
        soak_files.SoakDirectory(tmp_path / "soak" / "a").create()


def test_the_list_of_runs_is_whole_after_every_line(tmp_path):
    path = tmp_path / "summary.json"
    runs = soak_files.RunList(path, {"name": "x"})
    assert json.loads(path.read_bytes()) == {"soak": {"name": "x"}, "runs": []}
    for n in range(1, 4):
        runs.add({"run": n, "text": "\u00e9,]}"})
        assert [run["run"] for run in json.loads(path.read_bytes())["runs"]] == list(range(1, n + 1))
    path.write_bytes(path.read_bytes()[:-30])  # the tool was killed in the last line
    head, left = soak_files.RunList.read(path)
    assert head == {"name": "x"} and [run["run"] for run in left] == [1, 2]
    runs.finish({"name": "y"}, soak_files.RunList.read(path)[1])
    assert json.loads(path.read_bytes())["soak"] == {"name": "y"} and len(json.loads(path.read_bytes())["runs"]) == 2
    for foreign in (b"", b"\xff\0", b"[]", b'{"soak": 1'):
        path.write_bytes(foreign)
        with pytest.raises(soak_files.Fault, match="no summary of a soak"):
            soak_files.RunList.read(path)


def test_a_word_of_the_command_line_loses_the_machine(monkeypatch):
    """The soak's first line of plan.json and summary.json is its command line: a path in it, also behind an option's
    `=`, is shown from the repository on, or by its name alone."""
    monkeypatch.chdir(soak.ROOT)
    assert soak.shown_word("--program=/home/name/builds/inspace.exe") == "--program=inspace.exe"
    assert soak.shown_word("/home/name/builds/inspace.exe") == "inspace.exe"
    assert soak.shown_word(f"--game={soak.ROOT}/work/extracted/game") == "--game=work/extracted/game"
    assert soak.shown_word("--until=06:30") == "--until=06:30" and soak.shown_word("night") == "night"
    assert soak.shown_word("--seed=7") == "--seed=7" and soak.shown_word("a=b/c") == "a=b/c"


def test_a_text_loses_the_machine(monkeypatch):
    monkeypatch.setenv("HOME", "/home/name")
    clean = soak_log.Cleaner(Path("/home/name/port"), Path("/mnt/disk/work"))
    assert clean(r"INI: Z:\home\name\port\work\soak\INSPACE.INI, T:\GAMES\ALPHA.EXE") == \
        r"INI: work\soak\INSPACE.INI, T:\GAMES\ALPHA.EXE"
    assert clean("no /home/name/port/build and /home/name/portable, by Name") == "no build and ~/portable, by user"
    assert clean(r"Z:\mnt\disk\work\soak\a and C:\users\public\x") == r"soak\a and ~\x"


# ---- the report

def made_up_run(number: int, outcome: str = "ended", **changes) -> dict:
    run = {"run": number, "first": number <= 2, "preset": "mingw-x64-san", "tree": "wide", "driver": "strategy",
           "seed": 7, "tick": 1000, "date": "2001-01-03 12:30:00", "screen": "1024 768", "ini": {}, "exit": 0,
           "outcome": outcome, "detail": "", "game_ms": 7_200_000, "frames": 9, "wall_s": 160.0, "memory_mb": 90 + number,
           "edition": 0, "waves": 50, "waves_by_kind": {"0": 40, "2": 10}, "games": 4, "states": [0, 1, 2, 3],
           "contests": {}, "stops": {}, "captured": 100, "deaths": 1, "gave_up": None,
           "lines": {"radar brushes (seg13:0x2dcc)": 3, "a pool-5 table index outside its 11 entries (DGROUP:0x5a4c)": 1},
           "questions": {}, "reached": ["New Game (321)", "a wave of kind 0"], "last_line": "", "signature": None,
           "repeats": None}
    return run | changes


HEAD = {"name": "night-1", "started": "2026-12-30 22:00", "settings": {"seed": 11}, "wall_s": 3600, "free_gb": 38,
        "closed": "the time is over", "programs": [{"name": "mingw-x64-san", "built": "2026-12-30 01:58", "lacks": []}]}


def on_one_line(text: str) -> str:
    return " ".join(text.split())


def report_of(runs: list[dict], head: dict = HEAD) -> str:
    guards = {"a pool-5 table index outside its 11 entries"}
    return soak_report.report_text(head, runs, soak_report.findings_of(runs), guards)


def test_the_report_of_a_soak():
    broken = {"signature": "broken ship-systems", "exit": 17, "game_ms": 3_600_000, "kept": "run-0011",
              "detail": "ship-systems: pool 14 record 2: +0x2a is -3, outside 0 ... 101"}
    runs = [*(made_up_run(n) for n in range(1, 11)), *(made_up_run(n, "broken", **broken) for n in (11, 12)),
            made_up_run(13, "crash", exit=5, signature="crash 5 (access violation)"), made_up_run(14, "cut"),
            {"run": 11, "replay": "again-0011", "repeats": True, "signature": "broken ship-systems"},
            {"run": 13, "replay": "again-0013", "repeats": True,
             "signature": "crash 5 (access violation) in is::world::hit (src/world/damage.cpp:12)"}]
    text = report_of(runs)
    assert on_one_line(text).startswith(
        "# Soak night-1: 2 kinds of failure 14 runs, 26.0 hours of game time in 1 h 0 min (26 times real time). 10 ended "
        "well, 3 did not, 1 cut off by the tool. Limited edition. 700 waves begun in 56 games, 1,400 icons captured; 14 "
        "waves ended in the player's death. Started 2026-12-30 22:00 with seed 11.")
    assert ("1. **broken ship-systems** (2 runs, 1 of 1 played again ended the same) Run 11: ship-systems: pool 14 record "
            "2: +0x2a is -3, outside 0 ... 101, after 3,600 s of game time, tree wide, build mingw-x64-san, driver "
            "strategy. `tools/debug/soak.py --replay night-1 11` Beside this report: run-0011/, its replay again-0011/ "
            "All: 11, 12 2. **crash 5 (access violation) in "
            "is::world::hit (src/world/damage.cpp:12)** (1 run, 1 of 1 ") in on_one_line(text)
    assert "## Unported paths the game reached\n\n```\nruns  what\n  14  radar brushes (seg13:0x2dcc)\n```" in text
    assert "```\nruns  what\n  14  a pool-5 table index outside its 11 entries (DGROUP:0x5a4c)\n```" in text
    assert "Screens, with the runs that reached them: intro 14, wave 14, debriefing 14, briefing 14.\n" in text
    assert "help (unported)" in text and "Waves: 560 of kind 0, 140 of kind 2." in text
    aimed = on_one_line(text[text.index("Not reached though aimed at:"):text.index("Only the full game has:")])
    assert "the sale dialog (378)" in aimed and "New Game" not in aimed and "a duel" not in aimed
    assert "Peak memory of mingw-x64-san, runs after the first round: 93 to 100 MB." in text
    assert "91 to 92 MB." in text and "38 GB free" in text


def test_the_report_counts_the_races_and_the_duels():
    first = {"Lazy Loop": {"entered": 2, "finished": 1, "left": 1}, "a duel against 3": {"entered": 1, "died": 1}}
    text = report_of([made_up_run(1, contests=first, edition=-1), made_up_run(2, edition=1,
                      contests={"Lazy Loop": {"entered": 12, "finished": 9, "given up": 2}}, stops={"no gun in N s": 2})])
    table = text[text.index("## Races and duels"):text.index("## Coverage")]
    assert ("```\nentered  finished  left  died  given up  what\n"
            "     14        10     1     0         2  Lazy Loop\n"
            "      1         0     0     1         0  a duel against 3\n```\n\n"
            "Given up because:\n\n- no gun in N s (2 times)") in table
    assert "Trial and Full game." in text
    assert "Races and duels" in report_of([made_up_run(1)])


def test_the_report_lists_the_last_lines_of_the_hangs():
    hang = {"signature": "hang", "detail": "stopped after 400 s of real time", "exit": -15}
    text = report_of([made_up_run(n, "hang", last_line=f"sound {n} at {n * 40} ms", **hang) for n in (3, 4)]
                     + [made_up_run(5, "hang", last_line="hall: text 4", **hang)])
    assert text.startswith("# Soak night-1: 1 kind of failure") and "1. **hang** (3 runs, not played again)" in text
    assert "The last lines of their logs:\n   - sound N at N ms (2 runs)\n   - hall: text N (1 run)\n" in text


def test_the_report_of_runs_that_were_played_again():
    good = {"repeats": True, "signature": None}
    runs = [*(made_up_run(n) for n in range(1, 5)), {"run": 1, "replay": "again-0001", "difference": None, **good},
            {"run": 2, "replay": "again-0002", "difference": None, **good},
            {"run": 3, "replay": "again-0003", "repeats": False, "difference": "frames 8, not 9", "kept": "run-0003",
             "signature": soak_log.UNREPEATED}]
    text = report_of(runs)
    assert "2 runs that ended well played the same again." in on_one_line(text)
    assert ("1. **a run that ended well does not repeat** (1 run, 0 of 1 played again ended the same) Run 3: frames 8, "
            "not 9, after 7,200 s") in on_one_line(text) and "run-0003/, its replay again-0003/" in text


def test_the_headline_of_a_soak_that_did_not_play_or_was_broken_off():
    full = "the disk has 3 GB free, less than the floor of 20 GB"
    assert report_of([], HEAD | {"closed": full}).startswith(f"# Soak night-1: did not play: {full}\n")
    wrong = "the first round, run 1 (one, tree a) reached no wave: it ended well"
    text = report_of([made_up_run(1, signature="reached no wave")], HEAD | {"closed": wrong, "broken_off": True})
    assert text.startswith(f"# Soak night-1: broken off: {wrong}\n") and "1. **reached no wave** (1 run" in text


def test_the_report_of_a_soak_without_a_failure():
    text = report_of([made_up_run(n, edition=-1) for n in range(1, 5)])
    assert text.startswith("# Soak night-1: no failure\n") and "## Failures" not in text
    assert "Full game." in text and "a duel" in text


def test_the_report_says_when_one_failure_hides_the_rest():
    text = report_of([made_up_run(1), made_up_run(2, "stuck", signature="stuck: state 2"),
                      made_up_run(3, "stuck", signature="stuck: state 2")])
    assert text.splitlines()[0].endswith("; 2 of 3 runs ended at one of them, which hides what lies behind it")


def test_the_report_of_a_tool_that_was_killed_and_of_no_run():
    head = {key: HEAD[key] for key in ("name", "started", "settings", "programs")}
    text = report_of([], head | {"programs": [HEAD["programs"][0] | {"lacks": ["invariants"]}]})
    assert "0 runs, 0.0 hours of game time. 0 ended well" in text and "Ended: the tool did not write its end." in text
    assert report_of([made_up_run(1)], head).startswith("# Soak night-1: no failure\n")
    assert "It does not check the invariants." in text


def test_a_long_text_of_a_table_keeps_its_address():
    text = "ordinal 18 with x = 1 (seg10:0x7032(1, 1, row)): " + "its colours mapped " * 10 + "(ISPACE.DLL seg6:0x641c)"
    row = soak_report.table_lines(Counter({text: 3, "radar brushes (seg13:0x2dcc)": 4}))[3]
    assert row.startswith("   3  ordinal 18 with x = 1 (seg10:0x7032(1, 1, row)): its colours") and len(row) == 114
    assert row.endswith("... (ISPACE.DLL seg6:0x641c)")
    assert soak_log.shortened_before_address("x" * 300, 108) == "x" * 105 + "..."


def test_a_guard_is_told_from_an_unported_path():
    guards = soak_report.guard_texts()
    assert "a pool-5 table index outside its 11 entries" in guards and len(guards) > 100
    # Literals that stand beside each other, and a call through a routine that hands the text on.
    assert any(text.startswith("special places: ring member 41 and on") for text in guards)
    assert soak_report.is_guard("a pool-5 table index outside its 11 entries (DGROUP:0x5a4c)", guards)
    assert soak_report.is_guard("seg4:0x59bc's [bp-0x2e] unwritten: DGROUP:0x9686 = 0 (ADR 0016) (seg4:0x5c75)", guards)
    assert soak_report.is_guard("DGROUP:0x931c = -1 outside the roster: record 0 [DESIGN ADR 0014 decision 11] (seg14:0x44d)", guards)
    assert not soak_report.is_guard("radar brushes (seg13:0x2dcc)", guards)
    assert not soak_report.is_guard("the think's duel blocks (M6) (seg4:0x24f)", guards)
    assert not soak_report.is_guard("the gate goal (seg13:0x3678)", guards)


# ---- the command line

def test_the_command_line():
    options = soak.read_command_line(["a", "--runs", "3", "--presets", "mingw-x64,mingw-i686", "--seed", "9"])
    assert (options.name, options.runs, options.presets, options.seed) == ("a", 3, ["mingw-x64", "mingw-i686"], 9)
    for wrong in ([], ["../a"], ["a", "--runs", "1", "--hours", "1"], ["a", "--until", "25:00"], ["a", "--jobs", "0"],
                  ["a", "--report", "b"], ["--replay", "a", "x"], ["a", "--trees", "../x"], ["a", "--prefix", "/x"],
                  ["a", "--hours", "nan"], ["a", "--presets", "x,x"], ["a", "--races", "60", "--duels", "60"],
                  ["a", "--registration", "work/x.ini"]):
        with pytest.raises(SystemExit) as end:
            soak.read_command_line(wrong)
        assert end.value.code == 2, wrong


def test_the_next_time_of_day():
    now = time.time()
    for text in ("00:00", "06:30", "23:59"):
        at = soak.next_time(text)
        assert now < at <= now + 25 * 3600 and time.strftime("%H:%M", time.localtime(at)) == text


# ---- whole soaks of a stand-in program

# It plays a script as far as the soak can see. What it does goes by the tree: "good" ends well, "check" fails a check,
# "paths" ends with a text that has a directory of the machine, "hang" does not end and leaves a process of its own,
# "crash" ends by a signal, "flaky" ends elsewhere each time, "flood" writes without end, "nowave" does not play,
# "later" plays in the first round alone, "slow" writes a line now and then for three seconds and ends well, and "drift"
# ends well with more frames when it plays its record. A name with "old" is a build that does not know the newer words, one with
# "none" does not start.
STAND_IN = r'''#!PYTHON -I
import os, signal, subprocess, sys, time

def say(text):
    print("inspace: " + text, file=sys.stderr, flush=True)

def leave(word, code, ms, detail=""):
    say(f"debug run: {word} after {ms} ms and {ms // 28} frames, at tick {tick + ms}" + (detail and ": " + detail))
    sys.exit(code)

name = os.path.basename(sys.argv[0])
script = open("script.txt").read().splitlines()
tick = next((int(line.split()[2]) for line in script if line.startswith("set tick ")), 0)
end = next((int(line.split()[0][1:]) for line in script if line.endswith(" end") and line[0] == "@"), tick)
ms = end - tick
if "none" in name:
    sys.exit("no such library")
for number, line in enumerate(script, 1):
    if "old" in name and ("invariants" in line or "trial-day" in line or " any " in line) or " driver strategy " in line:
        leave("bad-script", 13, 0, f"line {number}: a word it does not know")
if not os.path.islink("tree"):
    leave("ended", 0, 0)
with open(os.path.join(os.environ["PIDS"], str(os.getpid())), "w"):
    pass
tree = os.path.basename(os.readlink("tree"))
say("intro: phase 0 step 0")
if tree == "nowave":
    leave("ended", 0, ms)
if tree == "later" and ms != 360000:
    sys.exit(3)
say("world: load seg9:0x22b4 wave 0: pools; kind 0, categories")
say("world: wave start seg9:0x60bc wave 1, player at (1, 2) heading 0")
if tree == "drift":
    with open("record.txt", "w") as record:
        record.write(f'open-space script 1\nset tick {tick}\n@{tick} note "driver"\n@{end} end\n')
    say("frame" if 'note "driver"' not in "\n".join(script) else "unimplemented: another (seg1:0x0)")
if ms == 360000 or tree in ("good", "drift"):
    leave("ended", 0, ms)
for beat in range(12 if tree == "slow" else 0):
    say(f"sound {beat}")
    time.sleep(0.25)
if tree == "slow":
    leave("ended", 0, ms)
with open("record.txt", "w") as record:
    record.write(f'open-space script 1\nset tick {tick}\n@{tick} note "driver"\n@{tick + 1234} check state is 9\n@99')
if tree == "check":
    leave("check-failed", 10, 1234, f"line {len(script)}: state is 1, not 9")
if tree == "flaky":
    leave("check-failed", 10, os.getpid(), "state is 1, not 8")
if tree == "paths":
    windows = "Z:" + os.environ["HOME"].replace("/", "\\")
    leave("fatal", 14, 1234, f"{windows}\\x.txt and {os.getcwd()}/INSPACE.INI are gone")
if tree == "tells":  # all that it knows of the copy, wherever it can say it
    values = [line.partition("=")[2] for line in open("INSPACE.INI").read().split("[Registration]")[1].split()]
    said = " ".join(values) + " of Nemo Nobody - The Nautilus"
    say("edition check (1): 920c -1, 11aa 1")
    say("unimplemented: the title of " + said + " (seg1:0x0)")
    say("navigation Enter: hand-over \"" + said + "\"")
    print("Error: attempt to read " + said, file=sys.stderr, flush=True)
    leave("fatal", 14, 1234, "the copy of " + said)
if tree == "crash":
    os.kill(os.getpid(), signal.SIGSEGV)
while tree == "flood":
    say("the same line " * 50)
child = subprocess.Popen(["sleep", "600"])
with open(os.path.join(os.environ["PIDS"], str(child.pid)), "w"):
    pass
time.sleep(600)
'''


@pytest.fixture(scope="module")
def field(tmp_path_factory) -> Path:
    """A work directory with the trees of the stand-in, the program and a home directory with a name."""
    root = tmp_path_factory.mktemp("soak")
    for tree in ("good", "check", "paths", "hang", "crash", "flaky", "flood", "nowave", "later", "slow", "drift", "tells"):
        (root / "work" / "soak-trees" / tree).mkdir(parents=True)
    for name in ("game", "pids", "home/mallory"):
        (root / name).mkdir(parents=True)
    for name in ("program", "old", "none"):
        (root / name).write_text(STAND_IN.replace("PYTHON", sys.executable))
        (root / name).chmod(0o755)
    return root


def command(field: Path, *words: str, program: str = "program") -> tuple[list[str], dict]:
    line = [sys.executable, "-I", str(TOOL), "--work", str(field / "work")]
    if "--replay" not in words and "--report" not in words:
        line += ["--game", str(field / "game"), "--program", str(field / program), "--keys", "100", "--floor", "0"]
    return [*line, *words], os.environ | {"PIDS": str(field / "pids"), "HOME": str(field / "home" / "mallory")}


def play(field: Path, *words: str, program: str = "program") -> tuple[int, str]:
    line, environment = command(field, *words, program=program)
    done = subprocess.run(line, env=environment, capture_output=True, text=True, timeout=120, check=False)
    assert "Traceback" not in done.stderr
    return done.returncode, done.stdout + done.stderr


def summary(field: Path, name: str) -> dict:
    return json.loads((field / "work" / "soak" / name / "summary.json").read_bytes())


def processes_left(field: Path) -> list[str]:
    """The stand-ins, and the processes that they started, which still run."""
    left = []
    for pid in os.listdir(field / "pids"):
        try:
            state = Path("/proc", pid, "stat").read_text().rpartition(")")[2].split()[0]
        except OSError:
            continue
        if state != "Z":
            left.append(pid)
    return left


@pytest.fixture(scope="module")
def played(field) -> tuple[int, str]:
    """A soak with every kind of end: two runs of each tree after the first round."""
    return play(field, "all", "--runs", "12", "--jobs", "6", "--silence", "1", "--game-hours", "1", "--seed", "3",
                "--trees", "good,check,paths,hang,crash,flaky")


def test_a_soak_reports_its_runs(field, played):
    code, said = played
    assert code == 1, said
    root = field / "work" / "soak" / "all"
    runs = [run for run in summary(field, "all")["runs"] if "replay" not in run]
    assert sorted(run["run"] for run in runs) == list(range(1, 19))
    ends = {(run["tree"], run["outcome"], run["signature"], run["repeats"]) for run in runs if not run["first"]}
    assert ends == {("good", "ended", None, None),
                    ("check", "check-failed", "check failed: state is N, not 9", True),
                    ("flaky", "check-failed", "check failed: state is N, not 8", False),
                    ("paths", "fatal", "fatal: ~/x.txt and INSPACE.INI are gone", True),
                    ("hang", "hang", "hang", True),
                    ("crash", "crash", "crash by signal 11", True)}
    text = (root / "report.md").read_text()
    assert text.startswith("# Soak all: 5 kinds of failure\n\n18 runs") and "8 ended well, 10 did not" in text
    assert "Ended: all runs are done." in text and "6 runs that ended well played the same again." in on_one_line(text)
    assert "   - world: wave start seg9:0x60bc wave N, player at (N, N) heading N (2 runs)\n" in text


def test_a_soak_keeps_what_did_not_end_well(field, played):
    root = field / "work" / "soak" / "all"
    runs = {run["run"]: run for run in summary(field, "all")["runs"] if "replay" not in run}
    kept = {path.name for path in root.iterdir() if path.is_dir()}
    failed = {f"run-{number:04}" for number, run in runs.items() if run["signature"]}
    assert failed == {name for name in kept if name.startswith("run-")} and len(failed) == 10
    assert {name.replace("run", "again") for name in failed} == {name for name in kept if name.startswith("again-")}
    assert "bin" in kept
    run = root / sorted(failed)[0]
    assert {"script.txt", "INSPACE.INI", "start", "run.log", "tree", "record.txt"} == \
        {path.name for path in run.iterdir()} - {"GAMES", "RETIRED"}  # the saved games that the run began with
    began_with = {path.relative_to(run / "start") for path in (run / "start").rglob("*") if path.is_file()}
    again = root / run.name.replace("run", "again")
    assert all((again / "start" / path).read_bytes() == (run / "start" / path).read_bytes() for path in began_with)
    assert not os.readlink(run / "tree").startswith("/")
    plan = json.loads((root / "plan.json").read_bytes())
    assert plan["soak"]["settings"]["seed"] == 3 and len(plan["runs"]) == 18


def test_a_soak_leaves_no_process(field, played):
    assert len(os.listdir(field / "pids")) > 18
    assert processes_left(field) == []


def test_a_soak_tells_nothing_of_the_machine(field, played):
    root = field / "work" / "soak" / "all"
    for name in ("plan.json", "summary.json", "report.md"):
        text = (root / name).read_text()
        assert "mallory" not in text and str(field) not in text and "/home/" not in text and "\\home\\" not in text, name
    assert "mallory" not in played[1] and str(field) not in played[1]


def test_a_kept_run_plays_again(field, played):
    runs = {run["tree"]: run["run"] for run in summary(field, "all")["runs"] if "replay" not in run and not run["first"]}
    code, said = play(field, "--replay", "all", str(runs["check"]))
    assert (code, said.splitlines()[-1]) == (0, "the same end") and "after 1.234 s" in said
    code, said = play(field, "--replay", "all", str(runs["flaky"]))
    assert (code, said.splitlines()[-1]) == (1, "another end")
    assert play(field, "--replay", "all", str(runs["good"]))[0] == 2
    assert play(field, "--replay", "all", "999") == (2, "soak.py: all has no run 999\n")
    assert play(field, "--replay", "nothing", "1")[0] == 2


def test_the_report_comes_from_the_summary_alone(field, played):
    report = field / "work" / "soak" / "all" / "report.md"
    before = report.read_text()
    report.unlink()
    assert play(field, "--report", "all") == (0, "")
    assert report.read_text() == before


def test_a_soak_does_not_write_over_another(field, played):
    code, said = play(field, "all", "--runs", "1")
    assert code == 2 and "already" in said


def test_runs_that_end_well_leave_a_summary_alone(field):
    code, said = play(field, "well", "--runs", "3", "--trees", "good")
    assert code == 0, said
    left = {path.name for path in (field / "work" / "soak" / "well").iterdir()}
    assert left == {"plan.json", "summary.json", "report.md"}
    assert summary(field, "well")["soak"]["closed"] == "all runs are done"


def test_the_time_ends_a_soak(field):
    code, said = play(field, "brief", "--hours", "0.001", "--trees", "good", "--jobs", "2")
    assert code == 0, said
    assert summary(field, "brief")["soak"]["closed"] == "the time is over" and len(summary(field, "brief")["runs"]) > 1


def test_a_first_round_without_a_wave_ends_the_soak(field):
    code, said = play(field, "wrong", "--runs", "50", "--jobs", "1", "--trees", "good,nowave")
    assert code == 2, said
    why = "the first round, run 2 (program, tree nowave) reached no wave: it ended well"
    root = field / "work" / "soak" / "wrong"
    assert summary(field, "wrong")["soak"]["closed"] == why
    assert [run["run"] for run in summary(field, "wrong")["runs"] if "replay" not in run] == [1, 2]
    assert (root / "report.md").read_text().startswith(f"# Soak wrong: broken off: {why}\n")
    assert (root / "run-0002" / "run.log").is_file() and not (root / "run-0001").exists()  # it shows why
    assert play(field, "--replay", "wrong", "2")[0] == 0


def test_the_floor_of_the_disk(field):
    code, said = play(field, "full", "--runs", "5", "--trees", "good", "--floor", "900000")
    assert code == 2 and "less than the floor of 900000 GB" in said
    assert summary(field, "full")["runs"] == []
    assert (field / "work" / "soak" / "full" / "report.md").read_text().startswith("# Soak full: did not play: the disk has ")


def test_a_program_of_an_older_build(field):
    code, said = play(field, "older", "--runs", "1", "--trees", "good", program="old")
    assert code == 0, said
    assert summary(field, "older")["soak"]["programs"][0]["lacks"] == ["invariants", "trial-day", "any"]
    assert "It does not check the invariants." in (field / "work" / "soak" / "older" / "report.md").read_text()


@pytest.mark.parametrize(("words", "program", "reason"), [
    (["--trees", "good"], "none", "the program none does not start: crash: "),
    (["--trees", "good", "--keys", "0"], "program", "has no driver strategy: --keys 100"),
    (["--trees", "good", "--checks", "no-such-file"], "program", "no-such-file cannot be read"),
    (["--trees", "good", "--scripts", "race,nothing"], "program", "there is no script nothing in tests/debug"),
])
def test_a_soak_that_cannot_begin_leaves_nothing(field, words, program, reason):
    code, said = play(field, "never", *words, program=program)
    assert code == 2 and reason in said
    assert not (field / "work" / "soak" / "never").exists()


# ---- a registered copy

SECTION = "[Registration]\r\nvidsp=31234\r\n32BitSP=-27182\r\nPDev=16180\r\n"


def name_record(text: str) -> bytes:
    """As the install step writes it (docs/re/formats.md, "Resources rewritten in place")."""
    return bytes(byte ^ (0x2A, 0x32, 0x2D)[i % 3] for i, byte in enumerate(text.encode("ascii"))).ljust(50, b"\x80")


def made_up_program(text: str) -> bytes:
    """An NE program that has only its name record, resource 143 of the type 5000."""
    header, record_at = 0x40, 0x100
    table = struct.pack("<HHHIHHHHHIH", 4, 5000 | 0x8000, 1, 0, record_at >> 4, 4, 0, 143 | 0x8000, 0, 0, 0)
    program = b"MZ".ljust(0x3C, b"\0") + struct.pack("<I", header)
    program += b"NE".ljust(0x24, b"\0") + struct.pack("<H", 0x40) + bytes(0x40 - 0x26) + table
    return program.ljust(record_at, b"\0") + name_record(text).ljust(64, b"\0")


@pytest.fixture(scope="module")
def registered(field) -> Path:
    """The INI with the section, under the work directory; the game beside it."""
    copy = field / "work" / "copy"
    copy.mkdir()
    (copy / "Inspace.exe").write_bytes(made_up_program("Nemo Nobody - The Nautilus"))
    (copy / "registration.ini").write_bytes(b"; mine\r\n[Port]\r\nScale=1\r\n" + SECTION.encode("ascii"))
    return copy / "registration.ini"


def test_the_section_and_the_name_of_a_copy(registered):
    found = soak_registration.read_registration(registered, registered.parent)
    assert found.section == SECTION.encode("ascii")
    assert set(found.words) == {"31234", "27182", "16180", "Nemo Nobody", "The Nautilus", "Nemo Nobody - The Nautilus"}
    assert "31234" not in repr(soak_registration.Registration(words=("31234",)))
    hidden = soak_registration.STAND_IN
    assert found("-27182 at 312345 of NEMO NOBODY, Nemo") == f"-{hidden} at 312345 of {hidden}, Nemo"
    assert found.of_bytes(b"\xff 16180\r\n") == b"\xff " + hidden.encode("ascii") + b"\r\n"
    ini = f"[Inner Space]\r\nA=1\r\n\r\n{SECTION}Serial=5\r\n[Port]\r\nScale=2\r\n".encode("ascii")
    assert soak_registration.without_section(ini) == b"[Inner Space]\r\nA=1\r\n\r\n[Port]\r\nScale=2\r\n"
    assert soak_registration.without_section(b"A=1\n[REGISTRATION]\nvidsp=5") == b"A=1\n"


def test_nothing_tells_what_registers_a_copy(field, registered):
    """The stand-in says all that it knows, and the soak keeps its runs, plays them again and reports them."""
    told = ["--game", str(registered.parent), "--registration", str(registered)]
    line, environment = command(field, "mine", "--runs", "2", "--trees", "tells,good", "--game-hours", "1", *told)
    assert " ".join(line).count("--game ") == 2  # the last one counts
    done = subprocess.run(line, env=environment, capture_output=True, text=True, timeout=120, check=False)
    assert done.returncode == 1, done.stderr
    code, again = play(field, "--replay", "mine", "3")
    assert (code, again.splitlines()[-1]) == (0, "the same end")
    root = field / "work" / "soak" / "mine"
    files = [path for path in root.rglob("*") if path.is_file() and not path.is_symlink() and path.parent.name != "bin"]
    assert {"plan.json", "report.md", "summary.json", "run.log", "INSPACE.INI", "script.txt"} <= {path.name for path in files}
    texts = {path.relative_to(root): path.read_bytes() for path in files} | {"said": (done.stdout + done.stderr + again).encode()}
    secrets = ("31234", "27182", "16180", "nemo", "nautilus")
    found = [(str(name), secret) for name, text in texts.items() for secret in secrets if secret.encode() in text.lower()]
    assert found == []
    assert b"[registration]" not in (root / "run-0003" / "INSPACE.INI").read_bytes().lower()
    assert b"the title of (registration)" in (root / "run-0003" / "run.log").read_bytes()  # so the run did know it
    assert soak_registration.STAND_IN in (root / "report.md").read_text()


def test_the_wrapper_of_one_run_takes_the_section_as_the_soak_does(registered):
    wrapper = (TOOL.parent / "run.sh").read_text()
    function = wrapper[wrapper.index("registration() {"):wrapper.index("\n}\n", wrapper.index("registration() {")) + 3]
    ini = f"[Inner Space]\r\nA=1\r\n{SECTION}[Port]\r\nScale=2\r\n".encode("ascii")
    for word, left in (("", SECTION.encode("ascii")), ("without", soak_registration.without_section(ini))):
        done = subprocess.run(["bash", "-c", f"{function}registration {word}"], input=ini, capture_output=True, check=True)
        assert done.stdout == left


def test_a_registration_that_cannot_be_used(field, registered):
    outside = field / "elsewhere.ini"
    outside.write_text(SECTION)
    empty = registered.with_name("empty.ini")
    empty.write_text("[Registration]\r\nvidsp=3\r\n")
    for path, reason in ((outside, "does not lie under work/"), (empty, "has no section [Registration] with"),
                         (registered.with_name("none.ini"), "cannot be read")):
        code, said = play(field, "never", "--registration", str(path), "--trees", "good")
        assert code == 2 and reason in said
        assert not (field / "work" / "soak" / "never").exists()


def test_a_copy_that_does_not_play_registered_ends_the_soak(field, play_here, monkeypatch, registered):
    def another_edition(path, clean, read=soak_log.read_log):
        facts = read(path, clean)
        facts.edition = 0
        return facts
    monkeypatch.setattr(soak, "read_log", another_edition)
    code, told = play_here("limited", "--runs", "1", "--trees", "good", "--game", str(registered.parent),
                           "--registration", str(registered))
    assert code == 2 and "did not play the registered edition" in told["soak"]["closed"]


def test_ctrl_c_stops_the_runs_and_writes_the_report(field):
    line, environment = command(field, "stopped", "--runs", "50", "--jobs", "4", "--trees", "good,hang")
    process = subprocess.Popen(line, env=environment, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try:
        root = field / "work" / "soak" / "stopped"
        until = time.monotonic() + 60
        while time.monotonic() < until and len(list(root.glob("run-*/record.txt"))) < 4:  # the hanging ones
            time.sleep(0.05)
        process.send_signal(signal.SIGINT)
        said, _ = process.communicate(timeout=60)
    finally:
        process.kill()
    assert process.returncode == 130, said
    assert "Traceback" not in said
    runs = summary(field, "stopped")["runs"]
    assert [run["outcome"] for run in runs].count("cut") == 4 and "ended" in {run["outcome"] for run in runs}
    text = (root / "report.md").read_text()
    assert "Ended: stopped by Ctrl+C." in text and "4 cut off by the tool." in on_one_line(text) and "no failure" in text
    assert processes_left(field) == []


@pytest.fixture
def play_here(field, monkeypatch):
    """Plays a soak in this process, for the bounds that take too long at their real size."""
    monkeypatch.setenv("PIDS", str(field / "pids"))

    def run(name: str, *words: str) -> tuple[int, dict]:
        return soak.main(command(field, name, *words)[0][3:]), summary(field, name)

    return run


def test_a_run_that_writes_without_end(field, play_here, monkeypatch):
    monkeypatch.setattr(soak_programs, "MOST_LOG_BYTES", 1_000_000)
    code, told = play_here("flooded", "--runs", "1", "--trees", "flood")
    run = next(run for run in told["runs"] if run["run"] == 2 and "replay" not in run)
    assert code == 1 and run["signature"].startswith('a log without end after "the same line the same line ')
    assert (field / "work" / "soak" / "flooded" / "run-0002" / "run.log").stat().st_size <= soak.KEPT_LOG_BYTES
    assert processes_left(field) == []


def test_the_bound_of_a_log_holds_while_the_tool_does_not_look(field, monkeypatch):
    monkeypatch.setenv("PIDS", str(field / "pids"))
    monkeypatch.setattr(soak_programs, "MOST_LOG_BYTES", 1_000_000)
    where = soak_files.SoakDirectory(field / "work" / "soak" / "unwatched")
    where.create()
    player = soak_programs.Player(where, field / "work" / "soak-trees", field / "game", None)
    plan = soak_plan.plan_run(settings(trees=["flood"], keys_percent=100), 9)
    job = player.play(soak_programs.Program("program", field / "program"), plan)
    end = job.collect()  # it waits for the program and does not stop it
    assert end.stopped == "log-flood" and (job.directory / "run.log").stat().st_size == 1_000_000


def test_a_run_that_goes_on_after_the_soaks_time(field, play_here, monkeypatch):
    monkeypatch.setattr(soak, "GRACE_S", -2.0)
    code, told = play_here("late", "--hours", "0.001", "--trees", "hang", "--jobs", "2")
    runs = [run for run in told["runs"] if "replay" not in run]
    assert code == 1 and [run["outcome"] for run in runs] == ["ended", "overrun", "overrun"]
    assert told["soak"]["closed"] == "the time is over" and processes_left(field) == []
    root = field / "work" / "soak" / "late"
    assert (root / "run-0002" / "script.txt").is_file() and "1 kind of failure" in (root / "report.md").read_text()


def test_a_run_that_writes_on_is_no_hang(field):
    code, said = play(field, "slow", "--runs", "1", "--trees", "slow", "--silence", "1")
    assert code == 0, said


def test_a_run_that_does_not_repeat(field, play_here, monkeypatch):
    monkeypatch.setattr(soak, "REPEAT_ONE_IN", 2)
    code, told = play_here("drifted", "--runs", "2", "--trees", "drift")
    runs = {run["run"]: run for run in told["runs"] if "replay" not in run}
    assert code == 1 and {number: run["signature"] for number, run in runs.items()} == \
        {1: soak_log.UNREPEATED, 2: soak_log.UNREPEATED, 3: None}  # the first round, and one in two after it
    assert runs[2]["detail"] == "lines {'another (seg1:0x0)': 1}, not {}"
    root = field / "work" / "soak" / "drifted"
    assert {path.name for path in root.iterdir() if path.is_dir()} == \
        {"bin", "game", "run-0001", "run-0002", "again-0001", "again-0002"}
    code, said = play(field, "--replay", "drifted", "2")
    assert (code, said.splitlines()[-1]) == (1, "another end")


def test_a_disk_that_the_runs_fill(field, play_here, monkeypatch):
    usage, looks = shutil.disk_usage(field), []

    def shrinking(_path) -> object:  # 25 GB, and 9 once runs of the second round are in play
        looks.append(None)
        full = any((field / "work" / "soak" / "filled").glob("run-0002/record.txt"))
        return usage._replace(free=9_000_000_000 if full else 25_000_000_000)

    monkeypatch.setattr(shutil, "disk_usage", shrinking)
    code, told = play_here("filled", "--runs", "9", "--trees", "hang", "--jobs", "2", "--floor", "20")
    assert looks and code == 0 and "used the disk up to 9 GB, half of the floor" in told["soak"]["closed"]
    assert {run["outcome"] for run in told["runs"]} == {"ended", "cut"} and processes_left(field) == []
    assert not list((field / "work" / "soak" / "filled").glob("run-*"))


def test_runs_that_do_not_play_end_the_soak(field, play_here):
    code, told = play_here("dead", "--runs", "50", "--trees", "later", "--jobs", "1")
    assert code == 2 and "5 runs in a row did not play; the last: crash 3 (abort)" in told["soak"]["closed"]
    assert len([run for run in told["runs"] if "replay" not in run]) == 6


# ---- the Wine prefix

def test_a_prefix_is_one_soaks_alone(tmp_path, monkeypatch):
    if not shutil.which("cmake"):
        pytest.skip("there is no CMake")
    calls = tmp_path / "calls"
    for name in ("wine", "wineserver"):
        script = tmp_path / name
        script.write_text(f'#!/bin/sh\necho "{name} $*, $WINEPREFIX, ${{DISPLAY-none}}" >>"{calls}"\n')
        script.chmod(0o755)
    monkeypatch.setenv("DISPLAY", ":0")
    directory = tmp_path / "wine-prefix"
    with soak_programs.Prefix(directory, str(tmp_path / "wine")):
        with pytest.raises(soak_files.Fault, match="another soak runs in the prefix wine-prefix"):
            with soak_programs.Prefix(directory, str(tmp_path / "wine")):
                pass
    with soak_programs.Prefix(directory, str(tmp_path / "wine")):  # it is free again, and made once
        pass
    lines = calls.read_text().splitlines()
    assert not lines[-1].startswith("wine ")
    assert [line for line in lines if not line.endswith(f", {directory}, none")] == []
    assert [line.split(",")[0] for line in lines if "wineboot" in line or " -p" in line or " -k" in line][-4:] == \
        [f"wineserver -p{soak_programs.SERVER_LINGER_S}", "wineserver -k", f"wineserver -p{soak_programs.SERVER_LINGER_S}", "wineserver -k"]
    assert sum("wineboot" in line for line in lines) == 1


def test_the_two_ways_to_start_a_run_are_the_same():
    """tools/debug/run.sh and soak_programs.py both start the program under Wine: a switch or a setting that one of them
    gets is the other's too. Its state log is run.sh's alone, and that a crash asks for no debugger is the soak's."""
    shell = (TOOL.parent / "run.sh").read_text(encoding="utf-8")
    python = (TOOL.parent / "soak_programs.py").read_text(encoding="utf-8")
    line = re.search(r'"\$wine" "\$program" (.*?) >', shell, re.DOTALL)[1]
    command = re.search(r'command = \["nice".*?\]', python, re.DOTALL)[0]
    assert set(re.findall(r"--[a-z-]+", line)) == {*re.findall(r"--[a-z-]+", command), "--state-log"}
    names = re.compile(r"WINEDLLOVERRIDES(?:=|\": )['\"]([a-z.,]+)=d['\"]")
    assert {*names.search(shell)[1].split(","), "winedbg.exe"} == set(names.search(python)[1].split(","))
    assert "WINEDEBUG:--all}" in shell and '"WINEDEBUG": "-all"' in python
    assert "unset DISPLAY WAYLAND_DISPLAY" in shell and '"DISPLAY", "WAYLAND_DISPLAY"' in python
    assert "unset IS_TEST_BRIEFING" in shell and '"IS_TEST_BRIEFING"' in python


def test_a_prefix_knows_the_processes_it_started(tmp_path):
    prefix = soak_programs.Prefix(tmp_path / "wine-prefix", str(tmp_path / "wine"))
    own = subprocess.Popen(["sleep", "60"], env=prefix.environment)
    other = subprocess.Popen(["sleep", "60"], env=prefix.environment | {"IS_SOAK": "1.1"})
    try:
        until = time.monotonic() + 10
        while prefix.processes() != {own.pid: "sleep"} and time.monotonic() < until:  # it may not have begun yet
            time.sleep(0.01)
        assert prefix.processes() == {own.pid: "sleep"}
        prefix.end_processes()
        assert own.wait(timeout=10) == -signal.SIGKILL and other.poll() is None
        assert not prefix.server_died()  # none has begun
        prefix.server_pid = other.pid
        assert prefix.server_died()  # that process is no wineserver
    finally:
        own.kill()
        other.kill()
        own.wait()
        other.wait()
