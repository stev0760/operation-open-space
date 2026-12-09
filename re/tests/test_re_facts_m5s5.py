"""Mechanical facts of the M5 stage 5 analyses (work/analysis/m5/s5-{defenders,viruses,hazards,hall}.md with the
verifiers' corrections): the defenders of pool 2 (docs/re/defenders.md), the viruses of pool 9 and the hazards of pool 8
(docs/re/hazards.md), the star disc of scenes 110 and 115 (docs/re/ispace.md), the IS_ICON column in the Hall
(docs/re/law.md) and the writers of the score (docs/re/globals.md).

The listing model, the fixtures and the helpers come from test_re_facts.py, test_re_facts_m4s7.py and
test_re_facts_m5s4.py. The byte facts are data-driven: ``"segN:0xOFF  hex bytes"``; a single address needs the bytes
there, a range needs them somewhere in it. ``IMM`` facts name an instruction's neighbourhood and need the little-endian
immediate within eight bytes of it. Facts whose bytes differ from the analysis are strict xfails with the real bytes
pinned beside them. The arithmetic (the unit-count rewrite, the virus strike, the teaching chain) is restated here from
the analyses and checked against the numbers they and the oracle digests give. Tests skip when ``work/`` or
``original/`` is absent.
"""
from __future__ import annotations

import re
import struct

import pytest

from test_re_facts import (  # noqa: F401  (ins, isp, dgroup and master are pytest fixtures)
    A, _eng, _resource, dgroup, ins, isp, master, unpacked_seg, WORK,
)
from test_re_facts_m4s7 import _bytes_fact, _facts


def _isp_fact(addr: str, hexs: str) -> bool:
    """Bytes at an ISPACE.DLL address (single address: exact; range: somewhere in it)."""
    m = re.fullmatch(r"seg(\d+):0x([0-9a-f]+)(?:-0x([0-9a-f]+))?", addr)
    seg, lo = int(m[1]), int(m[2], 16)
    hi = int(m[3], 16) if m[3] else lo
    data = unpacked_seg("ispace", seg)
    pat = bytes.fromhex(hexs.replace(" ", ""))
    window = data[lo:hi + len(pat)]
    return window.startswith(pat) if hi == lo else pat in window


def _imm_fact(addr: str, value: int, width: int) -> bool:
    """The little-endian immediate ``value`` (``width`` bytes) lies within eight bytes of the INSPACE address."""
    seg, off = A(addr)
    data = unpacked_seg("inspace", seg)
    pat = (value & ((1 << (8 * width)) - 1)).to_bytes(width, "little")
    return pat in data[max(0, off - 8):off + 12]


def _dg(off: int, n: int) -> bytes:
    return unpacked_seg("inspace", 19)[off:off + n]


def _words(off: int, n: int, signed: bool = False) -> list[int]:
    return list(struct.unpack_from(("<%dh" if signed else "<%dH") % n, unpacked_seg("inspace", 19), off))


def _s16(v: int) -> int:
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


def _idiv(a: int, b: int) -> int:
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q


# ------------------------------------------------------------------ DEFENDERS: byte facts (s5-defenders.md)

DEF_BYTES = _facts("""
seg8:0x94bf 66 c7 87 ec 52 d0 ff 10 ff
seg8:0x94ce 26 c7 40 0c 46 00
seg8:0x94d8 26 c7 40 0e 7e ff
seg10:0x6b3 c7 87 02 53 11 00
seg10:0x70d c7 87 02 53 0d 00
seg10:0x719 c7 87 02 53 0b 00
seg10:0x725 c7 87 02 53 09 00
seg10:0xd35 b8 0e 00
seg10:0xd50 b8 02 00
seg10:0xd58-0xd62 26 c7 40 20 68 00
seg10:0xd62-0xd6c 26 c7 40 44 37 00
seg10:0xd76-0xd80 26 c7 40 42 07 00
seg10:0xd80-0xd8a 26 c6 40 2f 04
seg10:0xdb0 26 c7 40 5e f2 95
seg8:0x92cd 66 81 06 58 1e 90 01 00 00
seg8:0x92b6 26 c7 40 18 01 00
seg8:0x9606 3d 3c 00
seg8:0x9629 66 05 f4 01 00 00
seg8:0x9637 26 83 78 1e 50
seg8:0x964f 05 5e 01
seg8:0x9661 a1 34 93 05 1a 00 6b c0 05
seg8:0x93a0 66 c7 87 90 1e 01 00 0e 00
seg8:0x93a9 66 c7 87 9a 1e 07 00 02 00
seg8:0x94b1-0x94b8 6a 18
seg8:0x95ab-0x95b2 6a 17
seg8:0x92c3-0x92ca 6a 16
seg8:0x921e-0x9225 6a 03
seg8:0x4d0a 39 87 04 53
seg8:0x4d13 39 87 06 53
seg8:0x8f07 6b 76 da 70 c4 1e 00 1e 26 83 78 1a 00
""")

DEF_BYTES_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", DEF_BYTES, ids=[f"{a}:{h[:14]}" for a, h in DEF_BYTES])
def test_defender_bytes(ins, addr, hexs):
    """s5-defenders.md Facts for tests: the launch's offset and velocity stores, the gains by unit, the pool-2 template,
    the burst's score and entry dwords, on_damage's constants, the sounds, and the ship-death step's owner compares."""
    if addr in DEF_BYTES_XFAIL:
        pytest.xfail(DEF_BYTES_XFAIL[addr])
    assert _bytes_fact(addr, hexs)


