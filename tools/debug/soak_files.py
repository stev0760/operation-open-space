"""The directory of a soak and its files (tools/debug/soak.py): the lists of runs, what is kept of a log, and that
nothing is removed but what the soak made."""
from __future__ import annotations

import json
import os
import shutil
from collections.abc import Callable, Iterable, Iterator
from pathlib import Path

from soak_log import CRASH, MOST_LINE_BYTES, TRACE_LINE


GAME_LINK, REGISTRATION_LINK = "game", "registration"


class Fault(Exception):
    """The soak cannot go on; the text says why."""


# ---- the files

class RunList:
    """A JSON file {"soak": HEAD, "runs": [...]} with one line per run, which grows by a line without being written
    anew. It is whole after every line; one that was cut off is read up to there."""
    TAIL = b"\n]}\n"

    def __init__(self, path: Path, head: dict):
        self.path = path
        self.empty = True
        path.write_bytes(self.head_line(head) + self.TAIL)

    @staticmethod
    def head_line(head: dict) -> bytes:
        return b'{"soak": ' + json.dumps(head).encode("ascii") + b',\n"runs": ['

    def add(self, run: dict) -> None:
        with open(self.path, "r+b") as file:
            file.seek(-len(self.TAIL), os.SEEK_END)
            file.write((b"\n" if self.empty else b",\n") + json.dumps(run).encode("ascii") + self.TAIL)
        self.empty = False

    def finish(self, head: dict, runs: Iterable[dict]) -> None:
        """Writes the file anew. `runs` may read the old one."""
        fresh = self.path.with_name(self.path.name + ".new")
        with open(fresh, "wb") as file:
            file.write(self.head_line(head))
            for i, run in enumerate(runs):
                file.write((b",\n" if i else b"\n") + json.dumps(run).encode("ascii"))
            file.write(self.TAIL)
        fresh.replace(self.path)

    @staticmethod
    def read(path: Path) -> tuple[dict, Iterator[dict]]:
        """The head and the runs. Fault for a file that is none of these."""
        def runs() -> Iterator[dict]:
            with open(path, "rb") as file:
                for number, line in enumerate(file):
                    try:
                        run = json.loads(line.rstrip(b",\n")) if number > 1 and line.startswith(b"{") else None
                    except ValueError:
                        continue
                    if isinstance(run, dict) and isinstance(run.get("run"), int):
                        yield run
        try:
            with open(path, "rb") as file:
                head = dict(json.loads(file.readline().rstrip(b",\n") + b"}")["soak"])
        except OSError as error:
            raise Fault(f"{path.parent.name}/{path.name}: {error.strerror}") from error
        except (ValueError, KeyError, TypeError) as error:
            raise Fault(f"{path.parent.name}/{path.name} is no summary of a soak") from error
        return head, runs()


class SoakDirectory:
    """work/soak/NAME. It removes a directory only if it made it, right under itself."""

    def __init__(self, root: Path):
        self.root = root
        self.made: set[Path] = set()

    def create(self) -> None:
        self.root.parent.mkdir(parents=True, exist_ok=True)
        try:
            self.root.mkdir()
        except FileExistsError:
            raise Fault(f"there is a soak or a run {self.root.name} already: give another name, or remove it") from None

    def make(self, name: str) -> Path:
        path = self.root / name
        path.mkdir()
        self.made.add(path)
        return path

    def make_next(self, name: str) -> Path:
        """`name`, or the first of NAME-2, NAME-3, ... that is free."""
        number = 1
        while True:
            try:
                return self.make(name if number == 1 else f"{name}-{number}")
            except FileExistsError:
                number += 1

    def link_game(self, game: Path, registration: Path | None) -> None:
        """Notes where the game's files and the INI with their registration are, for the replays: as links, as no text
        of the soak names a directory."""
        (self.root / GAME_LINK).symlink_to(game)
        if registration is not None:
            (self.root / REGISTRATION_LINK).symlink_to(registration)

    def unlink_game(self) -> None:
        for name in (GAME_LINK, REGISTRATION_LINK):
            if (self.root / name).is_symlink():
                (self.root / name).unlink()

    def remove(self, path: Path) -> None:
        inside = path.parent == self.root and not path.is_symlink() and path.resolve().parent == self.root.resolve()
        if path not in self.made or not inside:
            raise Fault(f"refused to remove {path.name}: this soak did not make it")
        shutil.rmtree(path)  # it unlinks a symbolic link in there and does not follow it
        self.made.discard(path)

    def give_up(self) -> None:
        """Leaves nothing of a soak that did not begin. One that has a plan stays."""
        if not (self.root / "plan.json").exists():
            for path in list(self.made):
                self.remove(path)
            self.unlink_game()
            self.root.rmdir()


def trim_log(path: Path, most: int, hide: Callable[[bytes], bytes] = bytes) -> None:
    """Keeps the last `most` bytes of a log from a line's start on. Of Wine's trace of exceptions, only the last one
    of the machine's and what follows it. `hide` takes out of a line what no file may keep (soak_registration.py)."""
    fresh = path.with_name("run.log.new")
    crash: list[bytes] = []
    try:
        with open(path, "rb") as log, open(fresh, "wb") as kept:
            while line := log.readline(MOST_LINE_BYTES):
                if not TRACE_LINE.match(line):
                    kept.write(hide(line))
                elif CRASH.search(line.decode("latin-1")):
                    crash = [line]
                elif crash and len(crash) < 20:
                    crash.append(line)
            kept.writelines(crash)
        with open(fresh, "r+b") as kept:
            size = os.fstat(kept.fileno()).st_size
            if size > most:
                kept.seek(size - most)
                tail = kept.read().partition(b"\n")[2]
                kept.seek(0)
                kept.write(tail)
                kept.truncate()
        fresh.replace(path)
    except FileNotFoundError:
        pass  # Ignored: the run did not come as far as a log.
