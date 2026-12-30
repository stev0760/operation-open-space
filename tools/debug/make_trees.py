#!/usr/bin/env python3
"""Make the directory trees that the soak's games are played over (tools/debug/soak.py).

    python3 -I tools/debug/make_trees.py [--out DIR] [--check]

The Navigation window walks a tree, and a wave takes its icons from the programs of one directory, so another
tree is another game:

    small   the tree of the tests, tests/debug/tree
    basic   the oracle's fixture, seven programs with ten icons (oracle/fixtures/make_fixtures.py)
    wide    40 directories of 1 to 15 programs
    deep    directories in directories, up to and past the 100 bytes of the original's path (ADR 0012)
    crowd   one directory of 600 programs, and 60 without any
    vast    588 directories, three deep, of one or two programs and of none
    odd     programs that are empty, cut off, without an icon or no program at all; libraries; long names
            and names that are not ASCII; files that cannot be written

Writes DIR/NAME (default work/soak-trees), about 26 MB together, with one fixed time on everything, so that two
makings are equal byte for byte, and DIR/made.json with a digest of each. Trees that are there and as they were
made are left alone, and trees that are not are made again. DIR is never written over when it was not made here.
Needs i686-w64-mingw32-gcc and windres.

--check makes nothing and says whether the trees are as they were made.

Exit code: 0 the trees are there, 1 with --check when they are not, 2 when they cannot be made.
"""
from __future__ import annotations

import argparse
import fcntl
import hashlib
import importlib.util
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIXED_TIME = 965822400  # 2000-08-09 12:00:00 UTC, as oracle/fixtures/make_fixtures.py has it
VERSION = 3             # goes up with a change of the trees, so that the ones on disk are made again
MADE = "made.json"

# The original keeps a path in 100 bytes (ADR 0012 decision 3); the directories of `deep`'s EDGE stand around it.
PATH_BYTES = 100


class Fault(Exception):
    """The trees cannot be made; the text says why."""


@dataclass(frozen=True)
class Item:
    data: bytes | None = None  # None: a directory
    read_only: bool = False


# A tree: the path of each file, and of each directory that would else not be there, with "/" between the names.
Tree = dict[str, Item]


# ---- the bytes

def pe_header(data: bytes) -> int:
    """Where the PE header of a program stands."""
    at = struct.unpack_from("<I", data, 0x3C)[0]
    if data[:2] != b"MZ" or data[at:at + 4] != b"PE\0\0":
        raise Fault("a program of the fixture is no PE file")
    return at


def without_icon(data: bytes) -> bytes:
    """The program with no resources: entry 2 of its data directories is 0."""
    optional = pe_header(data) + 24
    wide = struct.unpack_from("<H", data, optional)[0] == 0x20B
    entry = optional + (112 if wide else 96) + 2 * 8
    return data[:entry] + bytes(8) + data[entry + 8:]


def as_library(data: bytes) -> bytes:
    """The program with the mark of a DLL in its characteristics."""
    at = pe_header(data) + 22
    flags = struct.unpack_from("<H", data, at)[0] | 0x2000
    return data[:at] + struct.pack("<H", flags) + data[at + 2:]


def dos_program() -> bytes:
    """A program of DOS: a header, and an exit with code 0. It has no newer header behind it."""
    code = b"\xb8\x00\x4c\xcd\x21"
    header = struct.pack("<2sHHHHHHHHHHHHH", b"MZ", 32 + len(code), 1, 0, 2, 16, 0xFFFF, 0, 256, 0, 0, 0, 28, 0)
    return header.ljust(32, b"\0") + code


# ---- the trees

def wide(programs: list[bytes]) -> Tree:
    tree: Tree = {}
    for d in range(1, 41):
        for p in range(1, 2 + d * 7 % 15):
            tree[f"DIR{d:02}/P{d:02}{p:02}.EXE"] = Item(programs[(d * 3 + p) % len(programs)])
    return tree


def deep(programs: list[bytes]) -> Tree:
    tree: Tree = {}
    short = long = ""
    for level in range(1, 9):
        short += f"LEVEL{level}/"
        long += f"A_LONGER_NAME{level}/"
        tree[f"{short}SHORT{level}.EXE"] = Item(programs[level % len(programs)])
        tree[f"{long}LONG{level}.EXE"] = Item(programs[(level + 3) % len(programs)])
    # Directories whose whole path, such as T:\EDGE\NAME, is of each length around the bound.
    parent = r"T:\EDGE" + "\\"
    for length in range(PATH_BYTES - 16, PATH_BYTES + 3):
        name = f"TO{length:03}".ljust(length - len(parent), "_")
        tree[f"EDGE/{name}/EDGE{length:03}.EXE"] = Item(programs[length % len(programs)])
    return tree