DEF_IMMS = [
    ("seg8:0x9193", 0x118, 2), ("seg8:0x9210", 0x28, 2), ("seg8:0x91b3", 0x30, 2), ("seg8:0x924a", 0xFCE0, 2),
    ("seg8:0x839c", 0xDC, 2), ("seg8:0x8af4", 0x258, 2), ("seg8:0x8c82", 0xFFFFFFBA, 4), ("seg8:0x8c90", 0x64, 2),
    ("seg8:0x8cb4", 0xFFFFFF9C, 4), ("seg8:0x9b27", 0xAA, 2), ("seg8:0x8288", 0x37, 2), ("seg8:0x829a", 0x6E, 2),
    ("seg8:0x8cd4", 0x78, 1), ("seg8:0x8400", 0x46, 1),
]


@pytest.mark.parametrize("addr,val,width", DEF_IMMS, ids=[f"{a}:{v:#x}" for a, v, _ in DEF_IMMS])
def test_defender_constants(ins, addr, val, width):
    """s5-defenders.md Facts for tests, Constants: the shot's range 280, lifetime 40, head offset 48 and trail −800, the
    homing threshold 220, the tangent radius 600, the cosine bound −70, the tangent speed ±100, the gate distance 170,
    the tick (55 − wave)·4 floored at 110, the orbit clamp ±120 and the homing clamp ±70."""
    assert _imm_fact(addr, val, width)


def test_defender_tables(dgroup):
    """DGROUP images: the launch switch 1, "DEF", the 16 heading vectors, the rating thresholds and the colour cycle."""
    assert _dg(0x1048, 2) == bytes([1, 0])
    assert _dg(0x769, 4) == b"DEF\0"
    assert _words(0x1050, 32, True) == [0, -16, 6, -15, 11, -11, 15, -6, 16, 0, 15, 6, 11, 11, 6, 15,
                                       0, 16, -6, 16, -11, 11, -15, 6, -16, 0, -15, -6, -11, -11, -6, -15]
    assert list(struct.unpack_from("<12I", dgroup, 0x9BC)) == [26000, 40000, 55000, 70000, 90000, 120000, 150000,
                                                              200000, 280000, 400000, 550000, 700000]
    assert _dg(0xB6A, 4) == bytes([0, 0, 1, 0])


def test_def_bitmap():
    """IGRAPHIC.DLL BITMAP DEF is 65 × 26, 1 bpp, colours [ffffff, 000000]: 13-pixel cells, five per row, two rows."""
    from test_re_facts import _dib
    assert _dib(_resource("IGRAPHIC.DL1", 2, "DEF")) == (65, 26, 1, ["ffffff", "000000"])


def _indexed(ins, lo: int):
    """DS-relative accesses through a base or index register whose displacement is exactly DGROUP:lo (the entry fields)."""
    from test_re_facts import is_write
    hits = [i for i in ins.insns if i.mem and i.mem.ds and i.mem.regs and "bp" not in i.mem.regs
            and i.mem.disp <= lo < i.mem.disp + i.mem.size]
    return sorted({i.addr for i in hits if is_write(i)}), sorted({i.addr for i in hits if not is_write(i)})


@pytest.mark.parametrize("lo,writers,readers", [
    (0x52F4, ["seg10:0x6e6", "seg8:0x9507"], []),
    (0x52F6, ["seg10:0x6ea", "seg13:0x9ab1", "seg8:0x83a5", "seg8:0x90eb"], ["seg8:0x837f"]),
    (0x52FA, ["seg8:0x8d9f", "seg8:0x8dab", "seg8:0x8e18"], []),
    (0x52FC, ["seg10:0x6d6", "seg8:0x94f3"], []),
    (0x5300, ["seg10:0x6e2", "seg8:0x909c", "seg8:0x9516", "seg8:0x9642"], ["seg8:0x84db", "seg8:0x890f"]),
    (0x5302, ["seg10:0x6b3", "seg10:0x70d", "seg10:0x719", "seg10:0x725"],
     ["seg8:0x8a21", "seg8:0x8a57", "seg8:0x8a8a", "seg8:0x8abd"]),
], ids=lambda v: hex(v) if isinstance(v, int) else "")
def test_defender_entry_words(ins, lo, writers, readers):
    """docs/re/defenders.md 2: the entry words nothing reads (0x52f4, 0x52fa, 0x52fc are write-only), the homing flag's
    four writers and one reader, the damaged row's four writers and two readers and the gain's four template stores
    and four readers in the orbit force."""
    assert _indexed(ins, lo) == (sorted(writers), sorted(readers))


def test_defender_entry_unreferenced_words(ins):
    """DGROUP:0x52f0/0x52f2/0x52f8 (entry +0x04, +0x06, +0x0c) are referenced by no instruction, direct or indexed, and
    DGROUP:0x1870 has exactly the references seg8:0x8ef8 and seg8:0x8f03 (a dead word)."""
    for lo in (0x52F0, 0x52F2, 0x52F8):
        assert _indexed(ins, lo) == ([], []) and not ins.refs(lo, lo + 1)
    assert sorted(i.addr for i in ins.refs(0x1870, 0x1871)) == ["seg8:0x8ef8", "seg8:0x8f03"]


