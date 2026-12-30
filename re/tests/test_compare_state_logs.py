"""tools/debug/compare_state_logs.py, the comparison of two runs' state logs, on made-up logs. The program writes
the format in src/debug/state_log.cpp, whose lines tests/test_debug_state_log.cpp holds byte for byte."""
from __future__ import annotations

import subprocess
import sys
from pathlib import Path

import pytest

from conftest import REPO_ROOT

TOOL = REPO_ROOT / "tools" / "debug" / "compare_state_logs.py"
MAGIC = "open-space state log 1"
PARTS = "parts random objects ships"


def frame(n: int, tick: int, *digests: int, state: int = 1) -> str:
    return " ".join(["f", str(n), str(tick), str(state), *(f"{d:08x}" for d in digests)])


# A run of three frames in one wave.
RUN = [
    MAGIC,
    PARTS,
    "s 1000 0 1",
    frame(1, 1027, 1, 2, 3),
    frame(2, 1054, 4, 5, 6),
    frame(3, 1081, 7, 8, 0xFFFFFFFF, state=2),
    "s 1081 1 2",
    "w 3 1081 3 seconds=61 score=30000 credit=-150 00000007 00000008 ffffffff",
    "e ended 1090 3",
]


@pytest.fixture
def run(tmp_path: Path):
    """Compares two logs, each a list of lines or bytes, and gives the exit code and the output, in which the
    files are called A and B."""

    def compare(a: list[str] | bytes, b: list[str] | bytes) -> tuple[int, str]:
        for name, log in (("A", a), ("B", b)):
            data = log if isinstance(log, bytes) else "".join(line + "\n" for line in log).encode("ascii")
            (tmp_path / name).write_bytes(data)
        done = subprocess.run([sys.executable, "-I", str(TOOL), "A", "B"], cwd=tmp_path, capture_output=True, text=True,
                              timeout=60, check=False)
        assert done.stderr == ""
        return done.returncode, done.stdout

    return compare


def with_line(at: int, text: str) -> list[str]:
    """RUN with its line `at`, counted from 1, replaced."""
    return [*RUN[: at - 1], text, *RUN[at:]]


def test_equal(run):
    assert run(RUN, RUN) == (0, "equal: 3 frames, 1 waves\n")


def test_the_first_frame_and_its_parts(run):
    other = with_line(5, frame(2, 1054, 4, 0, 0))
    other[5] = frame(3, 1081, 0, 0, 0)  # a later difference is not told
    assert run(RUN, other) == (1, "different at frame 2, tick 1054: parts objects, ships\n"
                                  "  A: f 2 1054 1 00000004 00000005 00000006\n"
                                  "  B: f 2 1054 1 00000004 00000000 00000000\n")


def test_a_frame_at_another_tick_or_state(run):
    code, out = run(RUN, with_line(5, frame(2, 1055, 4, 5, 6, state=2)))
    assert (code, out.splitlines()[0]) == (1, "different at frame 2, tick 1054: tick, state")
    code, out = run(RUN, with_line(5, frame(7, 1054, 0, 5, 6)))
    assert (code, out.splitlines()[0]) == (1, "different at frame 2, tick 1054: frame, parts random")


@pytest.mark.parametrize(("at", "text"), [
    (3, "s 1001 0 1"),
    (8, "w 3 1081 3 seconds=61 score=30001 credit=-150 00000007 00000008 ffffffff"),
    (9, "e stuck 1090 3"),
    (6, "s 1081 1 2"),
])
def test_another_kind_of_line(run, at, text):
    assert run(RUN, with_line(at, text)) == (1, f"different at line {at}\n  A: {RUN[at - 1]}\n  B: {text}\n")


def test_an_invariant_that_did_not_hold(run):
    broken = [*RUN[:7], "b ship-systems 1081 3 14 2", "e broken 1081 3"]
    assert run(broken, broken) == (0, "equal: 3 frames, 0 waves\n")
    other = [*broken[:7], "b roster-size 1081 3 -1 -1", broken[8]]
    assert run(broken, other) == (1, f"different at line 8\n  A: {broken[7]}\n  B: {other[7]}\n")


def test_a_missing_line(run):
    code, out = run(RUN, [*RUN[:4], *RUN[5:]])
    assert (code, out.splitlines()[0]) == (1, "different at frame 2, tick 1054: frame, tick, state, parts random, objects, ships")