def crowd(programs: list[bytes]) -> Tree:
    tree: Tree = {f"CROWD/P{p:03}.EXE": Item(programs[p % len(programs)]) for p in range(1, 601)}
    tree.update({f"NONE{d:02}": Item() for d in range(1, 61)})
    return tree


def vast(programs: list[bytes]) -> Tree:
    tree: Tree = {}
    for a in range(1, 13):
        for b in range(1, 9):
            if b % 3 == 0:  # the others hold directories alone
                tree[f"A{a:02}/B{b}/MIDDLE.EXE"] = Item(programs[(a + b) % len(programs)])
            for c in range(1, 6):
                for p in range(1, 3 if c == 5 else 2):
                    tree[f"A{a:02}/B{b}/C{c}/P{p}.EXE"] = Item(programs[(a * b + c + p) % len(programs)])
    return tree


def odd(programs: list[bytes]) -> Tree:
    whole = programs[0]
    return {
        "GOOD.EXE": Item(whole),
        "BROKEN/EMPTY.EXE": Item(b""),
        "BROKEN/ONEBYTE.EXE": Item(b"M"),
        "BROKEN/HEAD.EXE": Item(whole[:0x3C]),
        "BROKEN/HALF.EXE": Item(whole[:len(whole) // 2]),
        "BROKEN/FAR.EXE": Item(whole[:0x3C] + b"\xf0\xff\xff\x7f" + whole[0x40:]),
        "BROKEN/NOICON.EXE": Item(without_icon(whole)),
        "BROKEN/TEXT.EXE": Item(b"This is no program.\r\n" * 40),
        "BROKEN/DOS.EXE": Item(dos_program()),
        "ONLYBAD/EMPTY.EXE": Item(b""),
        "ONLYBAD/TEXT.EXE": Item(b"no program"),
        "LIBS/ONE.DLL": Item(as_library(programs[1])),
        "LIBS/TWO.DLL": Item(as_library(programs[2])),
        "LIBS/EMPTY.DLL": Item(b""),
        "MIXED/PROGRAM.EXE": Item(programs[3 % len(programs)]),
        "MIXED/LIBRARY.DLL": Item(as_library(programs[4 % len(programs)])),
        "MIXED/README.TXT": Item(b"A text beside a program.\r\n"),
        "NAMES/a program with a long name.exe": Item(programs[1]),
        "NAMES/two.points.in.it.exe": Item(programs[2]),
        "NAMES/" + "long" * 50 + ".exe": Item(programs[3 % len(programs)]),
        "NAMES/\u00dcbergr\u00f6\u00dfe.exe": Item(programs[4 % len(programs)]),
        "NAMES/\u65e5\u672c\u8a9e.exe": Item(programs[5 % len(programs)]),
        "NAMES/percent %s %d %n.exe": Item(programs[6 % len(programs)]),
        "caf\u00e9 & \u0416/one.exe": Item(programs[1]),
        "A directory with a long name/one.exe": Item(programs[2]),
        "PROGRAM.EXE": Item(),  # a directory
        "PROGRAM.EXE/INSIDE.EXE": Item(programs[3 % len(programs)]),
        "FIXED/FIRST.EXE": Item(programs[5 % len(programs)], read_only=True),
        "FIXED/SECOND.EXE": Item(programs[6 % len(programs)], read_only=True),
    }


def read_tree(root: Path) -> Tree:
    """The files and directories under `root`."""
    tree: Tree = {}
    for path in sorted(root.rglob("*")):
        name = path.relative_to(root).as_posix()
        tree[name] = Item() if path.is_dir() else Item(path.read_bytes())
    return tree


def all_trees(small: Tree, basic: Tree) -> dict[str, Tree]:
    programs = [item.data for _name, item in sorted(basic.items()) if item.data]
    if len(programs) < 5:
        raise Fault("the fixture has fewer than five programs")
    return {"small": small, "basic": basic, "wide": wide(programs), "deep": deep(programs), "crowd": crowd(programs),
            "vast": vast(programs), "odd": odd(programs)}


# ---- on the disk

def write_tree(root: Path, tree: Mapping[str, Item]) -> None:
    """Writes a tree into the new directory `root`, with the fixed time on everything."""
    root.mkdir()
    for name, item in tree.items():
        path = root / name
        if item.data is None:
            path.mkdir(parents=True, exist_ok=True)
            continue
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(item.data)
        path.chmod(0o444 if item.read_only else 0o644)
    # A directory's time changes with its files, so the deepest come first.
    for path in sorted(root.rglob("*"), key=lambda p: -len(p.parts)):
        if path.is_dir():
            path.chmod(0o755)
        os.utime(path, (FIXED_TIME, FIXED_TIME))
    os.utime(root, (FIXED_TIME, FIXED_TIME))


def digest(root: Path) -> str:
    """A digest of the names, kinds, times and bytes under `root`."""
    total = hashlib.sha256()
    for path in sorted(root.rglob("*")):
        info = path.lstat()
        kind = "d" if path.is_dir() else "f"
        name = path.relative_to(root).as_posix()
        total.update(f"{kind} {name} {int(info.st_mtime)} {info.st_mode & 0o777:o}\n".encode())
        if kind == "f":
            total.update(hashlib.sha256(path.read_bytes()).digest())
    return total.hexdigest()


def read_made(out: Path) -> dict | None:
    """What made.json of `out` says; None when `out` was not made here."""
    try:
        made = json.loads((out / MADE).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    good = isinstance(made, dict) and isinstance(made.get("version"), int) and isinstance(made.get("trees"), dict)
    return made if good else None


def fault_of(out: Path) -> str | None:
    """What is not as it was made, or None."""
    if not out.is_dir():
        return "there are no trees"
    made = read_made(out)
    if made is None:
        return f"there is no {MADE} that can be read"
    if made["version"] != VERSION:
        return "the trees are of another version"
    changed = [name for name, was in made["trees"].items() if not (out / name).is_dir() or digest(out / name) != was]
    return f"changed since they were made: {', '.join(changed)}" if changed else None


def fixture_tree(work: Path) -> Tree:
    """The oracle's fixture `basic`, built in the scratch directory `work`."""
    source = ROOT / "oracle" / "fixtures" / "make_fixtures.py"
    spec = importlib.util.spec_from_file_location("make_fixtures", source)
    fixtures = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(fixtures)
    try:
        return read_tree(fixtures.build_tree(work, "basic"))
    except (OSError, subprocess.SubprocessError, SystemExit) as error:
        raise Fault(f"the fixture's programs cannot be built: {error}") from error


def make(out: Path) -> None:
    """Makes the trees in `out`, in place of the ones made here before."""
    if out.exists() and read_made(out) is None:
        raise Fault(f"{out.name} is there and was not made by this program")
    # Beside `out`, so that the finished trees come there in one step.
    scratch = Path(tempfile.mkdtemp(prefix=f"{out.name}.", dir=out.parent))
    try:
        fresh = scratch / "new"
        fresh.mkdir()
        trees = all_trees(read_tree(ROOT / "tests" / "debug" / "tree"), fixture_tree(scratch))
        for name, tree in trees.items():
            write_tree(fresh / name, tree)
        made = {"version": VERSION, "trees": {name: digest(fresh / name) for name in trees}}
        (fresh / MADE).write_text(json.dumps(made, indent=1) + "\n", encoding="utf-8")
        if out.exists():
            out.rename(scratch / "old")
        fresh.rename(out)
    finally:
        shutil.rmtree(scratch)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Make the directory trees of the soak.",
                                     epilog="Exit code: 0 the trees are there, 1 --check found them missing or "
                                            "changed, 2 they cannot be made.")
    parser.add_argument("--out", type=Path, default=ROOT / "work" / "soak-trees", metavar="DIR")
    parser.add_argument("--check", action="store_true", help="make nothing, say whether they are as they were made")
    options = parser.parse_args(argv)
    out = options.out.absolute()
    try:
        if options.check:
            fault = fault_of(out)
            print(fault or "the trees are as they were made")
            return 1 if fault else 0
        out.parent.mkdir(parents=True, exist_ok=True)
        # Two soaks that start together: the second finds the trees of the first.
        with open(out.parent / f"{out.name}.lock", "w", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            fault = fault_of(out)
            if fault:
                make(out)
        print(f"{fault}: made" if fault else "the trees are as they were made")
        return 0
    except Fault as error:
        print(f"make_trees.py: {error}", file=sys.stderr)
    except OSError as error:
        print(f"make_trees.py: {error.strerror}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