def test_defender_target_vs_owner_words(ins):
    """docs/re/defenders.md 2: the ship-death step compares the OWNER words (DGROUP:0x5304, DGROUP:0x5306) of every
    entry at seg8:0x4d0a and seg8:0x4d13, and then sets the state word 0x52fe to 15 at seg8:0x4d19; the target words
    DGROUP:0x5308/0x530a are written there only for DGROUP:0x943a = 0x1e or 6."""
    assert ins.at("seg8:0x4d0a").text == "cmp word ptr [bx + 0x5304], ax"
    assert ins.at("seg8:0x4d13").text == "cmp word ptr [bx + 0x5306], ax"
    assert ins.at("seg8:0x4d19").text == "mov word ptr [bx + 0x52fe], 0xf"
    assert ins.at("seg8:0x4d1f").text == "cmp word ptr [0x943a], 0x1e"


# ------------------------------------------------------------------ DEFENDERS: arithmetic

def rewrite_units(n: int, u: int, s: int) -> int:
    """The placement's rewrite of the unit count: s = DGROUP:0x932a − DGROUP:0x992 with 0x992 already + 4n."""
    if n == 0:
        return 0
    if 4 * n * u > s + 10:
        return max(0, _idiv(s + 20, 4 * n))
    return u


def test_unit_rewrite_examples():
    """docs/re/defenders.md 1.2: the rewrite's worked cases (the verifier's omission O1)."""
    assert rewrite_units(1, 4, 2) == 5          # u = 4, S = 2, n = 1
    assert rewrite_units(1, 1, -7) == 3
    assert {rewrite_units(1, 0, s) for s in range(-16, -10)} == {1, 2}
    assert rewrite_units(2, 2, 4) == 3
    assert rewrite_units(0, 4, 100) == 0


def test_unit_rewrite_raises_only_for_one_or_two_icons():
    """The rewrite raises u exactly when S + 10 < 4nu ≤ S + 20 − 4n, which needs n ≤ 2 (8 icons at most)."""
    raised = {(n, u) for n in range(1, 9) for u in range(0, 5) for s in range(-300, 400)
              if rewrite_units(n, u, s) > u}
    assert raised and max(n for n, _ in raised) == 2
    for n in range(1, 9):
        for u in range(0, 5):
            for s in range(-300, 400):
                assert (rewrite_units(n, u, s) > u) == (s + 10 < 4 * n * u <= s + 20 - 4 * n), (n, u, s)


def test_defender_strength_and_tick():
    """(L + 26)·5 is 130 at level 0; the steering tick is max((55 − wave)·4, 110): 216 ms in wave 1, 110 from wave 28."""
    assert [(lv + 26) * 5 for lv in (0, 5, 12)] == [130, 155, 190]
    tick = lambda wave: max((55 - wave) * 4, 110)
    assert (tick(1), tick(28), tick(40)) == (216, 110, 110)


def test_defender_launch_records():
    """Each icon i holds the records i + 8m (the inner step is the pool-0 in-use count, 8)."""
    assert [i + 8 * m for i in range(3) for m in range(2)] == [0, 8, 1, 9, 2, 10]


def test_colour_cycle_period():
    """The brush index offset DGROUP:0xb6a steps by DGROUP:0xb6c every 60 ms and the step is negated when the offset
    leaves 1 … 3: 0, 1, 2, 3, 4, 3, 2, 1, 0, 1, … (docs/re/defenders.md 3.8), so DGROUP:0xb6a = 4 once per 480 ms."""
    b, step, seq = 0, 1, []
    for _ in range(18):
        seq.append(b)
        b += step
        if b > 3 or b < 1:
            step = -step
    assert seq == [0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 4, 3, 2, 1, 0, 1]
    assert [n for n, v in enumerate(seq) if v == 4] == [4, 12]       # 8 steps of 60 ms apart


# ------------------------------------------------------------------ VIRUSES (s5-viruses.md)

VIR_BYTES = _facts("""
seg9:0x3ed7 c7 06 40 93 05 00
seg9:0x3eca c7 06 3e 93 05 00
seg9:0x3ee4 c7 06 42 93 05 00
seg10:0x1207 26 c7 40 20 28 01
seg10:0x1224-0x1226 26 c7 40 44 68 01
seg10:0x122e-0x1230 26 c7 40 18 01 00
seg10:0x1238-0x123a 26 c7 40 42 12 00
seg10:0x1242-0x1244 26 c7 40 46 06 00
seg10:0x124c-0x124e 26 c7 40 2c 50 00
seg10:0x1256-0x1258 26 c7 40 48 04 00
seg10:0x12a2 26 c6 40 2f 07
seg12:0x54f1 26 80 7f 50 64
seg12:0x5546 3c 0c
seg12:0x5565 26 81 78 26 83 03
seg12:0x5582 26 c7 40 26 83 03
seg12:0x552a-0x552c b9 64 00
seg12:0x55f5 26 80 78 50 14
seg12:0x53c5-0x53c7 3d c8 00
seg12:0x5620-0x5622 05 e8 03
seg12:0x541a-0x541c b9 03 00
seg12:0x55a2-0x55a4 6a 1e
seg12:0x542c-0x542e 6a 1e
seg12:0x5436-0x5438 6a 03
seg12:0x55ac-0x55ae 6a 01
seg13:0x19c7-0x19ca 05 98 3a
seg13:0x19de-0x19e1 05 4c 1d
seg13:0x19b6-0x19b9 05 b0 04
seg13:0x19ed-0x19f0 c7 46 ea 20 4e
seg4:0x126-0x128 83 bf b6 70 28
seg10:0xa3a 9a dc 00
seg10:0xa5d 9a dc 00
seg10:0xab1 9a dc 00
seg10:0xac9 9a dc 00
seg10:0xaf3 9a dc 00
seg10:0xa80-0xa84 18 fc
seg10:0xa9d-0xaa1 18 fc
seg13:0x5a45-0x5a48 6b 5e fc 1e
seg3:0x1299-0x129b 6a 30
seg3:0x12a3-0x12a5 68 93 05
seg3:0xfdd-0xfdf 6a 67
seg3:0xfe7-0xfe9 68 8c 02
seg13:0x196e-0x1970 68 a4 06
seg13:0x198f-0x1991 68 a5 06
""")