def test_a_log_that_was_cut_off(run):
    # Both at one place: equal as far as they go.
    assert run(RUN[:-1], RUN[:-1]) == (0, "A: cut off after line 8, without the run's end\n"
                                          "B: cut off after line 8, without the run's end\n"
                                          "equal: 3 frames, 1 waves\n")
    # One stops before the other.
    assert run(RUN[:6], RUN) == (1, "different at line 7\n  A: no more lines\n  B: s 1081 1 2\n"
                                    "A: cut off after line 6, without the run's end\n")
    # In the middle of a line, which is left out.
    text = "".join(line + "\n" for line in RUN[:6]).encode("ascii")
    assert run(RUN, text[:-5]) == (1, f"different at line 6\n  A: {RUN[5]}\n  B: no more lines\nB: cut off in line 6\n")
    assert run(text[:-5], text[:-5]) == (0, "A: cut off in line 6\nB: cut off in line 6\nequal: 2 frames, 0 waves\n")


def test_a_log_of_the_head_alone(run):
    code, out = run(RUN[:2], RUN[:2])
    assert (code, out.splitlines()[-1]) == (0, "equal: 0 frames, 0 waves")


HEAD = f"{MAGIC}\n{PARTS}\n".encode("ascii")


@pytest.mark.parametrize(("log", "said"), [
    (b"", f'1: the first line is not "{MAGIC}"'),
    (b"open-space state log 1", f'1: the first line is not "{MAGIC}"'),
    (b"open-space state log 2\n" + PARTS.encode("ascii") + b"\n", f'1: the first line is not "{MAGIC}"'),
    (b"MZ\x90\x00\x03\x00\x00\x00", f'1: the first line is not "{MAGIC}"'),
    (b"MZ\x90\x00\n\x00\x00", "1: a byte is no printable ASCII"),
    (bytes(range(256)) * 64, "1: a byte is no printable ASCII"),
    (b"x" * 10_000_000, "1: the line is longer than 4096 bytes"),
    (MAGIC.encode("ascii") + b"\n", "1: not a list of parts"),
    (MAGIC.encode("ascii") + b"\nparts\n", "2: not a list of parts"),
    (MAGIC.encode("ascii") + b"\nparts a b a\n", "2: not a list of parts"),
    (MAGIC.encode("ascii") + b"\r\n", "1: a byte is no printable ASCII"),
    (HEAD + b"x 1 2\n", "3: not a state log line"),
    (HEAD + b"\n", "3: not a state log line"),
    (HEAD + b"f 1 1027 1 00000001 00000002\n", "3: not a state log line"),
    (HEAD + b"f 1 1027 1 00000001 00000002 00000003 00000004\n", "3: not a state log line"),
    (HEAD + b"f 1 1027 1 00000001 00000002 0000000G\n", "3: not a state log line"),
    (HEAD + b"f 1 1027 1 00000001 00000002 00000003 \n", "3: not a state log line"),
    (HEAD + b"f -1 1027 1 00000001 00000002 00000003\n", "3: not a state log line"),
    (HEAD + b"f " + b"9" * 4000 + b" 1 1 00000001 00000002 00000003\n", "3: not a state log line"),
    (HEAD + b"s 1 2\n", "3: not a state log line"),
    (HEAD + b"b ship-systems 1 2 14\n", "3: not a state log line"),
    (HEAD + b"w 1 2 3 seconds 00000001 00000002 00000003\n", "3: not a state log line"),
    (HEAD + b"e ended 1 2\ns 1 0 1\n", "4: a line follows the end of the run"),
    (HEAD + b"s 1 0 1\n" + b"f" * 10_000_000 + b"\n", "4: the line is longer than 4096 bytes"),
    (HEAD + b"s 1 0 1\ns 1 0 \x00\n", "4: a byte is no printable ASCII"),
], ids=lambda value: value if isinstance(value, str) else f"{len(value)} bytes")
def test_a_file_that_is_no_state_log(run, log, said):
    assert run(log, log) == (2, f"A:{said}\n")


def test_the_other_file_is_no_state_log(run):
    assert run(RUN, with_line(6, "f 3 what")) == (2, "B:6: not a state log line\n")


def test_other_parts(run):
    assert run([MAGIC, "parts a b"], [MAGIC, "parts a c"]) == (2, "A and B do not name the same parts: a b; a c\n")


def test_a_file_that_is_not_there(tmp_path):
    def exit_and_output(*names: str) -> tuple[int, str]:
        done = subprocess.run([sys.executable, "-I", str(TOOL), *names], cwd=tmp_path, capture_output=True, text=True,
                              timeout=60, check=False)
        return done.returncode, done.stdout

    (tmp_path / "log").write_text("".join(line + "\n" for line in RUN), encoding="ascii")
    (tmp_path / "directory").mkdir()
    assert exit_and_output("log", "none") == (2, "none: No such file or directory\n")
    assert exit_and_output("directory", "log") == (2, "directory: Is a directory\n")
    assert exit_and_output("\udcff", "log") == (2, "\\udcff: No such file or directory\n")  # a name that is no text
    assert exit_and_output("log")[0] == 2
    assert exit_and_output("log", "log") == (0, "equal: 3 frames, 1 waves\n")
