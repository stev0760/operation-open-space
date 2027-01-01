"""Mechanical facts of M6 stage 1 (the races and the duels; docs/re/races.md): the course tables of seg10:0x320a,
the constants, jump tables, strings and ship ratings the analyses list under "Facts for tests"
(work/analysis/m6/s1-race.md, s1-racehud.md, s1-duel.md).

The listing model, the fixtures and the helpers come from test_re_facts.py, test_re_facts_m4s7.py and
test_re_facts_m5s5.py. The byte facts are data-driven: ``"segN:0xOFF  hex bytes"``. Tests skip when ``work/`` or
``original/`` is absent.
"""
from __future__ import annotations

import collections
import struct

import pytest

from test_re_facts import (  # noqa: F401  (ins, dgroup and master are pytest fixtures)
    _eng, dgroup, ins, master, unpacked_seg,
)
from test_re_facts_m4s7 import _bytes_fact, _facts
from test_re_facts_m5s5 import _dg


BYTES = _facts("""
seg10:0x3221 c6 06 b9 9e 16
seg10:0x3226 b0 08 a2 b6 9e a2 c2 9e
seg9:0x4137 c6 06 b5 9e ff
seg11:0x477e c6 06 b4 9e 01
seg9:0x6093 a1 f8 91 a3 ca 94
seg9:0x4215 03 f6 8a 80 39 9f 98 3b 46 ee 75 05 81 46 f6 e8 03
seg4:0x2943 66 81 7e d6 5e 01 00 00
seg4:0x2c42 3d 58 02
seg4:0x2c8f 81 c1 5e 01
seg4:0x2ca4 8d 8d d0 07
seg11:0x4668 83 3e 6a 18 05
seg11:0x4684 83 3e 6a 18 11
seg12:0x455c 83 bf 10 1c 08
seg12:0x46e0 05 2c 01
seg12:0x4fa7 3d 3c 00
seg12:0x50bd 3d 28 00
seg12:0x5148 05 10 27
seg3:0x12df 68 8a 07
seg3:0x12e7 68 8c 07
""")


@pytest.mark.parametrize("addr, hexs", BYTES, ids=[a for a, _ in BYTES])
def test_bytes(addr, hexs):
    assert _bytes_fact(addr, hexs)


# ------------------------------------------------------------------ the course tables (seg10:0x320a)


@pytest.fixture(scope="module")
def course_stores(ins):
    """DGROUP address -> byte, from interpreting the immediate stores of seg10:0x320a."""
    mem: dict[int, int] = {}
    ax, count = 0, 0
    for i in ins.insns:
        if not (i.seg == 10 and 0x320A <= i.off <= 0x37D0) or i.mnem != "mov":
            continue
        dst, src = i.ops
        if dst in ("ax", "al") and src[0].isdigit():
            ax = int(src, 0) if dst == "ax" else (ax & 0xFF00) | int(src, 0)
        elif i.mem is not None and i.mem.index == 0 and not i.mem.regs:
            value = ax if src in ("ax", "al") else int(src, 0)
            size = i.mem.size
            assert i.mem.disp < 0xA12C
            count += 1
            for k in range(size):
                mem[i.mem.disp + k] = (value >> (8 * k)) & 0xFF
    assert count == 333
    return mem


def _byte(mem, off):
    return mem[off]


def _word(mem, off):
    return mem[off] | mem[off + 1] << 8


FLAGS, POSTS, GUNS, TANKS = (8, 10, 14), (22, 25, 31), (4, 4, 5), (3, 3, 4)
SELF_LINKS = ([], [2], [17, 19, 21, 28])
TURNS = ("01001000", "0100110010", "11000100100100")


def _entries(mem, c):
    n = POSTS[c] + GUNS[c] + TANKS[c]
    return [(_word(mem, 0x9F40 + 160 * c + 4 * k), _word(mem, 0x9F42 + 160 * c + 4 * k),
             _byte(mem, 0x9EC2 + 40 * c + k)) for k in range(n)]


def test_course_counts(course_stores):
    m = course_stores
    for table, want in ((0x9EB6, FLAGS), (0x9EB9, POSTS), (0x9EBC, GUNS), (0x9EBF, TANKS)):
        assert tuple(_byte(m, table + c) for c in range(3)) == want
    assert [_byte(m, 0x9F3A + k) for k in range(6)] == [11, 10, 5, 8, 10, 12]
    assert [_word(m, 0x9EA8 + 2 * k) for k in range(6)] == [3000, 6000, 1000, 4000, 11000, 14000]
    assert [_word(m, 0xA120 + 2 * k) for k in range(6)] == [13000, 7000, 12000, 5000, 10000, 15000]
    assert [len(_entries(m, c)) for c in range(3)] == [29, 32, 40]


