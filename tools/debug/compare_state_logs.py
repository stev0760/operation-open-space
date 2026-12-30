#!/usr/bin/env python3
"""Compare the state logs of two runs of the program (`--state-log`; src/debug/state_log.h has the format).

    python3 -I tools/debug/compare_state_logs.py A B

Prints `equal: N frames, M waves`, or the first place where the two differ: the frame, its tick and the parts of
the game's state that are not the same, then the line of each log. A log without its last line `e` is one of a run
that crashed or was stopped (a player's run has none either): that is said, and it is compared as far as it goes. A
log that stops where the other goes on differs from it.

Exit code: 0 equal, 1 different, 2 a file that cannot be read, that is no state log of this version or whose parts
are not the other's. The files are read line by line and may be anything: a foreign file, a cut-off one, one with a
line of a gigabyte.
"""
from __future__ import annotations

import argparse
import re
import sys
from collections.abc import Iterator
from dataclasses import dataclass
from itertools import zip_longest
from typing import BinaryIO

MAGIC = "open-space state log 1"
MOST_LINE_BYTES = 4096
MOST_PARTS = 256

NUMBER = r"[0-9]{1,20}"
SIGNED = r"-?[0-9]{1,20}"
DIGESTS = r"((?: [0-9a-f]{8})*)"
LINES = {
    "f": re.compile(rf"f ({NUMBER}) ({NUMBER}) ({NUMBER}){DIGESTS}"),
    "s": re.compile(rf"s ({NUMBER}) ({NUMBER}) ({NUMBER})"),
    "w": re.compile(rf"w ({SIGNED}) ({NUMBER}) ({NUMBER})((?: [a-z_]{{1,40}}={SIGNED})*){DIGESTS}"),
    "b": re.compile(rf"b ([a-z][a-z-]{{0,39}}) ({NUMBER}) ({NUMBER}) ({SIGNED}) ({SIGNED})"),
    "e": re.compile(rf"e ([a-z][a-z-]{{0,39}}) ({NUMBER}) ({NUMBER})"),
}
PARTS = re.compile(r"parts((?: [a-z_]{1,40})+)")


class Unreadable(Exception):
    """A file that is no state log this program reads; the text says where and why."""


@dataclass
class Line:
    number: int  # from 1
    kind: str    # one of LINES
    text: str
    fields: tuple[str, ...]


class Log:
    """One log, read once from its start to its end. `parts` is known at once, `complete` when `lines` has ended."""

    def __init__(self, name: str, file: BinaryIO):
        self.name = name
        self.file = file
        self.number = 0
        self.complete = False  # the line of the run's end was there
        self.broken = False    # the last line had no line end and was left out
        if self._next() != MAGIC:
            raise self.unreadable(f'the first line is not "{MAGIC}"')
        parts = PARTS.fullmatch(self._next() or "")
        if not parts:
            raise self.unreadable("not a list of parts")
        self.parts = parts[1].split()
        if len(self.parts) > MOST_PARTS or len(set(self.parts)) != len(self.parts):
            raise self.unreadable("not a list of parts")

    def unreadable(self, why: str) -> Unreadable:
        return Unreadable(f"{self.name}:{max(self.number, 1)}: {why}")

    def _next(self) -> str | None:
        """The next line without its end; None after the last one."""
        raw = self.file.readline(MOST_LINE_BYTES + 1)
        if not raw:
            return None
        self.number += 1
        if len(raw) > MOST_LINE_BYTES:
            raise self.unreadable(f"the line is longer than {MOST_LINE_BYTES} bytes")
        if not raw.endswith(b"\n"):
            self.broken = True
            return None
        if any(not 0x20 <= byte <= 0x7E for byte in raw[:-1]):
            raise self.unreadable("a byte is no printable ASCII")
        return raw[:-1].decode("ascii")

    def lines(self) -> Iterator[Line]:
        while (text := self._next()) is not None:
            if self.complete:
                raise self.unreadable("a line follows the end of the run")
            pattern = LINES.get(text[:1])
            match = pattern.fullmatch(text) if pattern else None
            if not match or (text[0] in "fw" and len(match[match.lastindex].split()) != len(self.parts)):
                raise self.unreadable("not a state log line")
            self.complete = text[0] == "e"
            yield Line(self.number, text[0], text, match.groups())

    def cut_off(self) -> str | None:
        """How the log stops, when it stops without the run's end. To ask when `lines` has ended."""
        if self.broken:
            return f"{self.name}: cut off in line {self.number}"
        return None if self.complete else f"{self.name}: cut off after line {self.number}, without the run's end"


def frame_difference(parts: list[str], a: Line, b: Line) -> str:
    """The heading of two `f` lines that are not the same."""
    frame, tick = a.fields[0], a.fields[1]
    others = [name for name, x, y in zip(("frame", "tick", "state"), a.fields, b.fields) if x != y]
    differing = [name for name, x, y in zip(parts, a.fields[3].split(), b.fields[3].split()) if x != y]
    what = others + ([f"parts {', '.join(differing)}"] if differing else [])
    return f"different at frame {frame}, tick {tick}: {', '.join(what)}"


def shown(name: str, line: Line | None) -> str:
    return f"  {name}: {line.text if line else 'no more lines'}"


def compare(a: Log, b: Log) -> tuple[bool, list[str]]:
    """Whether two logs are equal, and what to print."""
    if a.parts != b.parts:
        raise Unreadable(f"{a.name} and {b.name} do not name the same parts: {' '.join(a.parts)}; {' '.join(b.parts)}")
    counts = dict.fromkeys(LINES, 0)
    for x, y in zip_longest(a.lines(), b.lines()):
        if x and y and x.text == y.text:
            counts[x.kind] += 1
            continue
        if x and y and x.kind == y.kind == "f":
            heading = frame_difference(a.parts, x, y)
        else:
            heading = f"different at line {(x or y).number}"
        notes = [log.cut_off() for log, line in ((a, x), (b, y)) if line is None]
        return False, [heading, shown(a.name, x), shown(b.name, y), *filter(None, notes)]
    notes = filter(None, (a.cut_off(), b.cut_off()))
    return True, [*notes, f"equal: {counts['f']} frames, {counts['w']} waves"]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Compare the state logs of two runs.",
                                     epilog="Exit code: 0 equal, 1 different, 2 unreadable.")
    parser.add_argument("a", metavar="A")
    parser.add_argument("b", metavar="B")
    names = parser.parse_args(argv)
    sys.stdout.reconfigure(errors="backslashreplace")  # a file's name may be no text
    try:
        with open(names.a, "rb") as a, open(names.b, "rb") as b:
            equal, lines = compare(Log(names.a, a), Log(names.b, b))
    except Unreadable as error:
        print(error)
        return 2
    except OSError as error:
        print(f"{error.filename or 'a log'}: {error.strerror}")
        return 2
    print("\n".join(lines))
    return 0 if equal else 1


if __name__ == "__main__":
    sys.exit(main())