@pytest.mark.parametrize("addr,hexs", VIR_BYTES, ids=[f"{a}:{h[:14]}" for a, h in VIR_BYTES])
def test_virus_bytes(ins, addr, hexs):
    """s5-viruses.md Facts for tests: the category presets of kinds 3, 2 and 5, the pool-9 template words, the mover's
    constants (charge cap 100, spin floor 12, angle bound 899, strike threshold 20, range 200, recharge 1000 ms), the
    virused capture's timers (15000, 7500, 1200, goal bound 20000), the clean-up's Engine bound 40 and the message
    pushes (0x30/1427, 0x67/652, 1700, 1701)."""
    assert _bytes_fact(addr, hexs)


@pytest.mark.parametrize("addr,val,width", [("seg10:0xa43", 0x96, 2), ("seg10:0xa66", 0x96, 2), ("seg10:0xaba", 0x32, 2),
                                            ("seg10:0xad2", 0x19, 1), ("seg10:0xaf8", 0x384, 2)])
def test_virus_placement_constants(ins, addr, val, width):
    """s5-viruses.md Facts for tests: the placement seg10:0xa26's constants (x and y from 150, velocity % 50 − 25,
    angle % 900, the −1000 off-screen words)."""
    assert _imm_fact(addr, val, width)


def test_virus_template_far_pointers(ins):
    """seg10:0x1260 / 0x1270 / 0x1280: radar_draw seg11:0x39d8, on_damage seg7:0x2652, on_destroy seg12:0x274a."""
    d = unpacked_seg("inspace", 10)
    assert bytes.fromhex("d8 39") in d[0x1260:0x126a] and bytes.fromhex("52 26") in d[0x1270:0x127a]
    assert bytes.fromhex("4a 27") in d[0x1280:0x128a]


def test_virus_teaching_flags_image(dgroup):
    """DGROUP image words DGROUP:0x986 … 0x990 = 1, 1, 1, 1, 1, 2 (seg9:0xc06 re-arms all of them)."""
    assert _dg(0x986, 12) == bytes.fromhex("01 00 01 00 01 00 01 00 01 00 02 00")


def test_virus_recharge_timer_references(ins):
    """DGROUP:0x1c2e (the recharge timer, one for all viruses) has three code references and one writer, DGROUP:0x1c30
    (its high word) three and one: all in seg12:0x532c, never reset between waves."""
    assert sorted(i.addr for i in ins.refs(0x1C2E, 0x1C2F)) == ["seg12:0x54eb", "seg12:0x561a", "seg12:0x5626"]
    assert [i.addr for i in ins.writers(0x1C2E, 0x1C2F)] == ["seg12:0x5626"]
    assert sorted(i.addr for i in ins.refs(0x1C30, 0x1C31)) == ["seg12:0x54e3", "seg12:0x5612", "seg12:0x5629"]
    assert [i.addr for i in ins.writers(0x1C30, 0x1C31)] == ["seg12:0x5629"]


VIRUS_STRINGS = {
    652: "You're In Trouble! You Captured A Virused Icon!", 687: "You Destroyed A Virus! %R %s!!",
    1190: "THIS DIRECTORY HAS FALLEN ILL WITH VIRUSES!", 1409: "Not Bad! Lets Get Every Last Virus!",
    1427: "Are You Alright? You Seem To Have Lost Your Mind!", 1700: "Out Of Control. That",
    1701: "Icon Didn't Taste So Good!", 1998: "THE ICONS HAVE BEEN INFECTED BY VIRUSES!", 2208: " (VIRUSED)",
    170: "Virus^N", 10170: "Viruses", 3019: "Can you help me attack this Virus?",
    1402: "Sure Thing, I've Got Just The Cure For Him!", 1403: "I'll Do It And Put Aside My Differences For Now.",
}


def test_virus_strings():
    """s5-viruses.md Facts for tests, Strings."""
    for sid, text in VIRUS_STRINGS.items():
        assert _eng(sid) == text, sid


def virus_strike(c: int, r: int) -> int:
    """A = rand() % sext8(c idiv 2) + sext8(c idiv 3) for a charge c > 20 (8-bit signed division)."""
    return r % _idiv(c, 2) + _idiv(c, 3)


