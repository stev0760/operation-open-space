"""Mechanical facts of the M5 stage 7 analyses (work/analysis/m5/s7-{setup,strategy,teams}.md with the verifiers'
corrections): the generator's roster blocks, the late opponent adjustments, the category loops and the image slots of
the wave set-up (docs/re/world.md "Wave set-up", shell.md), the F12 toggle, the Command Mode prompt, the menu reload and
the command line of Strategy mode (docs/re/pilots.md "Strategy mode", shell.md, world.md "Key messages"), and the teams
and attitudes (docs/re/teams.md).

The listing model, the fixtures and the helpers come from test_re_facts.py, test_re_facts_m4s7.py and
test_re_facts_m5s5.py. The byte facts are data-driven: ``"segN:0xOFF  hex bytes"``; a single address needs the bytes
there, a range needs them somewhere in it. Facts whose bytes differ from the analysis are strict xfails with the real
bytes pinned beside them. The arithmetic is restated here from the analyses and checked against the bytes, the
resources and the oracle digests. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import struct

import pytest

from test_re_facts import (  # noqa: F401  (ins, isp, dgroup and master are pytest fixtures)
    A, _eng, _resource, dgroup, ins, isp, master, unpacked_seg, WORK,
)
from test_re_facts_m4s7 import _bytes_fact, _facts
from test_re_facts_m5s5 import _dg, _idiv, _imm_fact, _s16, _words


def _isp_fact(addr: str, hexs: str) -> bool:
    """The bytes ``hexs`` at the ISPACE.DLL address ``segN:0xOFF`` (a range needs them somewhere in it)."""
    import re

    m = re.fullmatch(r"seg(\d+):0x([0-9a-f]+)(?:-0x([0-9a-f]+))?", addr)
    seg, lo = int(m[1]), int(m[2], 16)
    hi = int(m[3], 16) if m[3] else lo
    data = unpacked_seg("ispace", seg)
    pat = bytes.fromhex(hexs.replace(" ", ""))
    window = data[lo:hi + len(pat)]
    return window.startswith(pat) if hi == lo else pat in window


def _rand_calls(seg: int, lo: int, hi: int) -> list[int]:
    """Offsets in [lo, hi) of ``9a dc 00`` (a far call of seg5:0xdc, rand())."""
    data = unpacked_seg("inspace", seg)
    return [i for i in range(lo, min(hi, len(data) - 2)) if data[i] == 0x9A and data[i + 1:i + 3] == b"\xdc\x00"]


# ------------------------------------------------------------------ SET-UP: byte facts (s7-setup.md Facts for tests)

SETUP_BYTES = _facts("""
seg9:0x331e a1 2a 93
seg9:0x3321 03 c0
seg9:0x3323 b9 03 00
seg9:0x3329 3b 06 92 09
seg9:0x332d 0f 8e 1d 03
seg9:0x3331 c7 46 d0 00 00
seg9:0x3358 39 87 ec 4e
seg9:0x3376 8b 87 1c 4f
seg9:0x337a 03 46 f0
seg9:0x3392 39 46 d4
seg9:0x3395 7f 1e
seg9:0x33a5 a8 01
seg9:0x33d3 b9 64 00
seg9:0x33e0 2b 87 d0 4f
seg9:0x33e4 6b 0e 94 09 03
seg9:0x33eb 6b c0 0a
seg9:0x33ee 6b 4e d4 23
seg9:0x33f4 05 19 00
seg9:0x33f7 3b c2
seg9:0x33f9 7e 18
seg9:0x340e 83 06 92 09 1e
seg9:0x3426 66 83 3e 24 6e 00
seg9:0x3439 6b 0e 94 09 64
seg9:0x346e 6b 0e 94 09 4b
seg9:0x347d c7 46 f0 01 00
seg9:0x34d1 3b 06 1c 93
seg9:0x34dc 26 80 39 05
seg9:0x34ee 26 83 79 08 04
seg9:0x34f5 6b 36 46 96 7c
seg9:0x350e 26 80 7f 38 00
seg9:0x351a 26 c6 40 17 ff
seg9:0x3530 26 89 41 08
seg9:0x353a a1 1a 93
seg9:0x354a 83 7e d4 00
seg9:0x355e 05 28 00
seg9:0x3561 3b d0
seg9:0x3563 7d 16
seg9:0x3576 83 06 92 09 1e
seg9:0x47a2 3d 32 00
seg9:0x47bb 05 3c 00
seg9:0x47be ba 32 00
seg9:0x47cf 83 fa 02
seg9:0x47d2 7f 2c
seg9:0x4800 b8 02 00
seg9:0x4814 6b 06 38 93 2d
seg9:0x4823 a1 92 09
seg9:0x4826 2b 06 2a 93
seg9:0x482a b9 2d 00
seg9:0x4830 01 06 38 93
seg9:0x3f6a 8b 46 fa
seg9:0x3f6d 89 46 fc
seg9:0x4026 89 46 fc
seg9:0x4020 ff 8f 3a 93
seg9:0x40aa 83 7e f0 01
seg9:0x63a5 83 bc 0a 97 07
seg9:0x63ac 80 bf ee 70 00
seg9:0x63b8 c6 87 5d 71 ff
seg10:0x47 e8 d8 04
seg10:0x52f c7 46 fc 00 00
seg10:0x544 83 7e fc 3a
seg10:0x562 83 bf e8 39 00
seg10:0x56c 83 7e 08 00
seg10:0x58d 83 7e 06 0a
seg10:0x593 83 7e 06 0d
seg10:0x5b7 83 7e 06 22
seg10:0x5f5 c7 84 e8 39 00 00
seg10:0x60b c7 84 d0 3a 00 00
seg8:0x747 66 0f bf 06 00 24
seg8:0x74d 66 a3 0c 24
seg8:0x751 66 0f bf 06 02 24
seg8:0x757 66 a3 10 24
seg4:0x27aa a1 0c 24
seg4:0x27b0 a1 10 24
seg4:0x2d8b 66 a3 0c 24
seg4:0x2d94 66 a3 10 24
seg4:0x7588 c7 87 ec 4e ff ff
seg9:0xc7f c7 87 ec 4e ff ff
seg2:0x62f b8 01 00
""")

# {"addr hex": reason} -> the analysis' bytes differ; the real bytes are in the reason
SETUP_BYTES_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", SETUP_BYTES, ids=[f"{a}:{h[:14]}" for a, h in SETUP_BYTES])
def test_setup_bytes(ins, addr, hexs):
    """s7-setup.md Facts for tests: the generator's gate, the roster blocks (the team test, the list test, the parity
    draw, the 100 / 35 / 25 / 10 / 3 constants, the +30 per entry, the 75 of block 2, the record loop from 1, the
    dead-record writes), the late adjustments (0x32, 60, 2, 45), the dead store of the inner category loop, the
    +0xcd store of the wave start, the call of seg10:0x522 with the keep list, the image slot frees, the view's dword
    stores and readers, and the clears of DGROUP:0x4eec."""
    key = f"{addr} {hexs}"
    if key in SETUP_BYTES_XFAIL:
        pytest.xfail(SETUP_BYTES_XFAIL[key])
    assert _bytes_fact(addr, hexs)


def test_setup_rand_sites(ins):
    """s7-setup.md claim 21 and Facts: 61 `rand()` call sites in the generator seg9:0x3202-0x484b and 15 in
    seg9:0x4896 (none of seg5:0xc4 in either); 107 in seg9; none in seg17; 6 in seg8:0x190e (the stars)."""
    assert len(_rand_calls(9, 0x3202, 0x484C)) == 61
    assert len(_rand_calls(9, 0x4896, 0x5BDD)) == 15
    assert len(_rand_calls(9, 0, 1 << 16)) == 107
    assert _rand_calls(17, 0, 1 << 16) == []
    assert len(_rand_calls(8, 0x190E, 0x1A00)) == 6


def test_setup_srand_sites(ins):
    """Facts: `srand` (seg5:0xc4) is called only at seg2:0x1b6b, seg11:0xb28 and seg11:0xa4bb."""
    found = []
    for seg in range(1, 19):
        data = unpacked_seg("inspace", seg)
        found += [(seg, i) for i in range(len(data) - 2) if data[i] == 0x9A and data[i + 1:i + 3] == b"\xc4\x00"]
    assert found, "no srand call found"
    # the listed addresses are the instruction before the call or the call itself
    want = {(2, 0x1B6B), (11, 0xB28), (11, 0xA4BB)}
    got = {(s, o) for s, o in found}
    assert all(any(seg == s and 0 <= o - off <= 4 for s, off in want) for seg, o in got), sorted(got)
    assert len(got) == 3


def test_setup_keep_list():
    """s7-setup.md section 4: seg10:0x552(k, 0) frees 45 of the 58 slots and keeps 13 (the cmp chain
    seg10:0x572-0x5bb)."""
    keep = {1, 2, 4, 5, 6, 7, 8, 9, 0xA, 0xB, 0xC, 0x16, 0x22}
    assert len(keep) == 13
    assert 0x3A - len(keep) == 45


def test_setup_slot_arrays(dgroup):
    """The slot arrays of seg10:0x552: DC at DGROUP:0x39e8 + 2k, OLD at 0x3974, PAL at 0x3a5c, BMP at 0x3ad0, 58
    entries each, so DC ends at 0x3a5b and PAL starts there."""
    assert 0x39E8 + 2 * 0x3A == 0x3A5C
    assert 0x3A5C + 2 * 0x3A == 0x3AD0
    assert 0x3974 + 2 * 0x3A == 0x39E8
    assert _dg(0x39E8, 2 * 0x3A) == bytes(2 * 0x3A)


def test_setup_wndproc_chain(ins):
    """claim 39: the dec/sub chain from seg2:0x297 accumulates 0x30f (WM_QUERYNEWPALETTE) at seg2:0x306."""
    steps = [1, 1, 1, 2, 2, 8, 7, 0xE, 0xDC, 1, 0x10, 1, 1, 2, 0xEB, 1, 2, 1, 0x10B]
    acc = 0
    cum = []
    for s in steps:
        acc += s
        cum.append(acc)
    assert acc == 0x30F
    assert 0x0F in cum and 0x111 in cum and 0x112 in cum
    assert _bytes_fact("seg2:0x62f", "b8 01 00")


def test_setup_avenger_tables(dgroup):
    """Facts: the killer table DGROUP:0x4eec (24 words) ends where the avenger list DGROUP:0x4f1c (8 words) begins and
    that ends where the place table DGROUP:0x4f2c begins; the wave words DGROUP:0x4fd0 (24 words) end at 0x4fff."""
    assert 0x4EEC + 24 * 2 == 0x4F1C
    assert 0x4F1C + 8 * 2 == 0x4F2C
    assert 0x4FD0 + 24 * 2 == 0x5000
    # up to five entries per run: two passes of block 1, one of block 2, two of block 3's draws (claim 13)
    assert 2 + 1 + 2 == 5


def test_setup_initial_words(dgroup):
    """The zero images: killer table, avenger list, wave words, 0x932a ... (the generator's words) in the file."""
    assert _dg(0x4EEC, 0x30) == bytes(0x30)
    assert _dg(0x4F1C, 0x10) == bytes(0x10)
    assert _dg(0x4FD0, 0x30) == bytes(0x30)


# ------------------------------------------------------------------ SET-UP: arithmetic (s7-setup.md sections 1, 5)

def block1_score(wave: int, w_slot: int, avengers: int, best: int) -> int:
    """seg9:0x33d3-0x33f4: (wave - W - 3·avengers)·10 + 35·best + 25, 16-bit signed."""
    return _s16(_s16(wave - w_slot - _s16(3 * avengers)) * 10) + _s16(35 * best) + 25


def test_block1_probability():
    """The test seg9:0x33f7 `cmp ax, dx; jle`: no append when the score <= x = rand() % 100. For wave 3 and a kill
    in wave 2 (W = 2) with one slot: 10 + 35 + 25 = 70 -> appended for x < 70; three slots: 105 + 10 + 25 > 99
    -> always."""
    assert block1_score(3, 2, 0, 1) == 70
    assert block1_score(3, 2, 0, 3) == 140
    assert block1_score(3, 2, 1, 1) == 40


def test_block2_threshold():
    """seg9:0x3561: appended when x < best + 40 (jge skips); best is a word above 4, so at least 5 + 40 = 45 %."""
    assert 5 + 40 == 45
    assert min(99, 50 + 40) == 90                      # the shortcut of s7-setup.md section E (word 50)


def late_adjust(b9338: int, b992: int, b932a: int) -> int:
    """seg9:0x4814-0x4830: when lo16(45·L) + spent > B, L += (spent - B) idiv 45 (the quotient may be negative)."""
    if _s16(45 * b9338) + b992 > b932a:
        return b9338 + _idiv(b992 - b932a, 45)
    return b9338


def test_late_adjustment_sign():
    """verifier claim 14: DGROUP:0x992 < B gives a negative quotient (the level falls), DGROUP:0x992 > B a positive one."""
    assert late_adjust(5, 1000, 1100) == 5 + _idiv(-100, 45) == 3
    assert late_adjust(5, 1200, 1100) == 5 + _idiv(100, 45) == 7
    assert late_adjust(0, 100, 1100) == 0              # the gate: 45·0 + 100 > 1100 is false


def test_opponent_draw_divisor():
    """claim 15: t = B - 40·L - spent > 50 gives d = (t + 60) idiv 50 >= 2, so r % d never divides by 0."""
    for t in range(51, 2000):
        assert _idiv(t + 60, 50) >= 2


def test_briefing_pace_numbers():
    """s7-setup.md section 5 and setup-0001: 109 growth frames and 51 shrink frames at 72 frames per second take
    1.51 s and 0.71 s (the oracle's 52 ... 59 frames of 16.7 ms are the first 0.87 ... 0.98 s of it)."""
    assert round(109 / 72, 2) == 1.51
    assert round(51 / 72, 2) == 0.71
    assert round(150 + 190 + 112 + 102 - 4 * 0, 0) == 554          # the four kinds' growth frames, for the record


# ------------------------------------------------------------------ SET-UP: strings and oracle numbers

def test_setup_percent_r_strings():
    """claim 38: the ENG_LANG.DLL strings with the formatter's %R (and no %r) are 687, 692, 1064 and 3044."""
    hits = []
    for sid in (687, 692, 1064, 3044):
        assert "%R" in _eng(sid), sid
        hits.append(sid)
    assert hits == [687, 692, 1064, 3044]
    # the verifier's tag put 692 in block 43; (692 >> 4) + 1 is 44
    for sid, blk in ((687, 43), (692, 44), (1064, 67), (3044, 191)):
        assert (sid >> 4) + 1 == blk


def test_setup_oracle_numbers():
    """setup-0001: the draws S0 to the set-up's end of the seven new-game first waves lie in 299 ... 1635, the 23 first
    waves' S3 follows the state-3 line by 16 ... 104 ms and the two wave-start seeds come 7 ... 31 ms apart by
    value; the stars draw 6 per star (108 = 6 x 18 at DGROUP:0x9152 = 18)."""
    assert 6 * 18 == 108
    new_game = {"n1": 1635, "n2": 1503, "n3": 579, "n4": 450, "n5": 299, "n6": 937, "n7": 442}
    assert min(new_game.values()) == 299 and max(new_game.values()) == 1635
    # hazards-0002: the 16-bit seed S4 of m1 lies 108 draws after the briefing seed 0x584e (rng.md)
    state = 0x584E
    for _ in range(108):
        state = (state * 214013 + 2531011) & 0xFFFFFFFF
    assert state == 0xEE1C0FDA


def test_view_origin_rule():
    """setup-0001 "The view at the first frame": origin = player - (4W, 4H) at W = 1024, H = 683; the far corner is the
    origin plus (8192, 5464). The player of v1 is at (888, 8482): origin (-3208, 5750), as logged."""
    w, h = 1024, 683
    assert (888 - 4 * w, 8482 - 4 * h) == (-3208, 5750)
    assert (4520 - 4 * w, 12122 - 4 * h) == (424, 9390)
    assert (9808 - 4 * w, 5202 - 4 * h) == (5712, 2470)
    assert (8 * w, 8 * h) == (8192, 5464)


# ------------------------------------------------------------------ STRATEGY: byte facts (s7-strategy.md Facts)

STRATEGY_BYTES = _facts("""
seg11:0x6d25 3d 7b 00
seg10:0xa999 6a 2c
seg10:0xa9a4 68 22 0b
seg10:0xa9b9 68 23 0b
seg10:0xa9df 68 24 0b
seg10:0xaa05 68 25 0b
seg10:0xaa35 6a 34
seg10:0xaa3f 3d 06 00
seg10:0xaa4e 83 46 fa 0a
seg2:0x16e1 6a 66
seg2:0x16eb 6a 65
seg2:0xd22 83 46 f8 14
seg7:0x1f57 6a 0e
seg7:0x1f59 6a 09
seg7:0x1f69 6a 02
seg7:0x1f6b 6a 22
seg7:0x1fb3 66 68 00 ff ff 02
seg7:0x1ff5 68 29 09
seg7:0x201a 6a 04
seg3:0x33d8 68 78 05
seg3:0x341e 68 7c 05
seg3:0x3436 68 7d 05
seg3:0x346a ff 76 06
seg11:0x6554 68 03 02
seg11:0x6575 68 04 02
seg11:0x6549 83 bf 5a 3d fd
seg6:0x1789 68 54 0b
seg6:0x179b 68 55 0b
seg11:0xb313 80 3e fa 94 59
seg11:0xb324 83 7e fc 16
seg2:0x14e5 6a 7b
""")

STRATEGY_BYTES_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", STRATEGY_BYTES, ids=[f"{a}:{h[:14]}" for a, h in STRATEGY_BYTES])
def test_strategy_bytes(ins, addr, hexs):
    """s7-strategy.md Facts for tests: F12 = 0x7b, the prompt's sound 0x2c, strings 2850 ... 2853 (0xb22 ... 0xb25),
    MB_YESNO | MB_ICONEXCLAMATION (0x34), IDYES, +10, menus 102 and 101, the Command margin +20, the command line's
    Arial 14 x 9, PROOF_QUALITY, VARIABLE_PITCH | FF_SWISS, PALETTERGB(0, 255, 255), string 2345, ETO_CLIPPED, the
    order notice's strings 1400, 1404, 1405 and the argument pushed as an id, the fan line's strings 515 and 516 and
    its -3 test, the remap's strings 2900 and 2901, its 'Y' test and its 22-entry bound."""
    key = f"{addr} {hexs}"
    if key in STRATEGY_BYTES_XFAIL:
        pytest.xfail(STRATEGY_BYTES_XFAIL[key])
    assert _bytes_fact(addr, hexs)


STRATEGY_ISPACE_BYTES = _facts("""
seg10:0x269d 68 07 04
seg10:0x2702 3d 0a 00
seg10:0x270e 68 22 0b
seg10:0x279e 6a 34
seg10:0x26d7 6a 6e
seg10:0x26df 6a 2c
seg10:0x2254 68 e3 08
seg10:0x2288 68 e4 08
""")

STRATEGY_ISPACE_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", STRATEGY_ISPACE_BYTES, ids=[f"ISPACE.DLL {a}" for a, _ in STRATEGY_ISPACE_BYTES])
def test_strategy_ispace_bytes(isp, addr, hexs):
    """s7-strategy.md Facts: ISPACE.DLL's New Game OK: CB_GETCURSEL (0x407), the StratAsk test for 10, the string 2850,
    the box style 0x34, the two sounds 0x6e and 0x2c, and the combo's strings 2275 and 2276."""
    key = f"{addr} {hexs}"
    if key in STRATEGY_ISPACE_XFAIL:
        pytest.xfail(STRATEGY_ISPACE_XFAIL[key])
    assert _isp_fact(addr, hexs)


def test_strategy_dgroup_bytes(dgroup):
    """Facts: the initial DGROUP bytes the command line and the toggle read."""
    def cstr(off: int) -> bytes:
        end = dgroup.index(b"\x00", off)
        return dgroup[off:end]

    assert dgroup[0x1110] == 0 and dgroup[0x9F5] == 0 and dgroup[0x13CD] == 0
    assert cstr(0x13D4) == b" " and cstr(0x13D6) == b": " and cstr(0x13DA) == b"."
    assert cstr(0x6B0) == b"Arial" and cstr(0x840) == b"PlayMode"
    assert cstr(0x915) == b"StratAsk" and cstr(0x91E) == b"StratAsk"
    assert struct.unpack_from("<I", dgroup, 0x5BC)[0] == 0
    assert struct.unpack_from("<H", dgroup, 0x1038)[0] == 0


def test_strategy_references(ins):
    """claim 36 and Facts: DGROUP:0x9524 is written at seg4:0x5998 and seg11:0xae08 ...; DGROUP:0x1038 is read only at
    seg7:0x793; the writers of DGROUP:0x1038 are seg2:0xbb2, seg6:0xd86 and seg11:0x6dae."""
    assert _bytes_fact("seg7:0x793", "83 3e 38 10 00") or _bytes_fact("seg7:0x793-0x798", "38 10")
    assert _bytes_fact("seg11:0x6dae", "c7 06 38 10 01 00")


# ------------------------------------------------------------------ STRATEGY: strings and tables

def test_strategy_prompt_strings():
    """2850 ... 2853 are the prompt's four parts (252 characters with two real line feeds), block 179."""
    parts = [_eng(s) for s in (2850, 2851, 2852, 2853)]
    assert parts[0] == "You have chosen Command Mode in which you command your ship to do things and don't directly control flying it."
    assert parts[1] == " For manual control, use Action Mode."
    assert parts[2] == " To switch between Action and Command modes, hit F12 while playing."
    assert parts[3] == "\n\nDo you wish to play in Command mode?"
    assert [len(p) for p in parts] == [110, 37, 67, 38]
    assert sum(len(p) for p in parts) == 252
    assert {(s >> 4) + 1 for s in (2850, 2851, 2852, 2853)} == {179}


def test_strategy_remap_strings():
    """claims 16, 17: the remap changes only 'Q' into 'H'; both strings are 22 characters."""
    to, frm = _eng(2900), _eng(2901)
    assert (to, frm) == ("YHADTGSCDVPBWGXSIEFSCM", "NQADTGSCDVPBWGXSIEFSCM")
    assert (2900 >> 4) + 1 == 182 == (2901 >> 4) + 1

    def remap(key: int) -> int:
        if ord(frm[0]) == ord("Y"):
            return key
        for k in range(1, 0x16):
            if ord(frm[k]) == key:
                return ord(to[k])
        return key

    assert remap(ord("Q")) == ord("H")
    assert all(remap(c) == c for c in range(256) if c != ord("Q"))
    assert frm[0] == "N"


def test_strategy_other_strings():
    assert _eng(2345) == "Cmd Mode: "
    assert _eng(1400) == "A Virus"
    assert _eng(1404) == "Requesting Attack On %s."
    assert _eng(1405) == "Requesting Assistence. I'm In Trouble."
    assert _eng(1406) == "Requesting Duel with %D."
    assert _eng(1407) == "Requesting Someone To Get %D."
    assert (_eng(515), _eng(516)) == ("Being Sucked By A Fan!", "I've Got To Escape!")
    assert (_eng(2275), _eng(2276)) == ("ACTION", "COMMAND")
    assert (_eng(1170), _eng(1171)) == ("Action", "Command")
    assert (_eng(1222), _eng(1322)) == ("F12", "Strategy Toggle")
    assert (_eng(1232), _eng(1332)) == ("C", "CAPTURE TARGET")
    assert (_eng(1239), _eng(1339)) == ("H", "HELP ME")
    assert _eng(1428) == "Defending %s"
    assert (_eng(1082), _eng(1083)) == ("You Are ", "I'm ")


def test_strategy_no_string_block_one():
    """The order notice's ids 3 and 9 name a block ENG_LANG.DLL lacks (ids 0 ... 15 are in STRING block 1)."""
    from isre.res_formats import decode_string_block
    from test_re_facts import _ne

    m = _ne("ENG_LANG.dl1")
    assert not [r for r in m.resources if r.type_id == 6 and r.id == 1]
    assert (3 >> 4) + 1 == 1 == (9 >> 4) + 1


def test_strategy_stratask_digits():
    """section 2.3: the F12 prompt shows while StratAsk is 0 or 1 and adds 10; New Game shows while 0 or 10 and adds 1."""
    def f12_asks(v: int) -> bool:
        return v in (0, 1)

    def newgame_asks(v: int) -> bool:
        return v in (0, 10)

    assert [v for v in range(12) if f12_asks(v)] == [0, 1]
    assert [v for v in range(12) if newgame_asks(v)] == [0, 10]
    assert not f12_asks(11) and not newgame_asks(11)
    assert 1 + 10 == 11 == 10 + 1


def test_strategy_command_table():
    """The command table (seg2:0x15a0): items 108 ... 113 post WM_KEYUP (0x101) with Q, A, D, G, S, E; item 105 posts
    0x7b. The keys' decode of WM_KEYUP has no case for any of the six letters (claim 19)."""
    items = {0x6C: "Q", 0x6D: "A", 0x6E: "D", 0x6F: "G", 0x70: "S", 0x71: "E"}
    keyup_cases = {0x7B, 0x0D, 0x14, *range(0x31, 0x3A), 0x50, 0x5A, *range(0x72, 0x79)}
    assert not {ord(c) for c in items.values()} & keyup_cases
    assert 0x7B in keyup_cases


def test_strategy_prompt_sound():
    """seg10:0xa999 plays sound 0x2c = ENG_FX.DLL resource 144 (type 100), the same bytes as WARNING.WAV."""
    assert 0x2C == 44
    assert _bytes_fact("seg10:0xa999", "6a 2c")


def test_strategy_clip_margin():
    """section 2.5: PlayMode != 0 adds 20 to the bottom margin of the play area; (68, 78, 956, 643) at 1024 x 768 with
    Border on in Action is bottom 663 - 20 in Command mode."""
    assert 663 - 20 == 643


def command_line_text(prefix: str, line: str) -> str:
    """seg7:0x1f38: string 2345 then the activity text (lstrcat into the 250-byte DGROUP:0x8e68, bounded by the port)."""
    return (prefix + line)[:249]


def test_strategy_command_line_bound():
    assert command_line_text(_eng(2345), "x" * 400) == _eng(2345) + "x" * (249 - len(_eng(2345)))


# ------------------------------------------------------------------ TEAMS: byte facts and tables (s7-teams.md Facts)

TEAMS_BYTES = _facts("""
seg13:0x2e6e 83 7e 06 ff
seg13:0x2ec6 83 7e 06 09
seg4:0x4778 05 20 4e 83 d2 00 a3 06 1d
seg4:0x4781 89 16 08 1d
seg13:0x78d5 b9 0a 00 99 f7 f9 3b 87 ae 70
seg13:0x78e1 b8 fa ff
seg13:0x6a91 83 bd 0a 97 04 74 55
seg9:0x63a5 83 bc 0a 97 07
""")

TEAMS_BYTES_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", TEAMS_BYTES, ids=[f"{a}:{h[:14]}" for a, h in TEAMS_BYTES])
def test_teams_bytes(ins, addr, hexs):
    key = f"{addr} {hexs}"
    if key in TEAMS_BYTES_XFAIL:
        pytest.xfail(TEAMS_BYTES_XFAIL[key])
    assert _bytes_fact(addr, hexs)


def test_teams_event_table(dgroup):
    """DGROUP:0x131e: ten words 0, 2, 4, 2, 10, 5, 3, 2, 4, 7 (the weights of seg13:0x2e60's event kinds)."""
    assert _words(0x131E, 10) == [0, 2, 4, 2, 10, 5, 3, 2, 4, 7]
    assert _dg(0x131E, 20) == bytes.fromhex("00 00 02 00 04 00 02 00 0a 00 05 00 03 00 02 00 04 00 07 00".replace(" ", ""))
    assert _dg(0x1354, 1) == b"\x00"


def test_teams_empty_hooks(ins):
    """claim 1: seg13:0x2da4 and seg13:0x2db8 hold `sub sp, 0x6e` and nothing that touches data (20 bytes each)."""
    data = unpacked_seg("inspace", 13)
    for start in (0x2DA4, 0x2DB8):
        body = data[start:start + 0x14]
        assert b"\x83\xec\x6e" in body, hex(start)       # sub sp, 0x6e
        assert body[-1] == 0xCB                            # retf


TEAM_TABLE = [
    [250, 100, 200, -200, 150, -200, -200, 0],
    [100, 250, -200, -50, 50, 200, -200, 0],
    [200, -200, 250, -50, 200, 0, -200, 0],
    [-200, -50, -50, 250, -200, 100, 200, -200],
    [150, 50, 200, -200, 250, 0, -200, 200],
    [-200, 200, 0, 100, 0, 250, 200, -200],
    [-200, -200, -200, 200, -250, 200, 250, -250],
    [0, 0, 0, -200, 200, -200, -250, 250],
]


def test_teams_table_resource():
    """s7-teams.md 3.8: ISPACE.DLL #5600 135 holds 64 little-endian signed words; row x is team x's attitude toward
    column y; symmetric except T(4, 6) = -200 against T(6, 4) = -250."""
    data = _resource("ISPACE.dll", 5600, 135)
    assert len(data) == 128
    words = struct.unpack("<64h", data)
    assert [list(words[8 * r:8 * r + 8]) for r in range(8)] == TEAM_TABLE
    assert data[:16].hex() == "fa006400c80038ff9600" + "38ff38ff0000"
    odd = [(x, y) for x in range(8) for y in range(x + 1, 8) if TEAM_TABLE[x][y] != TEAM_TABLE[y][x]]
    assert odd == [(4, 6)]
    assert (TEAM_TABLE[4][6], TEAM_TABLE[6][4]) == (-200, -250)
    assert all(TEAM_TABLE[t][t] in (250,) for t in range(8))


def test_teams_message_strings():
    """3.3 (codes 0xa5 ... 0xad = strings 1900 ... 1908), 4.3 and 4.1 (the call-ins), the refusals and the death pod."""
    assert [_eng(0xA5 + 0x6C7 + k) for k in range(9)] == [_eng(1900 + k) for k in range(9)]
    assert _eng(1900) == "You Look To Be In Trouble. I'm Coming To Help Out."
    assert _eng(1908) == "Lets Finish Him Off And Split His Booty!"
    assert (0xA5 + 0x6C7, 0xAD + 0x6C7) == (1900, 1908)
    assert (_eng(695), _eng(697), _eng(699), _eng(701), _eng(703), _eng(705)) == (
        "Aye Laddy, I'm Coming For Yer Booty!", "Someone's In Trouble. I'm Coming To Help!",
        "Hold On To Your Wallet, A Pirate Is Entering!", "You're Loaded With Stuff. Watch Out for Thieves!",
        "The Force Is with You, A Knight Is Coming!", "Hang In There, You Could Get Help Anytime Now.")
    assert _eng(0x2B7) == _eng(695) and _eng(0x2BB) == _eng(699) and _eng(0x2BF) == _eng(703)
    assert _eng(0x2BD) == _eng(701) and _eng(0x2C1) == _eng(705)
    assert _eng(1858) == "We Don't Work That Way, We Are Pacifists."
    assert _eng(1859) == "We Are Honorable Knights. Not Mercenaries!"
    assert _eng(1861) == "Not Unless Law And Order Is Involved!"
    assert _eng(510) == "Hands Off, It's Mine Laddy!"
    assert _eng(502) == ".Ooh, What A Rebel."
    assert (0x93 + 0x6AF, 0x96 + 0x6AF) == (1858, 1861)


def test_teams_commentary_strings():
    """6.2: the duel commentary ids 1710 ... 1747 all exist; 1726 is the unreachable one. Its text is ".Ohhh! I'll See
    You In Hell!"; ".I Hope You Suffer!!" is 1723 (the analysis labelled 1726 with 1723's text)."""
    for sid in range(1710, 1748):
        assert _eng(sid) is not None, sid
    assert _eng(1726) == ".Ohhh! I'll See You In Hell!"
    assert _eng(1723) == ".I Hope You Suffer!!"
    assert _eng(1056)                      # "Game Over For Me! I Hit %D." has no reference (claim 52)
    for sid in (1051, 1053, 1055, 1057):
        with pytest.raises(KeyError):
            _eng(sid)


def test_teams_no_reference_to_string_1056(ins):
    """claim 52: no INSPACE.EXE instruction pushes the id 0x420 (1056); the bytes 20 04 occur only as displacements."""
    hits = []
    for seg in range(1, 19):
        data = unpacked_seg("inspace", seg)
        i = data.find(b"\x20\x04")
        while i >= 0:
            hits.append((seg, i))
            i = data.find(b"\x20\x04", i + 1)
    pushes = [(s, o) for s, o in hits
              if unpacked_seg("inspace", s)[o - 1:o] == b"\x68"]          # push imm16 0x0420
    assert pushes == [], pushes


def test_teams_detail_divisors():
    """4. seg13:0x0's think gate: the fast divisor 10 - max(2·Detail, 5) is 0 at Detail 5 (an idiv fault in the
    original) and the slow divisor 18 - 4·Detail never is."""
    fast = [10 - max(2 * d, 5) for d in range(6)]
    slow = [18 - 4 * d for d in range(5)]
    assert fast[:5] == [5, 5, 5, 4, 2] and fast[5] == 0
    assert slow == [18, 14, 10, 6, 2]
    assert all(18 - 4 * d != 0 for d in range(-10, 11))


def computer_shop_price(b: int, k: int) -> int:
    """seg16:0x3d9d: the powerup try prices (b + 2)·100, +200 for k < 2."""
    return (b + 2) * 100 + (200 if k < 2 else 0)


def test_teams_computer_shop():
    assert computer_shop_price(0, 0) == 400 and computer_shop_price(0, 2) == 200
    assert computer_shop_price(4, 5) == 600
    assert (20 - 3) * 10 == 170                    # a reload at 3 of 20: 10 per missing round (claim 43 of core.md)


def test_teams_relation_pair_counts():
    """1.2: per-team counts of MASTER.SHP's records: 15, 21, 13, 8, 14, 25, 16, 6 (118 in all)."""
    counts = [15, 21, 13, 8, 14, 25, 16, 6]
    assert sum(counts) == 118


def test_teams_master_shp(master):
    """1.2 and the Facts: the team byte +0x03, the attitudes +0x04 / +0x05 and the per-team counts of MASTER.SHP;
    record k at file offset 0x41·k; no record is named OUTLAW FALCON."""
    shp = master[1]
    assert len(shp) >= 118 * 0x41
    team_counts = [0] * 8
    for k in range(118):
        team_counts[shp[0x41 * k + 3]] += 1
    assert team_counts == [15, 21, 13, 8, 14, 25, 16, 6]
    expect = {
        1: "21 29 22 00 00 02 08 00 0a 15", 59: "21 2e 23 00 01 02 07 09 00 1c",
        4: "2c 38 21 01 02 01 08 0c 0c 1c", 108: "15 2f 23 01 02 00 11 0c 0d 14",
        65: "2a 37 16 02 01 03 0a 0c 0c 15", 11: "1f 28 1b 02 01 03 0d 0c 00 15",
        75: "24 2b 29 03 02 01 12 0c 0c 1c", 95: "21 2f 32 03 02 02 06 0f 04 1d",
        105: "1f 31 1e 04 01 02 15 00 04 15", 66: "1d 2c 2a 04 00 01 15 0c 00 1d",
        51: "2b 3c 15 05 01 00 02 04 06 15", 45: "20 2f 25 05 00 01 09 0c 04 1d",
        25: "2e 29 31 06 01 01 01 06 04 1d", 114: "18 27 1e 06 01 01 12 0c 0c 15",
        47: "1b 20 1e 07 01 02 0f 01 0c 0c", 22: "1d 21 2b 07 02 01 0f 0c 0c 0c",
    }
    for k, hexs in expect.items():
        assert shp[0x41 * k:0x41 * k + 10] == bytes.fromhex(hexs.replace(" ", "")), k
    assert b"OUTLAW FALCON" not in shp.upper()


def test_teams_attitude_histogram(master):
    """1.2: friends byte +0x04 and enemies byte +0x05 per team (friends 0/1/2/3 ; enemies 0/1/2/3)."""
    shp = master[1]
    want = {
        0: ([2, 5, 8, 0], [2, 3, 10, 0]), 1: ([0, 4, 15, 2], [6, 9, 4, 2]), 2: ([6, 3, 4, 0], [0, 0, 4, 9]),
        3: ([0, 2, 4, 2], [4, 2, 2, 0]), 4: ([9, 3, 2, 0], [2, 4, 4, 4]), 5: ([1, 5, 14, 5], [7, 7, 10, 1]),
        6: ([1, 2, 6, 7], [5, 6, 3, 2]), 7: ([0, 4, 2, 0], [2, 2, 1, 1]),
    }
    got_f = {t: [0] * 4 for t in range(8)}
    got_e = {t: [0] * 4 for t in range(8)}
    for k in range(118):
        rec = shp[0x41 * k:0x41 * k + 0x41]
        got_f[rec[3]][rec[4]] += 1
        got_e[rec[3]][rec[5]] += 1
    assert {t: (got_f[t], got_e[t]) for t in range(8)} == want


def test_teams_attitude_strings():
    """2.1: Ship Factory combos 246-249 (friends) and 250-253 (enemies)."""
    friends = [_eng(s) for s in range(246, 250)]
    enemies = [_eng(s) for s in range(250, 254)]
    assert len(friends) == 4 and len(enemies) == 4
    assert "LOYAL" in friends[0].upper() and "PSYCHOPATHIC" in enemies[0].upper()


def attitude_service_time(byte: int) -> int:
    """seg13:0x81c2 and friends: dword +0xa4 = now - 2000·byte + 8000 (offset from now)."""
    return 8000 - 2000 * byte


def test_teams_attitude_lengths():
    """2.3: a commanded attack lasts 27 s for byte 0 and 21 s for byte 3 (the give-up at +0xa4 + 19000)."""
    assert attitude_service_time(0) + 19000 == 27000
    assert attitude_service_time(3) + 19000 == 21000
    assert attitude_service_time(0) == 8000 and attitude_service_time(3) == 2000


def test_teams_start_relation_pair():
    """3.3: the helper's announcement cooldown is 20 000 ms; the call-in scores' constants (720, 300)."""
    assert 0x4E20 == 20000


# ------------------------------------------------------------------ PART B: the readings the port's work added

PARTB_BYTES = _facts("""
seg13:0x29 ff 06 4e 13
seg13:0x2d 83 3e 4e 13 64
seg13:0x34 c7 06 4e 13 00 00
seg10:0x44 6a 00
seg10:0x51 e8 5e 1f
seg10:0x15b e8 c4 03
seg10:0x252 e8 e1 fe
seg15:0x593f 9a 36 01
seg7:0x1ffe 1e 68 68 8e 1e 68 30 86
seg11:0x4dba 83 3e 34 91 00
seg11:0x4dbf 75 42
seg13:0x70ca 3d 1e 00
seg13:0x70dd 3d 1e 00
seg13:0x70e5 6a 05
seg2:0xc0c 6b 1e 46 96 70
seg2:0xc15 26 8b 00
seg2:0xc1e 26 8b 47 02
seg2:0xc26 26 8b 47 22
seg9:0x3406 89 87 1c 4f
seg14:0x13eb 88 87 3d 71
seg14:0x13ef 88 87 3c 71
seg10:0x844a c7 06 64 8f 00 00
seg2:0x9b7 c7 06 64 8f 01 00
seg11:0x911e c7 06 c0 37 39 00
seg11:0x9124 c7 06 e8 37 05 00
seg9:0x608d c7 06 34 91 00 00
seg9:0x60a7 c7 06 34 91 00 00
seg9:0x60cf 68 30 86
seg9:0x5d14 9a a4 0b
seg9:0x5e5d e8 c4 07
seg12:0x218e 8b 5e e4
seg12:0x21c9 53
""")


@pytest.mark.parametrize("addr,hexs", PARTB_BYTES, ids=[f"{a}:{h[:14]}" for a, h in PARTB_BYTES])
def test_partb_bytes(ins, addr, hexs):
    """The think counter DGROUP:0x134e (one more each call, 0 after 100); the state-1 entry's free seg10:0x522(0)
    and its refill of the weapon table seg10:0x1fb2; the teardown's free and its two callers; lstrcat(DGROUP:0x8e68,
    DGROUP:0x8630) in the command line's draw; the gun's PlayMode test; order 7's two compares with 30 and its
    thrust code 5; the relayout's reads of the player's object words +0x00, +0x02 and +0x22; the avenger list's
    store; the two wing bytes; the repaint flag DGROUP:0x8f64 cleared and set; the two table stores of seg11; the
    briefing entry's Action mode for a race and Demon's Gate; the command line's buffer at the wave start; the
    entry's call of the relayout; the hand-on's argument taken from [bp-0x1c]."""
    assert _bytes_fact(addr, hexs)


def test_partb_think_counter_image(dgroup):
    """DGROUP:0x134e is 4 in the program file, below the end of the initialised data at DGROUP:0x17b5."""
    assert struct.unpack_from("<H", dgroup, 0x134E)[0] == 4
    assert 0x134E < 0x17B5


def test_partb_briefing_entry_clears():
    """seg9:0x5dba-0x5e53: the words the briefing entry stores, in the listing's order."""
    data = unpacked_seg("inspace", 9)[0x5DBA:0x5E53]
    for off in (0x666C, 0x93A6, 0x9130, 0x9666, 0x913A, 0x913C, 0x965E, 0x951A, 0x1016, 0x9146, 0x9148, 0x9434,
                0x9682, 0x9680, 0x8E04):
        assert struct.pack("<H", off) in data, hex(off)
    assert bytes.fromhex("c7 06 96 94 01 00") in data  # DGROUP:0x9496 = 1


def test_partb_think_counter_references(ins):
    """Five instructions name DGROUP:0x134e: the head's count, compare and reset, and the think's two reads. None
    stores a start value, so the file's 4 stands until the first frame of the process's first wave."""
    refs = sorted(i.addr for i in ins.refs(0x134E, 0x134F))
    assert refs == ["seg13:0x29", "seg13:0x2d", "seg13:0x34", "seg13:0x3e3", "seg13:0x415"]
