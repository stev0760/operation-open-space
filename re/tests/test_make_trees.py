"""tools/debug/make_trees.py, the directory trees that the soak's games are played over: the trees from made-up
programs, and on the disk with the fixture's own where MinGW-w64 is there."""
from __future__ import annotations

import importlib.util
import json
import shutil
import struct
import subprocess
import sys
from pathlib import Path

import pytest

from conftest import REPO_ROOT

TOOL = REPO_ROOT / "tools" / "debug" / "make_trees.py"


def load_tool():
    spec = importlib.util.spec_from_file_location("make_trees", TOOL)
    module = importlib.util.module_from_spec(spec)
    sys.modules["make_trees"] = module  # its dataclasses look their module up
    spec.loader.exec_module(module)
    return module


make_trees = load_tool()
Item = make_trees.Item


def made_up_program(number: int, magic: int = 0x10B) -> bytes:
    """The headers of a program: MZ, PE, and 16 data directories, of which each holds its number."""
    fixed = 112 if magic == 0x20B else 96
    directories = b"".join(struct.pack("<II", 0x1000 + n, 8) for n in range(16))
    optional = struct.pack("<H", magic).ljust(fixed, b"\0") + directories
    coff = struct.pack("<HHIIIHH", 0x14C, 0, 0, 0, 0, len(optional), 0x0102)
    return b"MZ".ljust(0x3C, b"\0") + struct.pack("<I", 0x40) + b"PE\0\0" + coff + optional + bytes([number]) * 700


PROGRAMS = {f"D{n}/P{n}.EXE": Item(made_up_program(n)) for n in range(7)}


@pytest.fixture(scope="module")
def trees() -> dict:
    return make_trees.all_trees({"ONE.EXE": Item(b"x")}, PROGRAMS | {"EMPTY": Item()})


def directory_of(name: str) -> str:
    return name.rpartition("/")[0]


def test_the_trees_have_what_they_are_named_for(trees):
    assert list(trees) == ["small", "basic", "wide", "deep", "crowd", "vast", "odd"]
    counts = [sum(directory_of(name) == f"DIR{d:02}" for name in trees["wide"]) for d in range(1, 41)]
    assert min(counts) == 1 and max(counts) == 15 and len(trees["wide"]) == sum(counts)
    assert sum(name.startswith("CROWD/") for name in trees["crowd"]) == 600
    assert sum(item.data is None for item in trees["crowd"].values()) == 60
    levels = {tuple(name.split("/")[:depth]) for name in trees["vast"] for depth in range(1, name.count("/") + 1)}
    assert len(levels) == 588 and max(map(len, levels)) == 3 and len(trees["vast"]) == 600
    assert max(name.count("/") for name in trees["deep"]) == 8
    # The whole path of a directory, such as T:\EDGE\NAME, is of each length around the original's 100 bytes.
    lengths = {len("T:\\" + directory_of(name)) for name in trees["deep"]}
    assert set(range(95, 103)) <= lengths and max(lengths) > 115


def test_the_odd_programs(trees):
    odd = {name.rpartition("/")[2]: item.data for name, item in trees["odd"].items()}
    whole = odd["GOOD.EXE"]
    assert odd["EMPTY.EXE"] == b"" and whole.startswith(odd["HALF.EXE"]) and 0 < len(odd["HALF.EXE"]) < len(whole)
    # Entry 2 of the data directories, the resources, is gone, and no other byte.
    entry = struct.pack("<II", 0x1002, 8)
    assert whole.count(entry) == 1 and odd["NOICON.EXE"] == whole.replace(entry, bytes(8))
    library = odd["ONE.DLL"]
    assert struct.unpack_from("<H", library, 0x40 + 22)[0] == 0x2102 and len(library) == len(whole)
    assert odd["DOS.EXE"].startswith(b"MZ") and len(odd["DOS.EXE"]) == struct.unpack_from("<H", odd["DOS.EXE"], 2)[0]
    names = [name for name in odd if not name.isascii()]
    assert len(names) == 2 and max(map(len, odd)) > 200
    assert sum(item.read_only for item in trees["odd"].values()) == 2


def test_a_program_of_64_bits_loses_its_resources_too():
    program = made_up_program(3, magic=0x20B)
    entry = struct.pack("<II", 0x1002, 8)
    assert make_trees.without_icon(program) == program.replace(entry, bytes(8))
    with pytest.raises(make_trees.Fault, match="no PE file"):
        make_trees.without_icon(b"MZ" + bytes(100))


def test_every_name_fits_a_disk(trees):
    for tree in trees.values():
        for name in tree:
            assert all(part not in ("", ".", "..") and len(part.encode()) <= 255 for part in name.split("/")), name