def test_virus_strike_amounts():
    """The strike at charge 100 is A in 33 … 82 (the virus ends at 18 … 67); at charge 21, A in 7 … 16; the ship's
    lock-out max(25a, 900) with a = A/2 is 900 … 1025 ms at charge 100."""
    amounts = [virus_strike(100, r) for r in range(0, 200)]
    assert (min(amounts), max(amounts)) == (33, 82)
    assert [100 - a for a in (33, 82)] == [67, 18]
    a21 = [virus_strike(21, r) for r in range(0, 200)]
    assert (min(a21), max(a21)) == (7, 16)
    locks = [max(25 * (a // 2), 900) for a in amounts]
    assert (min(locks), max(locks)) == (900, 1025)
    assert (min(a // 2 for a in amounts), max(a // 2 for a in amounts)) == (16, 41)


def test_virus_spin_step():
    """The angle step is max(c, 12) for a charge c ≥ 0 and −12 for c < 0; past 899 it restarts at 0, below 0 at 899 (no
    modulo: a step of 100 from 850 lands on 0), and the cell is angle / 100."""
    def step(c):
        s = max(c, 12)
        return -s if c < 0 else s
    assert [step(c) for c in (0, 11, 12, 13, 100, -1, -100)] == [12, 12, 12, 13, 100, -12, -12]
    ang = 850 + 100
    assert (0 if ang > 899 else ang) == 0
    assert 899 // 100 == 8


def test_virus_teaching_chain_probabilities():
    """At wave 2 of a new game at level 0 the chain gives kind 2 with 1/2, kind 4 with 1/4, kind 3 with 1/8 and kind 5
    with 1/8 (docs/re/hazards.md 1.1)."""
    p2, p4, p3, p5 = 1 / 2, 1 / 4, 1 / 8, 1 / 8
    assert p2 + p4 + p3 + p5 == 1


# ------------------------------------------------------------------ HAZARDS (s5-hazards.md)

HAZ_BYTES = _facts("""
seg9:0x3eca c7 06 3e 93 05 00
seg9:0x3ee4 c7 06 42 93 05 00
seg9:0x18b8-0x18c0 26 c7 40 44 ac 0d
seg9:0x18c2-0x18ca 26 c7 40 42 08 00
seg9:0x1bd6-0x1bde 26 c7 40 42 06 00
seg9:0x1ae7 26 c7 40 48 09 00
seg12:0x2a78-0x2a97 83 7e
""")


@pytest.mark.parametrize("addr,hexs", HAZ_BYTES, ids=[f"{a}:{h[:14]}" for a, h in HAZ_BYTES])
def test_hazard_bytes(ins, addr, hexs):
    """s5-hazards.md Facts for tests: the category seeds of kinds 3 and 5 and the block and gun templates (mass 0xdac,
    hit sounds 8 and 6)."""
    assert _bytes_fact(addr, hexs)


HAZ_IMMS = [
    ("seg12:0x67cd", 0x2BC, 2), ("seg12:0x608e", 0xC8, 2), ("seg12:0x5f2d", 0xFA, 2), ("seg12:0x6496", 8, 2),
    ("seg12:0x648a", 3, 2), ("seg12:0x6468", 1000, 2), ("seg12:0x58fb", 0x190, 2), ("seg12:0x7006", 0xB40, 2),
    ("seg9:0x194b", 0x2EE0, 2), ("seg9:0x194b", 0x70, 2), ("seg9:0x194b", 0x98, 2), ("seg9:0x194b", 0x110, 2),
]


@pytest.mark.parametrize("addr,val,width", HAZ_IMMS, ids=[f"{a}:{v:#x}" for a, v, _ in HAZ_IMMS])
def test_hazard_constants(ins, addr, val, width):
    """s5-hazards.md F6, F7: target radius 700, fire range 200, far mode 250, fire window +8 (+3 in a race), re-target
    1000 ms, the FAN's radius 400, the ring angle unit 2880 and the block extents and class-3 max_damage."""
    seg, off = A(addr)
    data = unpacked_seg("inspace", seg)
    pat = val.to_bytes(width, "little")
    if addr in ("seg12:0x58fb", "seg12:0x7006", "seg9:0x194b"):
        window = data[off:off + {"seg12:0x58fb": 0x600, "seg12:0x7006": 0x250, "seg9:0x194b": 0xD0}[addr]]
    else:
        window = data[max(0, off - 12):off + 14]
    assert pat in window


def test_hazard_teaching_words(dgroup):
    """F4: the image has DGROUP:0x986 … 0x98e = 1 and DGROUP:0x990 = 2; seg9:0xcc8 and seg9:0xcd7 store them."""
    assert _dg(0x986, 12) == bytes.fromhex("01 00 01 00 01 00 01 00 01 00 02 00")
    assert _bytes_fact("seg9:0xcd7-0xcdc", "c7 06 90 09 02 00")


CLASS_ROWS = {  # class: (cat, sel, stationary, weapon, burst, level, +6, weight, mass, max_damage, graphic A, graphic B)
    1: (1, 0, 0, 5, 0, 3, 1, 8, 0, 0, 0, 0), 2: (1, 0, 0, 4, 0, 4, 1, 8, 0, 0, 0, 0),
    3: (1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0), 4: (1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0),
    5: (2, 3, 1, 1, 1, 4, 0, 6, 900, 200, 620, 610), 6: (2, 3, 0, 10, 0, 6, 0, 8, 600, 60, 640, 610),
    7: (2, 2, 1, 11, 0, 5, 0, 5, 1000, 100, 640, 610), 8: (2, 2, 0, 5, 0, 2, 0, 7, 250, 100, 640, 630),
    9: (2, 3, 1, 255, 0, 6, 0, 10, 8000, 60, 850, 0xFFFF), 10: (2, 1, 0, 4, 0, 3, 0, 4, 400, 100, 640, 700),
    11: (2, 4, 0, 16, 0, 4, 0, 8, 150, 100, 640, 610), 12: (2, 2, 1, 14, 0, 7, 0, 6, 1300, 50, 640, 700),
}


def test_hazard_class_table_vs_probe_dump():
    """F1: the class table rows 1-12 at DGROUP:0x4da4 + 0x14·(c − 1) as seg10:0x2ffa writes them (bytes +8/+9 are the
    image builder's), against the probe's wave dump."""
    dump = WORK / "probe" / "dumps" / "wave-inspace.bin"
    if not dump.is_file():
        pytest.skip("work/probe/dumps/wave-inspace.bin absent")
    data = dump.read_bytes()
    for c, row in CLASS_ROWS.items():
        b = data[0x4DA4 + 0x14 * (c - 1):0x4DA4 + 0x14 * c]
        cat, sel, stat, weapon, burst, lvl, b6, wgt, mass, maxd, ga, gb = row
        assert (b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]) == (cat, sel, stat, weapon, burst, lvl, b6, wgt), c
        name = 2169 + c if c < 9 else {9: 2179, 10: 2178, 11: 2180, 12: 2181}[c]
        assert struct.unpack_from("<HHHHH", b, 0x0A) == (mass, maxd, ga, gb, name), c


def test_hazard_names():
    """F2: the class names 2170 … 2181 (rows 9 and 10 swap FAN 2179 / SNOW BLOWER 2178) and the block names."""
    names = ["FIRE BLOCK", "SNOW BLOCK", "COURSE FLAG", "WALL", "GUN TURRET", "MINE LAYER", "MISSILE LAUNCHER",
             "FLAME THROWER", "SNOW BLOWER", "FAN", "DOUGHNUT LAUNCHER", "BATTERY LAUNCHER"]
    assert [_eng(2170 + i).split("^")[0].upper() for i in range(12)] == names
    assert tuple(_eng(i).split("^")[0] for i in (362, 363, 10363)) == ("Gate Block", "Hazard Block", "Hazard Blocks")


def test_hazard_strings():
    """F3: the kind sentences 1189 … 1193 and the briefing words."""
    assert [_eng(i).upper() for i in range(1189, 1194)] == [
        "CONCENTRATE ON GETTING THE ICONS.", "THIS DIRECTORY HAS FALLEN ILL WITH VIRUSES!",
        "A VOLATILE COMBINATION OF HAZARDS AWAITS YOU.", "HAZARD BLOCKS MAKE FLYING DANGEROUS!",
        "A VARIETY OF SPINNING HAZARDS AWAIT YOU."]
    assert (_eng(2072).upper(), _eng(2073).upper(), _eng(2077).upper()) == ("STATIONARY", "MOVING", "THEIR GUNS")
    assert (_eng(2079).upper(), _eng(2080).upper(), _eng(2081).upper()) == ("VERY HARD", "HARD", "NOT TOO HARD")
    assert _eng(350) == "Be More Careful, %s. Avoid Dangerous Hazards."


def test_hazard_difficulty_words():
    """The briefing's 'VERY HARD / HARD / NOT TOO HARD TO DESTROY' is the class mass (> 1200, > 700), not max_damage:
    the turret (900) and missile launcher (1000) are HARD, the FAN (8000) and battery launcher (1300) VERY HARD."""
    word = lambda mass: "VERY HARD" if mass > 1200 else "HARD" if mass > 700 else "NOT TOO HARD"
    assert [word(CLASS_ROWS[c][8]) for c in (5, 6, 7, 8, 9, 10, 11, 12)] == [
        "HARD", "NOT TOO HARD", "HARD", "NOT TOO HARD", "VERY HARD", "NOT TOO HARD", "NOT TOO HARD", "VERY HARD"]


def test_hazard_strides():
    """F5: the pool-8 entry stride 0x34 from DGROUP:0x3d50, the place stride 0x10 from DGROUP:0x4f2c, the marks'
    stride 0x10 from DGROUP:0x6938 and the image key stride 6 from DGROUP:0x381a: the class table is 13 rows of 0x14
    bytes (DGROUP:0x4d90 … 0x4e94)."""
    assert 0x4D90 + 13 * 0x14 == 0x4E94 and 0x4DA4 == 0x4D90 + 0x14
    assert (0x3D6C - 0x3D50, 0x3D80 - 0x3D50, 0x3D82 - 0x3D50) == (0x1C, 0x30, 0x32)


def test_hazard_fire_permission_cases():
    """docs/re/hazards.md 3.5: the fire permission's decision table over (place type, icon alive, dot sign)."""
    def may_fire(typ, alive, dot, in_place=True, draw=False):
        if not in_place:
            return True
        if typ == 0 and not alive and draw:
            return True
        if typ in (0, 1) and dot < 0 and alive:
            return False
        if typ == 2:
            return not dot > 0
        if not alive:
            return True
        return not dot > 0
    assert may_fire(0, True, 0) and not may_fire(0, True, 1) and not may_fire(0, True, -1)
    assert may_fire(1, False, 5) and may_fire(2, True, 0) and not may_fire(2, True, 3)


def test_fan_force_formula():
    """4.3: a FAN's push on an object is f = (s·2500/d)/((mass + 100)/100) with d = max(d, 70), f = 2f/3 for s < 0."""
    def force(s, d, mass):
        d = max(d, 70)
        f = _idiv(_idiv(s * 2500, d), (mass + 100) // 100)
        return _idiv(2 * f, 3) if s < 0 else f
    assert force(1, 100, 100) == 12 and force(-1, 100, 100) == -8
    assert force(1, 10, 1300) == _idiv(_idiv(2500, 70), 14)


# ------------------------------------------------------------------ HALL LEFTOVERS (s5-hall.md)

HALL_ISP_BYTES = _facts("""
seg8:0x1a1c b0 0a
seg8:0x1a21 26 f6 6f 21
seg8:0x1a52 e8 97 36
seg8:0x19bc e8 47 28
seg8:0x53ff 6a 01 6a 02
seg8:0x5448 6a 01 6a 02
seg8:0x4222 6a 00 6a 02 ff 76 14 ff 76 12
seg8:0x4773 8b 4e c8 39 8e 46 ff 7f 03
seg8:0x4af4 8b 4e c8 39 8e 46 ff 7c 03
seg8:0x47ce 6a 00 68 80 00
seg8:0x47f4 b1 07
seg8:0x4802 05 c0 00
seg8:0x4822 3d ff 0f
seg8:0x4c14 a1 2e 0d 39 86 7e ff 7f 03
seg8:0x4d13 3d 02 00
seg8:0x5063 d1 f8
seg6:0x7fb9 83 7e fc 02
seg6:0x7f6c 83 7e 06 02
""")


@pytest.mark.parametrize("addr,hexs", HALL_ISP_BYTES, ids=[f"ISPACE.DLL {a}:{h[:14]}" for a, h in HALL_ISP_BYTES])
def test_star_disc_bytes(isp, addr, hexs):
    """s5-hall.md T8: the type 4 and 5 calls (AL = 10 times f21, the calls of seg8:0x50ec and seg8:0x4206), the strip
    filler's trailing arguments, the disc's radius SX/2, the `jg` of the far edge and the `jl` of the near edge, the
    shading constants 128, 7, 192 and 0xfff, the cap's tests and the square root's three passes."""
    assert _isp_fact(addr, hexs)


HALL_INS_BYTES = _facts("""
seg15:0x3045 6a 03 9a f2 65 ff ff
seg13:0x661c 83 3e 58 94 00 74 0b ff 36 58 94 6a 00 9a 3e 66 00 00
seg13:0x6657 83 3e 58 94 00 74 0b ff 36 58 94 6a 05
seg13:0x65ff c7 46 fc 01 00
seg7:0x6476 68 cc 10 6a 00
seg7:0x6483 6a 32 68 96 00
seg13:0x1b4a 66 81 06 58 1e e8 03 00 00
seg13:0x1b53 66 81 06 78 50 e8 03 00 00
""")


@pytest.mark.parametrize("addr,hexs", HALL_INS_BYTES, ids=[f"{a}:{h[:14]}" for a, h in HALL_INS_BYTES])
def test_hall_ic_bytes(ins, addr, hexs):
    """s5-hall.md T9, T10: the Hall's seg13:0x65f2(3), its hide of the IS_ICON column, mode 2's show, the column's
    style 0x10CC0000 at 50 × 150, and the teammate's +1000 to the score and the rating."""
    assert _bytes_fact(addr, hexs)


def test_score_writers_and_readers(ins):
    """s5-hall.md claim 26: DGROUP:0x1e58 has 25 code references (the low word), 12 of them writing instructions."""
    refs = {i.addr for i in ins.refs(0x1E58, 0x1E58)}
    writers = sorted({i.addr for i in ins.writers(0x1E58, 0x1E58)})
    assert len(refs) == 25
    assert writers == sorted(["seg4:0x2ef8", "seg6:0x968a", "seg7:0x196a", "seg8:0x6785", "seg8:0x67a6", "seg8:0x7971",
                              "seg8:0x7c3b", "seg8:0x92cd", "seg9:0xc4e", "seg13:0x1b4a", "seg13:0x1c32",
                              "seg16:0x7228"])
    assert sorted(refs - set(writers)) == sorted([
        "seg6:0x5e0c", "seg6:0x649d", "seg6:0x6521", "seg6:0x65d2", "seg6:0x6799", "seg6:0x887a", "seg6:0x8f8c",
        "seg9:0x6b7c", "seg9:0x70a4", "seg11:0x4f7", "seg11:0x528", "seg11:0x1bda", "seg17:0x345d"])


def test_icon_handle_references(ins):
    """claim 19: DGROUP:0x9458 has 23 code references and three writes (the WM_CREATE store seg7:0x61c2 and the clears
    after the two DestroyWindow paths)."""
    assert len({i.addr for i in ins.refs(0x9458, 0x9458)}) == 23
    assert sorted(i.addr for i in ins.writers(0x9458, 0x9458)) == ["seg7:0x61c2", "seg7:0x63a4", "seg7:0x640c"]


SCENE_RECORDS = {
    (110, 28): "00 f4 01 8a 02 00 00 fa 00 fa 00 1e 00 01 00 01 00 05 00 01 00 01 00 05 00 00 00 01 00 00 05 ff 3c 00 00 00 00 00",
    (110, 29): "00 f4 01 32 00 00 00 84 03 84 03 1e 00 01 00 01 00 03 00 01 00 02 00 05 00 00 00 1c 00 00 05 ff 41 00 00 00 00 00",
    (110, 30): "00 b2 01 f4 01 f4 01 ab 02 db 02 77 03 01 00 01 00 01 00 01 00 01 00 01 00 00 00 01 00 01 04 ff 32 07 00 00 00 00",
    (110, 31): "00 36 02 f4 01 f4 01 ab 02 db 02 77 03 01 00 01 00 01 00 01 00 01 00 01 00 00 00 01 00 01 04 ff 32 07 00 00 00 00",
    (110, 32): "00 f4 01 5f 02 89 01 db 02 29 03 2a 03 01 00 01 00 01 00 01 00 01 00 01 00 00 00 01 00 01 04 ff 32 07 00 00 00 00",
    (110, 55): "00 f4 01 f6 ff ce ff bc 02 bc 02 14 00 01 00 01 00 05 00 01 00 01 00 05 00 00 00 01 00 01 05 ff 32 00 00 00 00 00",
    (110, 56): "00 f4 01 28 00 e2 ff 58 02 58 02 00 00 01 00 01 00 05 00 01 00 01 00 05 00 00 00 01 00 00 05 ff 00 00 00 00 00 00",
    (110, 57): "00 43 01 f4 01 f4 01 6b 00 eb 00 8a 02 01 00 01 00 01 00 02 00 02 00 02 00 00 00 01 00 01 04 ff 32 fd 00 00 00 00",
    (110, 58): "00 a5 02 f4 01 f4 01 6b 00 eb 00 8a 02 01 00 01 00 01 00 02 00 02 00 02 00 00 00 01 00 01 04 ff 32 fd 00 00 00 00",
    (110, 59): "00 f4 01 12 03 d6 00 eb 00 ba 01 bb 01 01 00 01 00 01 00 02 00 02 00 02 00 00 00 01 00 01 04 ff 32 fd 00 00 00 00",
    (115, 17): "00 f4 01 9c ff f1 ff fa 00 fa 00 0f 00 01 00 01 00 01 00 01 00 01 00 01 00 00 00 01 00 00 05 ff 19 00 00 00 00 00",
    (115, 18): "00 f4 01 32 00 00 00 84 03 84 03 1e 00 01 00 01 00 03 00 01 00 02 00 05 00 00 00 11 00 00 05 ff 1e 00 00 00 00 00",
    (115, 19): "00 6f 01 f4 01 f4 01 7c ff dc ff 13 01 01 00 01 00 01 00 02 00 02 00 02 00 00 00 00 00 01 04 ff 28 04 00 00 00 00",
    (115, 20): "00 79 02 f4 01 f4 01 7c ff dc ff 13 01 01 00 01 00 01 00 02 00 02 00 02 00 00 00 00 00 01 04 ff 28 04 00 00 00 00",
    (115, 21): "00 f4 01 cb 02 1e 01 dc ff 77 00 78 00 01 00 01 00 01 00 02 00 02 00 02 00 00 00 00 00 01 04 ff 28 04 00 00 00 00",
}


@pytest.mark.parametrize("scene,rec", sorted(SCENE_RECORDS), ids=[f"{s}/{r}" for s, r in sorted(SCENE_RECORDS)])
def test_scene_type45_records(scene, rec):
    """s5-hall.md T5: the raw type-4 and type-5 records of IGRAPHIC.DLL #6600 scenes 110 and 115 (0x26 bytes at
    0x80 + 0x26·i), with their type byte +0x1e (4 or 5) and brightness byte +0x20."""
    d = _resource("IGRAPHIC.DL1", 6600, scene)
    b = d[0x80 + 0x26 * rec:0x80 + 0x26 * (rec + 1)]
    assert b.hex(" ") == SCENE_RECORDS[(scene, rec)]
    assert b[0x1E] in (4, 5)


def test_scene_headers():
    """T4: the header colours, counts and divisors of scenes 110 and 115."""
    d110 = _resource("IGRAPHIC.DL1", 6600, 110)
    d115 = _resource("IGRAPHIC.DL1", 6600, 115)
    assert struct.unpack_from("<9H", d110, 0) == (255, 255, 255, 0, 128, 255, 255, 235, 80)
    assert struct.unpack_from("<6H", d115, 0) == (255, 255, 255, 0, 100, 200)
    assert (d110[0x24], d115[0x24]) == (3, 2)
    assert struct.unpack_from("<3H", d110, 0x26) == (4, 4, 8) and struct.unpack_from("<2H", d115, 0x26) == (4, 4)


def test_scenes_without_types_4_and_5():
    """Scenes 100, 105 and 120 hold no record of type 4 or 5; 110 and 115 hold them (ispace.md scene table)."""
    for scene, expect in ((100, False), (105, False), (120, False), (110, True), (115, True)):
        d = _resource("IGRAPHIC.DL1", 6600, scene)
        n = (len(d) - 0x80) // 0x26
        types = {d[0x80 + 0x26 * i + 0x1E] for i in range(n)}
        assert bool(types & {4, 5}) == expect, scene


def test_defender_score_steps():
    """The kill scorer's table DGROUP:0xb0e: P[0] = 1000 (icon), P[2] = 1200 (defender), P[8] = 3400 (hazard) and
    P[9] = 500 (virus); a defender the player kills is +400 + 1200 = +1600 (ships-0006), a virus kill +1000 + 500."""
    assert 400 + 1200 == 1600 and 1000 + 500 == 1500
    p = struct.unpack_from("<15H", unpacked_seg("inspace", 19), 0xB0E)
    assert p[2] == 1200 and p[9] == 500 and p[8] == 3400 and p[0] == 1000