@pytest.mark.parametrize("c", range(3))
def test_course_self_links(course_stores, c):
    e = _entries(course_stores, c)
    assert [k for k in range(POSTS[c]) if e[k][2] == k] == SELF_LINKS[c]


def test_course_places(course_stores):
    e = [_entries(course_stores, c) for c in range(3)]
    assert [p[:2] for p in e[0][:8]] == [(19500, 6000), (19000, 11000), (19500, 19000), (14000, 19000),
                                         (11000, 16500), (6000, 15000), (6000, 9000), (9000, 6000)]
    assert e[1][12][:2] == e[1][10][:2] == (18000, 12000)
    assert e[2][39] == (3000, 14000, 13)
    assert [e[c][-1][:2] for c in range(3)] == [(7000, 7000), (4700, 11000), (3000, 14000)]


def _mag(x, y):
    """seg8:0x35d0, never below 1."""
    ax, ay = abs(x), abs(y)
    e = max(ax, ay) + min(ax, ay) // 2
    return (e + (x * x + y * y) // e) // 2 if e else 1


def _trunc(a, b):
    q = abs(a) // abs(b)
    return -q if (a < 0) != (b < 0) else q


@pytest.mark.parametrize("c", range(3))
def test_course_turns(course_stores, c):
    """The turn byte of seg9:0x2012, from the tables, at 640 x 400, Size 1 and 2 (s = 3, 2)."""
    e = _entries(course_stores, c)
    n = FLAGS[c]
    for w, h, s in ((640, 400, 2), (1024, 683, 3), (1920, 1000, 4)):
        bits = ""
        for k in range(n):
            ox, oy = e[k][0] - (w << (s - 1)), e[k][1] - (h << (s - 1))
            pts = [((e[j][0] - ox) >> s, (e[j][1] - oy) >> s) for j in ((k - 1) % n, k, (k + 1) % n)]
            d1 = (pts[1][0] - pts[0][0], pts[1][1] - pts[0][1])
            d2 = (pts[2][0] - pts[1][0], pts[2][1] - pts[1][1])
            q = _trunc((d2[1] * d1[0] - d2[0] * d1[1]) << 7, _mag(*d2) * _mag(*d1))
            bits += "0" if q > 0 else "1"
        assert bits == TURNS[c]


def test_record_names(dgroup):
    assert [dgroup[o:o + 9] for o in (0x701, 0x70A, 0x713)] == [b"LAZYLOOP\0", b"SDISPEED\0", b"GRANDPRI\0"]


# ------------------------------------------------------------------ DGROUP texts


TEXTS = {
    0xA13: b"- ", 0xA16: b"- ", 0xA19: b"\t350", 0xA1E: b"S):\t350", 0xA26: b"\t435", 0xA2B: b"S):\t350",
    0xA33: b"\t435", 0xA38: b"\t350", 0xA3D: b"\t435", 0xA42: b"\t350", 0xA47: b"\t435", 0xA4C: b"S!  ",
    0xA51: b"S!  ",
    0xAD8: b" ", 0xADA: b"3", 0xADC: b"2", 0xADE: b"1", 0xAE0: b"---.---  ", 0xAEA: b"---:---:---  ",
    0xAF8: b"", 0xAF9: b"0", 0xAFB: b":", 0xAFD: b"0", 0xAFF: b".", 0xB01: b":", 0xB03: b"0", 0xB05: b" ",
    0xB07: b"  ",
    0xFDE: b".rac", 0xFE3: b"----", 0xFE8: b".rac",
    0xE72: b"Duelers", 0xDAA: b"Duelers", 0xE69: b"DuelDiff", 0xE7A: b"DuelDiff", 0xE83: b"DuelOpp",
    0xE07: b"DuelOpp", 0xE9F: b"Dodge City",
    0x11AD: b"", 0x11AE: b"Ship1", 0x11B4: b"", 0x11B5: b"Ship2",
}


@pytest.mark.parametrize("off", sorted(TEXTS), ids=hex)
def test_dgroup_text(off):
    assert _dg(off, len(TEXTS[off]) + 1) == TEXTS[off] + b"\0"


# ------------------------------------------------------------------ strings


STRINGS = {
    545: ": ", 629: " WOULD LIKE TO MEET YOU IN DODGE CITY.", 736: " - DUEL", 750: "Dodge City",
    1086: "Awaiting The Start Gun.", 1930: "You Won The Race! The Icons Are All Yours.",
    1932: "Sorry, You Lose. You'll Have To Leave The Wave Now.",
    1606: " THERE'S SURE NOT MUCH LEFT OF YOU!", 1607: " AND YET YOU'RE IN TERRIBLE SHAPE.",
    1608: " BUT YOU CAME OUT OKAY.", 1609: " BUT YOU GOT A FEW BUMPS AND BRUISES.",
    1610: " BUT YOU BARELY SUFFERED A SCRATCH!", 1611: " AND EMERGED IN GREAT SHAPE.",
    1983: "YOU BEAT HIM HANDILY.", 1984: "YOU KICKED SOME BUTT.", 1985: "YOU REALLY OUTCLASSED HIM!",
    1986: "THEY WERE NO MATCH FOR YOU!", 1987: "YOU TOTALLY DECIMATED HIM!",
    1988: "THEY NEEDED A LOT MORE HELP!", 1995: "I'M SURPRISED YOU MADE IT OUT!",
    1996: "IT WAS A GOOD, CLOSE BATTLE.", 1997: "YOU FOUGHT FOR",
    2146: "DUEL", 2172: "COURSE FLAG^N", 2173: "WALL^N", 2203: "PREPARE TO RACE", 2204: "GO",
    2239: "RACE TRACK", 2512: "SHOT", 2513: "HIT", 12512: "SHOTS", 12513: "HITS",
}


@pytest.mark.parametrize("sid", sorted(STRINGS))
def test_string(sid):
    assert _eng(sid).rstrip() == STRINGS[sid].rstrip()


@pytest.mark.parametrize("sid", [*range(1079, 1090), *range(1600, 1606), *range(2083, 2089),
                                 *range(2095, 2099), *range(2194, 2203), 2214, *range(2249, 2257),
                                 2263, 2267, 2523, 3008, 3009, 3010, 3011, 3015, 3016, 3018, 3026, 12511])
def test_string_exists(sid):
    assert _eng(sid)


def test_string_ids_no_instruction_pushes(ins):
    for sid in (1989, 1991, 1992, 1993, 1994):
        assert not [i.addr for i in ins.insns if i.mnem == "push" and i.ops[0] in (str(sid), hex(sid))]


# ------------------------------------------------------------------ jump tables


@pytest.mark.parametrize("seg, off, words", [
    (14, 0x2888, [0x2799, 0x27B7, 0x27D7, 0x283B, 0x2844, 0x285B]),
    (14, 0x2C5F, [0x2ADC, 0x2B09, 0x2B4D, 0x2BE4, 0x2BF4, 0x2C21]),
    (12, 0x698C, [0x6970, 0x6977, 0x6977, 0x695B, 0x695B, 0x6977, 0x6977, 0x6977, 0x6977, 0x6969,
                  0x6962, 0x6977, 0x6977, 0x6977, 0x6977, 0x6969]),
])
def test_jump_table(seg, off, words):
    assert list(struct.unpack_from("<%dH" % len(words), unpacked_seg("inspace", seg), off)) == words


# ------------------------------------------------------------------ references


def _by_segment(insns):
    return dict(sorted(collections.Counter(i.seg for i in insns).items()))


def test_wave_kind_7(ins):
    refs = [i for i in ins.refs(0x9320, 0x9321) if i.ops[-1] in ("7", "0x7")]
    stores = [i for i in refs if i.mnem == "mov"]
    assert [i.addr for i in stores] == ["seg9:0x3e00"]
    tests = [i for i in refs if i.mnem == "cmp"]
    assert len(tests) == 50
    assert _by_segment(tests) == {3: 2, 4: 9, 7: 3, 9: 8, 11: 3, 12: 3, 13: 5, 14: 15, 16: 2}


@pytest.mark.parametrize("off, size, count", [(0x94E, 2, 40), (0x9EB5, 1, 40), (0x9EB4, 1, 12), (0x186A, 2, 9)])
def test_race_word_references(ins, off, size, count):
    assert len(ins.refs(off, off + size - 1)) == count


def test_wall_slot_word_has_no_direct_operand(ins):
    assert ins.refs(0x3A26, 0x3A27) == []


def test_split_gap_writers(ins):
    """The direct writers of the gap dwords DGROUP:0x8e08 + 4i (the low word's store of each dword)."""
    from test_re_facts import is_write
    found = {i.addr for i in ins.insns
             if i.mem is not None and i.mem.ds and i.mem.disp == 0x8E08 and is_write(i)}
    assert found == {"seg4:0x1fbf", "seg4:0x2044", "seg4:0x20a7", "seg4:0x20bf", "seg4:0x2b51",
                     "seg4:0x2bd5", "seg14:0x155b"}


def test_tank_choice_cleared_at_briefing():
    """The loop of seg9:0x5d8d-0x5da4 stores -1 in the four words DGROUP:0x8e34 + 2i."""
    assert _bytes_fact("seg9:0x5d97", "c7 87 34 8e ff ff")
    assert _bytes_fact("seg9:0x5da0", "83 7e fc 04")


# ------------------------------------------------------------------ ships


def _s8(v):
    return v - 256 if v >= 128 else v


def _ratings(shp_rec, bod):
    """(name, team, the race's acc and top, the duel's a, t, d, mass, drag) of one MASTER.SHP record."""
    f, t, a = (_s8(v) for v in shp_rec[:3])
    body = struct.unpack_from("<H", shp_rec, 0x21)[0]
    b = bod[body * 44:(body + 1) * 44]
    big, drag = _s8(b[0x1B]), _s8(b[0x1C])
    m = _trunc(10 * big * (_trunc(a, 4) + 100), 100)
    duel_a = max(1, _trunc(10 * (10 * t - drag), m + 2 * f))
    duel_t = max(1, _trunc(345 * 5 * t, drag))
    duel_d = max(1, _trunc(m * a, 360))
    return {"name": shp_rec[0x0A:0x1F].split(b"\0")[0].decode("latin-1"), "team": shp_rec[3],
            "a": duel_a, "t": duel_t, "d": duel_d, "mass": m + 2 * f, "drag": drag}


@pytest.fixture(scope="module")
def ships(master):
    bod, shp = master
    return [_ratings(shp[k * 65:(k + 1) * 65], bod) for k in range(len(shp) // 65)]


def test_ship_counts(ships):
    assert len(ships) == 118
    assert sum(s["team"] == 7 for s in ships) == 6


def test_rating_ranges(ships):
    for key, lo, hi in (("a", 4, 28), ("t", 958, 5175), ("d", 5, 77)):
        assert (min(s[key] for s in ships), max(s[key] for s in ships)) == (lo, hi), key
    assert min(s["mass"] for s in ships) >= 180
    assert min(s["drag"] for s in ships) >= 18


@pytest.mark.parametrize("k, name, a, t, d", [
    (1, "TRANSFORMER", 11, 2829, 24), (8, "EAGLE", 9, 1791, 10), (45, "VIPER", 14, 4504, 24),
    (59, "SKY TALON", 14, 3967, 24), (109, "BLUE SHARK", 12, 3375, 24),
])
def test_named_ratings(ships, k, name, a, t, d):
    s = ships[k]
    assert (s["name"], s["a"], s["t"], s["d"]) == (name, a, t, d)


def test_slowest_and_fastest(ships):
    assert {s["name"] for s in ships if s["a"] == 4} >= {"FLYING SAUCER", "CUDDLY BEAR"}
    assert [s["name"] for s in ships if s["t"] == 958] == ["FLYING SAUCER"]
    assert [s["name"] for s in ships if s["t"] == 5175] == ["BERZERKER"]


def _similar(p, s):
    term = lambda full, mine, theirs: full - abs(_trunc((mine - theirs) * full, mine))
    return term(300, p["a"], s["a"]) + term(200, p["t"], s["t"]) + term(700, p["d"], s["d"])


def test_similar_scores(ships):
    by = {s["name"]: s for s in ships}
    assert _similar(by["TRANSFORMER"], by["BLUE SHARK"]) == 1135
    assert _similar(by["SKY TALON"], by["VIPER"]) == 1173
    assert all(_similar(s, s) == 1200 for s in ships)


@pytest.mark.parametrize("best, score", [
    (True, [("ROCKER", 846), ("ARCTIC ORCA", 820), ("HAWKEYE", 804), ("EVIL EYE", 705)]),
    (False, [("EAGLE", 793), ("ECO TALON", 776), ("BLUE CAVALIER", 772), ("WARBIRD", 748)]),
])
def test_toughest_and_weakest(ships, best, score):
    others = [s for s in ships if s["team"] != 7]
    if best:
        got = [(s["name"], 10 * (s["d"] + s["a"]) + s["t"] // 100) for s in others]
    else:
        got = [(s["name"], 10 * (100 - s["d"] - s["a"]) - s["t"] // 100) for s in others]
    got.sort(key=lambda x: -x[1])
    assert got[:4] == score
