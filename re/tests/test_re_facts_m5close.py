"""Mechanical facts of the M5 closing reading round (work/world/m5close/: verify-setup.md, verify-shell.md,
read-texts.md and read-paint.md): the briefing entry and the wave's set-up (docs/re/world.md "Wave set-up", ships.md),
the debriefing's revenge and grudge lines (core.md, teams.md), the writers of the repaint flag, the key hold, the
relayout flag and the player's-game word (shell.md, globals.md, hazards.md) and the glint (world.md).

The listing model, the fixtures and the helpers come from test_re_facts.py, test_re_facts_m4s7.py and
test_re_facts_m5s5.py. The byte facts are data-driven: ``"segN:0xOFF  hex bytes"``; a single address needs the bytes
there, a range needs them somewhere in it. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import struct

import pytest

from test_re_facts import (  # noqa: F401  (ins, isp, dgroup and master are pytest fixtures)
    A, _eng, dgroup, ins, isp, master, unpacked_seg,
)
from test_re_facts_m4s7 import _bytes_fact, _facts
from test_re_facts_m5s5 import _dg


BYTES = _facts("""
seg13:0x29 ff 06 4e 13 83 3e 4e 13 64 7e 06 c7 06 4e 13 00 00
seg9:0x5d14 9a a4 0b
seg9:0x5d19 c7 06 f4 90 03 00 9a 0e 17
seg9:0x5dba c7 06 96 94 01 00 66 2b c0 66 a3 6c 66 a3 a6 93 a3 30 91 a3 66 96 a3 3a 91 a3 3c 91 a3 5e 96 a3 1a 95
seg9:0x5ddc a3 16 10 a3 46 91 a3 48 91 a3 34 94
seg9:0x5e43 33 c0 a3 82 96 a3 80 96 66 2b c9 66 89 0e 04 8e 66 89 0e 00 8e
seg9:0x6987 a1 34 91 a3 78 93
seg9:0x608d c7 06 34 91 00 00
seg9:0x60a7 c7 06 34 91 00 00
seg9:0x5e5d e8 c4 07
seg9:0x60ce 1e 68 30 86 1e 68 f5 09
seg9:0x685e a3 50 1e 89 16 52 1e
seg9:0x8d6c 66 05 f4 01 00 00 66 a3 3c 18
seg7:0x11e0 a1 ea 90 99 2b c2 d1 f8 26 89 00 a1 ec 90 99 2b c2 d1 f8
seg14:0x13e4 b0 01 69 5e 06 5a 01 88 87 3d 71 88 87 3c 71
seg16:0x3621 c6 84 3c 71 00
seg14:0xa 81 ec 04 01
seg11:0x2398 81 ec f2 00
seg14:0xde5 a1 b2 95 39 06 b4 95 0f 8e
seg14:0x8ce c7 06 b2 95 48 f4
seg6:0x146f c7 46 06 0b 30
seg12:0x218e 8b 5e e4
seg12:0x21c9 53
seg6:0x8973 83 3e bc 95 00
seg9:0x6a20 83 3e bc 95 00
seg11:0xb050 c7 06 34 91 01 00
seg10:0x840c 83 7e 06 05
seg10:0x844a c7 06 64 8f 00 00
seg9:0xd79 6a 01
seg6:0x5d9c 6a 01
seg13:0x558d b9 2b 00
seg13:0x55cb b9 2b 00
seg13:0x5597 66 c7 84 40 6e 00 ff ff 00
seg13:0x5af9 83 3e 08 92 02
seg9:0x8082 8d 86 32 ff 50 6a 00 68 c5 0b 66 ff 36 78 60 9a 32 a3
seg9:0x8096 83 c4 0a
seg9:0x8897 68 72 03 eb 03 68 71 03
seg13:0x4a3 66 68 17 04 09 04
seg2:0x75c 66 39 06 94 3b 76 03
seg10:0xaa35 6a 34
seg16:0x6919 6a 30
seg9:0x2c86 26 88 40 1c
seg14:0x3bd 26 8a 00 c4 36 24 6e 26 88 44 1c
seg9:0x698d 33 c0 a3 e4 92
seg2:0x6ba 83 3e 5e 8e 00 74 45 a1 48 1d 2b 46 06
seg2:0x6e4 83 7e cc 06 7f 0b 3d 06 00 7e 0b 83 7e cc 02 7e 05
seg10:0x8318 83 7e 06 0a 75 29
seg7:0x649b ff 36 16 00 9a ff ff 00 00
seg11:0x3e48 e8 b3 cc
""")


@pytest.mark.parametrize("addr,hexs", BYTES)
def test_bytes(ins, addr, hexs):
    assert _bytes_fact(addr, hexs)


# ------------------------------------------------------------------ words with a closed set of writers


def _at(insns) -> list[str]:
    return sorted((i.addr for i in insns), key=A)


@pytest.mark.parametrize("word,sites", [
    (0x8F64, "seg2:0x98f seg2:0x9a3 seg2:0x9b7 seg2:0xb61 seg9:0x6649 seg9:0x6975 seg10:0x844a seg10:0xa0c6 "
             "seg11:0x3e57 seg11:0x3e5f"),
    (0x95BC, "seg4:0x4cc seg4:0x5d8 seg8:0x142 seg8:0x179 seg13:0x1925 seg13:0x1941 seg15:0x5974 seg15:0x5a64"),
    (0x3B94, "seg10:0x7f72 seg10:0x8401 seg10:0x8624"),
    (0x1038, "seg2:0xbb2 seg6:0xd86 seg11:0x6dae"),
])
def test_writers(ins, word, sites):
    assert _at(ins.writers(word, word + 1)) == sites.split()


def test_think_counter(ins, dgroup):
    """DGROUP:0x134e starts at 4, the dword after it at 0, and five instructions name the word."""
    assert _dg(0x134E, 6) == bytes.fromhex("040000000000")
    assert _at(ins.refs(0x134E, 0x134F)) == ["seg13:0x29", "seg13:0x2d", "seg13:0x34", "seg13:0x3e3", "seg13:0x415"]


def test_key_hold_adds_500(ins):
    """Each writer of DGROUP:0x3b94 adds 500 just before, and one compare reads it."""
    for site in ("seg10:0x7f72", "seg10:0x8401", "seg10:0x8624"):
        seg, off = A(site)
        assert b"\xf4\x01" in unpacked_seg("inspace", seg)[off - 10:off], site
    assert _at(i for i in ins.refs(0x3B94, 0x3B97) if i.mnem == "cmp") == ["seg2:0x75c"]


def test_image_call_sites(ins):
    """The callers of seg10:0x522, seg10:0x1fb2 and seg10:0x136."""
    assert ins.call_sites("seg10:0x522") == ["seg9:0x240d", "seg10:0x47", "seg10:0x15b"]
    assert ins.call_sites("seg10:0x1fb2") == ["seg10:0x51"]
    assert ins.call_sites("seg10:0x136") == ["seg10:0x252", "seg15:0x593f"]
    assert ins.call_sites("seg5:0xc4") == ["seg2:0x1b6b", "seg11:0xb28", "seg11:0xa4bb"]


def test_weapon_picture_refill(ins):
    """seg10:0x1fb2 stores 0xffff in the word at DGROUP:0x2f50 + 0x50 w for sixteen weapons and for no other."""
    weapons = []
    for w in range(28):
        hits = [i for i in ins.writers(0x2F50 + 0x50 * w, 0x2F51 + 0x50 * w) if i.seg == 10 and i.off >= 0x1FB2]
        if hits:
            weapons.append(w)
    assert weapons == [6, 7, 8, 9, 10, 11, 12, 14, 16, 17, 18, 19, 20, 21, 22, 27]


def test_race_tree_draws():
    """The ten ``rand()`` calls of the race's opponent and difficulty tree."""
    data = unpacked_seg("inspace", 9)
    calls = [i for i in range(0x3B15, 0x3CBA) if data[i:i + 3] == b"\x9a\xdc\x00"]
    assert calls == [0x3B4D, 0x3B88, 0x3BA7, 0x3BCC, 0x3BFB, 0x3C17, 0x3C44, 0x3C56, 0x3C76, 0x3C9F]