def test_a_tree_on_the_disk(trees, tmp_path):
    for name in ("one", "two"):
        make_trees.write_tree(tmp_path / name, trees["odd"])
    assert make_trees.digest(tmp_path / "one") == make_trees.digest(tmp_path / "two")
    paths = [tmp_path / "one", *(tmp_path / "one").rglob("*")]
    assert {int(path.stat().st_mtime) for path in paths} == {make_trees.FIXED_TIME}
    assert (tmp_path / "one" / "FIXED" / "FIRST.EXE").stat().st_mode & 0o777 == 0o444
    read = make_trees.read_tree(tmp_path / "one")
    assert {name: item.data for name, item in read.items() if item.data is not None} == \
        {name: item.data for name, item in trees["odd"].items() if item.data is not None}
    (tmp_path / "one" / "GOOD.EXE").write_bytes(b"")
    assert make_trees.digest(tmp_path / "one") != make_trees.digest(tmp_path / "two")


@pytest.fixture
def stand_in(monkeypatch):
    monkeypatch.setattr(make_trees, "fixture_tree", lambda work: dict(PROGRAMS))


def test_making_them(stand_in, tmp_path, capsys):
    out = tmp_path / "work" / "soak-trees"
    assert make_trees.main(["--out", str(out), "--check"]) == 1 and not out.exists()
    assert make_trees.main(["--out", str(out)]) == 0
    made = (out / "made.json").read_bytes()
    assert make_trees.main(["--out", str(out), "--check"]) == 0
    before = (out / "wide").stat().st_ino
    assert make_trees.main(["--out", str(out)]) == 0 and (out / "wide").stat().st_ino == before  # left alone
    (out / "wide" / "DIR01" / "NEW.EXE").write_bytes(b"x")
    assert make_trees.main(["--out", str(out), "--check"]) == 1
    assert "changed since they were made: wide" in capsys.readouterr().out
    assert make_trees.main(["--out", str(out)]) == 0
    assert (out / "made.json").read_bytes() == made and not (out / "wide" / "DIR01" / "NEW.EXE").exists()
    assert {path.name for path in out.parent.iterdir()} == {"soak-trees", "soak-trees.lock"}


def test_trees_of_another_version_are_made_again(stand_in, tmp_path):
    out = tmp_path / "trees"
    assert make_trees.main(["--out", str(out)]) == 0
    made = json.loads((out / "made.json").read_text())
    (out / "made.json").write_text(json.dumps(made | {"version": 0}))
    assert make_trees.main(["--out", str(out)]) == 0
    assert json.loads((out / "made.json").read_text()) == made


@pytest.mark.parametrize("content", [None, b"", b"\xff\0", b"[]", b'{"version": 1}'])
def test_a_directory_of_somebody_else_stays(stand_in, tmp_path, capsys, content):
    out = tmp_path / "trees"
    out.mkdir()
    (out / "mine.txt").write_text("x")
    if content is not None:
        (out / "made.json").write_bytes(content)
    assert make_trees.main(["--out", str(out)]) == 2
    assert "was not made by this program" in capsys.readouterr().err
    assert (out / "mine.txt").read_text() == "x"
    assert {path.name for path in tmp_path.iterdir()} == {"trees", "trees.lock"}


def test_a_fixture_that_cannot_be_built_leaves_nothing(tmp_path, monkeypatch, capsys):
    def fails(work: Path) -> dict:
        raise make_trees.Fault("the fixture's programs cannot be built: no compiler")
    monkeypatch.setattr(make_trees, "fixture_tree", fails)
    assert make_trees.main(["--out", str(tmp_path / "trees")]) == 2
    assert "no compiler" in capsys.readouterr().err
    assert {path.name for path in tmp_path.iterdir()} == {"trees.lock"}


def test_the_real_trees_are_equal_byte_for_byte(tmp_path):
    if not shutil.which("i686-w64-mingw32-gcc") or not shutil.which("i686-w64-mingw32-windres"):
        pytest.skip("there is no MinGW-w64 GCC")
    for name in ("one", "two"):
        done = subprocess.run([sys.executable, "-I", str(TOOL), "--out", str(tmp_path / name)], capture_output=True,
                              text=True, timeout=300, check=False)
        assert (done.returncode, done.stderr) == (0, "")
    assert (tmp_path / "one" / "made.json").read_bytes() == (tmp_path / "two" / "made.json").read_bytes()
    small = {path.name for path in (tmp_path / "one" / "small").rglob("*.EXE")}
    assert small == {path.name for path in (REPO_ROOT / "tests" / "debug" / "tree").rglob("*.EXE")}