def test_call_in_local(ins):
    """seg14:0x0 writes [bp-0xa0] twice and reads it once."""
    named = [i for i in ins.insns if i.seg == 14 and i.off < 0xDD6 and "[bp - 0xa0]" in i.text]
    assert _at(named) == ["seg14:0x6d6", "seg14:0x76c", "seg14:0x777"]


def test_empty_text(dgroup):
    assert _dg(0x9F5, 1) == b"\x00"
    assert _dg(0x9EE, 3) == b". \x00"


def test_revenge_row():
    assert 0x4F16 == 0x4EEC + 42 and 0x4FFA == 0x4FD0 + 42
    assert list(struct.unpack_from("<8H", unpacked_seg("inspace", 9), 0x8366)) == [
        0x8307, 0x8338, 0x8340, 0x8348, 0x82FF, 0x8350, 0x82F7, 0x82EF]


def test_repaint_dispatch():
    assert list(struct.unpack_from("<9H", unpacked_seg("inspace", 11), 0x16C3)) == [
        0x15FC, 0x15B9, 0x168D, 0x1696, 0x16AF, 0x16A6, 0x1672, 0x15B9, 0x1684]


# ------------------------------------------------------------------ strings and ships


STRINGS = {
    362: "Gate Block^N", 363: "Hazard Block^N",
    881: " OWES YOU ONE", 882: " HOLDS A GRUDGE AGAINST YOU", 893: "KILLED ",
    900: "FOUGHT WITH ", 901: "HELPED ", 902: "ORDERED AN ATTACK ON ", 903: "ATTACKED A FRIEND OF ",
    904: "KILLED A FRIEND OF ", 905: "ATTACKED AN ENEMY OF ", 906: "STOLE ICON(S) FROM ", 907: "CAME TO THE AID OF ",
    927: " frames/ second", 929: "MESSAGE from", 930: "CURRENT ", 931: "TARGET  (", 932: "AUTO", 933: "MANUAL",
    1033: "Uncloaking ", 1047: "Due To System Damage.",
    1187: " WILL SEEK REVENGE AGAINST ", 1188: "FOR KILLING THEIR TEAMMATE",
    2193: " ACTUAL", 2726: "A ",
    3013: "THE %s WILL SEEK REVENGE AGAINST YOU FOR KILLING THEIR TEAMMATE. ",
    3017: "YOU %S%<YOUR TEAMMATE, %>%s%< FROM THE %s TEAM%>. ",
    **{n: "THE " for n in range(2700, 2708)},
}


@pytest.mark.parametrize("sid", sorted(STRINGS))
def test_string(sid):
    assert _eng(sid) == STRINGS[sid]


def test_no_instruction_forms_1187(ins):
    for sid in (1187, 1188):
        assert not [i.addr for i in ins.insns if any(o in (hex(sid), str(sid)) for o in i.ops)]


def test_master_counts(master):
    """MASTER.BOD's 52 records and MASTER.SHP: the fields the class routine and the design builder read."""
    bod, shp = master
    bodies = [bod[i * 44:(i + 1) * 44] for i in range(52)]
    assert all(struct.unpack_from("<HH", b, 0x15) == (1, 1) for b in bodies)
    assert not any(b[0x20] & 0x40 for b in bodies)
    assert sum(bool(b[0x20] & 0x04) for b in bodies) == 30
    ships = [shp[i * 65:(i + 1) * 65] for i in range(len(shp) // 65)]
    assert sum(s[7] == 12 for s in ships) == 34
    assert sum(s[8] == 12 for s in ships) == 43
    assert not any(s[9] & 0x20 for s in ships)
    assert not any(struct.unpack_from("<H", s, 0x1F)[0] == 0xFFFF for s in ships)
