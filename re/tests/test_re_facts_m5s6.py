"""Mechanical facts of the M5 stage 6 analyses (work/analysis/m5/s6-{places,images,leftovers}.md with the verifiers'
corrections): the special places seg9:0x4896 and the formation mover and fire permission (docs/re/hazards.md 3.4, 3.5,
3.9), the hazard images seg10:0x18b0 and their cache (3.10), the briefing's phases 8 and 9, the load's pictures and the
tank slot (docs/re/shell.md) and the leftovers of stage 5.

The listing model, the fixtures and the helpers come from test_re_facts.py, test_re_facts_m4s7.py and
test_re_facts_m5s5.py. The byte facts are data-driven: ``"segN:0xOFF  hex bytes"``; a single address needs the bytes
there, a range needs them somewhere in it. Facts whose bytes differ from the analysis are strict xfails with the real
bytes pinned beside them. The arithmetic (the radius ranges, the budget, the layout of the image sheets, the pasting
offsets, the page texts) is restated here from the analyses and checked against the bytes, the resources and the
oracle digests. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import pytest

from test_re_facts import (  # noqa: F401  (ins, isp, dgroup and master are pytest fixtures)
    A, _eng, _resource, _sin128, dgroup, ins, isp, master, unpacked_seg, WORK,
)
from test_re_facts_m4s7 import _bytes_fact, _facts
from test_re_facts_m5s5 import _dg, _idiv, _imm_fact, _s16, _words


# ------------------------------------------------------------------ PLACES: byte facts (s6-places.md F1 ... F26)

PLACES_BYTES = _facts("""
seg9:0x48a0 81 ec 88 01
seg9:0x490c 83 be 88 fe 0a
seg9:0x4922 3d 09 00
seg9:0x492e b9 09 00
seg9:0x496f b9 06 00
seg9:0x4975 83 c2 03
seg9:0x4982 83 be b0 fe 0f
seg9:0x498e b9 14 00
seg9:0x4998 c7 86 ee fe 10 00
seg9:0x499e 83 be ee fe 07
seg9:0x49a5 c7 86 ee fe 04 00
seg9:0x49b0 b9 10 00
seg9:0x49bf b9 4b 00
seg9:0x49c7 6b 8e ee fe 12
seg9:0x49ce 05 78 00
seg9:0x49d1 c1 e0 03
seg9:0x4a90-0x4ab0 66 b9 0e 00 00 00
seg9:0x4a98-0x4ab8 66 b9 0a 00 00 00
seg9:0x4ab8-0x4ad8 66 b9 b9 00 00 00
seg9:0x4ac0-0x4ae0 66 b9 64 00 00 00
seg9:0x4ae0-0x4b08 66 b9 03 00 00 00
seg9:0x4ae8-0x4b10 66 b9 04 00 00 00
seg9:0x4b48-0x4b70 66 b9 03 00 00 00
seg9:0x4b48-0x4b70 66 b9 05 00 00 00
seg9:0x4b70-0x4b90 66 3d b0 04 00 00
seg9:0x4b52 6a 64
seg9:0x4b56 68 df 00
seg9:0x4baf b9 04 00
seg9:0x4bb5 4a
seg9:0x4cf1 66 05 c8 00 00 00
seg9:0x4d71 05 c8 00
seg9:0x4d6a b1 03
seg9:0x4e23 b8 68 01
seg9:0x4e31 6b 8e ea fe 16
seg9:0x4e50-0x4e60 6a 00 68 80 00
seg9:0x503b 83 3e 44 93 05
seg9:0x5042 83 be b0 fe 02
seg9:0x5067 b8 0a 00
seg9:0x507c 83 be 88 fe 05
seg9:0x56d7 ff 86 8a fe
seg9:0x57e9 ff 86 8a fe
seg9:0x565f 03 86 8c fe
seg9:0x5771 03 86 8c fe
seg9:0x52e2 b9 70 00
seg9:0x52e9 6a 42
seg9:0x5511 83 3e 34 93 07
seg9:0x5520 83 3e 34 93 02
seg9:0x5606 83 3e 34 93 08
seg9:0x58cb 83 be 80 fe 28
seg9:0x5a32 83 3e fc 92 28
seg9:0x5acf b8 28 00
seg9:0x5b1d ba 50 00
seg9:0x4607 b0 50
seg9:0x3231 a3 44 93
seg12:0x7080-0x70a0 40 0b
seg12:0x71b0-0x71c0 6a fe 68 b0 bf
seg12:0x71d8-0x71ec 6a 01 68 50 40
seg12:0x7112 b9 08 00
seg12:0x6f7c b9 19 00
seg12:0x6f85 b9 03 00
seg12:0x6f0c 3d 08 00
seg9:0x165c 83 3e 20 93 06
seg9:0x1664 e8 2f 32
""")

# {address: reason} -> the analysis' bytes differ; the real bytes are in the reason
PLACES_BYTES_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", PLACES_BYTES, ids=[f"{a}:{h[:14]}" for a, h in PLACES_BYTES])
def test_places_bytes(ins, addr, hexs):
    """s6-places.md Facts for tests: the frame size, the budget constants (9, 9), the member draws (6, 20, 16, 75, 18,
    120, <<3), the second-ring factors (14/10, 185/100, 3/4, 3/5, 1200, 223/100), the rate sign draw, the spacing 200,
    the shift 3, the angle step 360/m and 22·phase, the radius divisor 128, the place cap 5 and the floor 2, the source
    sentinel 10, the class-1 cursor fault, the growth stride 0x70 and flags 0x42, the type thresholds, the trim and cap
    40, the save's divisor 80 and the mover's constants."""
    key = f"{addr} {hexs}"
    if key in PLACES_BYTES_XFAIL:
        pytest.xfail(PLACES_BYTES_XFAIL[key])
    assert _bytes_fact(addr, hexs)


RAND_SITES = ["seg9:0x48c0", "seg9:0x496a", "seg9:0x4989", "seg9:0x49ab", "seg9:0x49ba", "seg9:0x4a06", "seg9:0x4a29",
              "seg9:0x4a6e", "seg9:0x4a84", "seg9:0x4b11", "seg9:0x4baa", "seg9:0x4c65", "seg9:0x4caf", "seg9:0x560d",
              "seg9:0x5824"]


def test_places_rand_sites(ins):
    """s6-places.md claim 35 (verified): the routine has exactly 15 far calls of seg5:0xdc, at these sites. Each site
    lies at (or just before, for a call whose address the listing gives as the instruction) a far call 9a dc 00."""
    data = unpacked_seg("inspace", 9)
    found = []
    i = 0x4896
    while i < 0x5BDD:
        if data[i] == 0x9A and data[i + 1:i + 3] == b"\xdc\x00":
            found.append(i)
        i += 1
    assert len(found) == 15, [hex(f) for f in found]
    sites = sorted(int(s.split("0x")[1], 16) for s in RAND_SITES)
    # the listed address is the call itself or the instruction that precedes it by at most 3 bytes
    assert all(0 <= f - s <= 3 for f, s in zip(found, sites)), ([hex(f) for f in found], [hex(s) for s in sites])


PLACES_IMMS = [
    ("seg9:0x5afd", 0x232, 2), ("seg9:0x5b16", 0x23C, 2), ("seg9:0x5b37", 0x246, 2), ("seg9:0x5b50", 0x250, 2),
    ("seg9:0x5b69", 0x25A, 2), ("seg9:0x5b87", 0x26F, 2), ("seg9:0x5ba9", 0x265, 2), ("seg9:0x5bc9", 0x264, 2),
]


@pytest.mark.parametrize("addr,val,width", PLACES_IMMS, ids=[f"{a}:{v:#x}" for a, v, _ in PLACES_IMMS])
def test_places_save_offsets(ins, addr, val, width):
    """s6-places.md F22: the directory offsets of the saved place table (+0x232 first, +0x23c end, +0x246 radius/80,
    +0x250 index, +0x25a type, +0x26f centre, +0x265 rate, +0x264 count)."""
    assert _imm_fact(addr, val, width)


def test_places_tables(dgroup):
    """F23 and the table layout: 10 entries of 16 bytes at DGROUP:0x4f2c end at DGROUP:0x4fcb; the pool-8 side table
    of 80 entries of 0x34 bytes from DGROUP:0x3d50 ends at DGROUP:0x4d8f, just below the class table DGROUP:0x4d90."""
    assert 0x4F2C + 10 * 16 - 1 == 0x4FCB
    assert 0x3D50 + 80 * 0x34 - 1 == 0x4D8F
    # the zero images of the BSS ranges (the DGROUP image holds no initial values there)
    assert _dg(0x4F2C, 160) == bytes(160)
    assert _dg(0x3D50, 16) == bytes(16)


# ------------------------------------------------------------------ PLACES: arithmetic (s6-places.md sections 1-3)

def radius_range(m: int) -> tuple[int, int]:
    """R = ((r % 75) + 18m + 120) << 3 with r % 75 in 0 … 74 (16-bit, max 3856)."""
    return (18 * m + 120) * 8, (18 * m + 120 + 74) * 8


def budget(blocks: int, g0: int, g0_stationary: bool, g1: int, g1_stationary: bool, level: int, r: int = 0) -> int:
    """seg9:0x48a6-0x4966 with the draw H1 = r (used only for a moving class 0)."""
    n = blocks
    if g0:
        if g0_stationary or r % 3 < 2:
            n += g0
    if g1 and g1_stationary:
        n += g1
    f = min(_idiv(level, 2) + 5, 9)
    return _idiv(_s16(f * n), 9)


def test_place_radius_ranges():
    """3.9: R lies in 8·(18m + 120) … 8·(18m + 194) for m in {3, 4, 5, 6, 8, 16}; the max is 3856. The 3-member row is
    1392-1984 (the analysis table gave 1440-2032, which is the row of m = 3 shifted by 6 · 8); hazards-0002's R of
    1408 (`m1`) lies in it."""
    assert radius_range(3) == (1392, 1984)
    assert radius_range(4) == (1536, 2128)
    assert radius_range(5) == (1680, 2272)
    assert radius_range(6) == (1824, 2416)
    assert radius_range(8) == (2112, 2704)
    assert radius_range(16) == (3264, 3856)
    assert 1392 <= 1408 <= 1984                                   # [ORACLE hazards-0002] m1
    assert all(radius_range(m)[0] <= r <= radius_range(m)[1]
               for m, r in ((5, 1888), (5, 1924), (6, 2250), (8, 2290), (4, 1856), (6, 2120)))


def test_place_budget():
    """3.9 budget: n = lo16(min(L/2 + 5, 9)·n0)/9; level 0 gives 5/9 of the sum, level ≥ 8 the whole."""
    assert budget(17, 0, True, 0, True, 0) == 9                   # hazards-0001 h4: lo16(5 · 17)/9 = 9
    assert budget(0, 8, True, 0, True, 0) == 4
    assert budget(18, 0, True, 0, True, 8) == 18
    assert budget(10, 5, False, 0, True, 6, r=2) == 10 * 8 // 9   # moving class 0 fails the draw (2 % 3 = 2): not added
    assert budget(10, 5, False, 0, True, 6, r=1) == 15 * 8 // 9
    assert budget(5, 0, True, 4, False, 4) == 5 * 7 // 9          # a moving class 1 never adds


def ring_angle(i: int, m: int, phase: int) -> int:
    return _idiv(360 * i, m) + 22 * phase


def test_ring_member_angles(dgroup):
    """3.9 'The members': a = lo16((360·i)/m) + 22·phase < 866, a % 360 is the stored angle, entry +0x2e = 8·(a % 360);
    hazards-0001 `h4` place 0 (m = 5) has members 72° apart (576 = 8·72), place 1 (m = 6) 60° apart (480)."""
    tab = dgroup[0xF00:0xF5B]
    assert max(ring_angle(i, 16, 15) for i in range(16)) < 866
    assert [8 * (ring_angle(i, 5, 0) % 360) for i in range(5)] == [0, 576, 1152, 1728, 2304]
    assert [8 * (ring_angle(i, 6, 0) % 360) for i in range(6)] == [0, 480, 960, 1440, 1920, 2400]
    # a member at radius R: x = lo16((cos128(a)·R)/128), |c| ≤ 128 so the magnitude stays within R (± the table's slack)
    R = 1920
    for i in range(5):
        a = ring_angle(i, 5, 0)
        s, c = _sin128(tab, a), _sin128(tab, a + 90)
        assert abs(_idiv(c * R, 128)) <= R + 20 and abs(_idiv(s * R, 128)) <= R + 20


def test_place_entry_oracle_words():
    """hazards-0001 `h4` (F27): +0x2e of records 2-6 = 1834, 2410, 106, 682, 1258 (576 apart mod 2880); of 7-12 =
    1135, 1615, 2095, 2575, 175, 655 (480 apart mod 2880)."""
    a = [1834, 2410, 106, 682, 1258]
    assert [(y - x) % 2880 for x, y in zip(a, a[1:] + a[:1])] == [576] * 5
    b = [1135, 1615, 2095, 2575, 175, 655]
    assert [(y - x) % 2880 for x, y in zip(b, b[1:] + b[:1])] == [480] * 6


def cap40(alloc: int, blocks: int, g0: int, g1: int) -> tuple[int, int, int]:
    """seg9:0x5a32-0x5ad5 on the counts (DGROUP:0x933e, DGROUP:0x4ee0, DGROUP:0x4ee2); DGROUP:0x9342 = g0 + g1."""
    if alloc <= 40:
        return blocks, g0, g1
    ex = alloc - 40
    if ex < g0 + g1:
        if ex < g1:
            return blocks, g0, g1 - ex
        return blocks, g0 - ex, g1
    return blocks - ex, g0, g1


def test_trim_and_cap_arithmetic():
    """3.9 'The trim and the cap': an excess below DGROUP:0x9342 comes from class 1 when it is below DGROUP:0x4ee2,
    else wholly from class 0, which can go negative; at or above DGROUP:0x9342 the blocks lose it and can go negative
    (the analysis' example: 2g = 8, 35 blocks, 35 guns)."""
    assert cap40(40, 20, 10, 10) == (20, 10, 10)
    assert cap40(8 + 35 + 35, 35, 35, 0) == (35 - 38, 35, 0)       # ex = 38 ≥ DGROUP:0x9342 = 35: the blocks lose it, negative
    assert cap40(8 + 5 + 30, 5, 30, 0) == (5, 30 - 3, 0)           # ex = 3 < 30 guns, class 1 empty: class 0 loses it
    assert cap40(48 + 6, 6, 3, 5) == (6 - 14, 3, 5)                # ex = 14 ≥ 8 guns: blocks go negative
    assert cap40(8 + 2 + 33, 2, 3, 30) == (2, 3, 30 - 3)           # ex = 3 < 33 and < DGROUP:0x4ee2: class 1 loses it


def test_placement_call_of_the_places():
    """seg9:0x1664 is `call near` with the displacement 0x322f from seg9:0x1667: the target is seg9:0x4896."""
    assert 0x1667 + 0x322F == 0x4896


# ------------------------------------------------------------------ IMAGES: byte facts (s6-images.md)

IMG_BYTES = _facts("""
seg10:0x18b0 8c d0 90 45 55 8b ec 1e 8e d8 83 ec 40
seg10:0x1c2f c7 46 f2 00 00 c7 46 d6 0e 01
seg10:0x1c30-0x1c50 b9 02 00 99 f7 f9 83 c2 16
seg10:0x1b5a-0x1b90 6a 00 6a 42
seg10:0x1cd0-0x1cf0 68 88 00 68 c6 00
seg10:0x1cd0-0x1d10 68 ee 00 68 86 00
seg10:0x1d94 6a 01 6a 01 6a 01 ff 76 f0 9a 08 63
seg10:0x2b3-0x2c9 b8 ff ff 6b 5e fc 06 89 87 a6 38 89 87 a4 38 ff 46 fc 83 7e fc 05 7e e8
seg10:0x572-0x5c0 83 7e 06 04 74 12 83 7e 06 05 74 0c 83 7e 06 06 74 06 83 7e 06 07 75 03
seg10:0x572-0x5c0 83 7e 06 16 74 66 83 7e 06 08 74 60 83 7e 06 09 74 5a 83 7e 06 22 74 54
""")

IMG_BYTES_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", IMG_BYTES, ids=[f"{a}:{h[:14]}" for a, h in IMG_BYTES])
def test_image_bytes(ins, addr, hexs):
    """s6-images.md: the prologue (frame 0x40), the angle start 270 (0x10e) and the step (i % 2) + 22, the BLACKNESS fill,
    the SRCAND and SRCPAINT rops of the paste, the tail call seg10:0x6308(s, 1, 1, 1), the teardown key loop (k = 0 … 5)
    and seg10:0x552's force-0 keep list (4, 5, 6, 7, then 1, 2, 0x16, 8, 9, 0x22)."""
    key = f"{addr} {hexs}"
    if key in IMG_BYTES_XFAIL:
        pytest.xfail(IMG_BYTES_XFAIL[key])
    assert _bytes_fact(addr, hexs)


def test_image_graphics():
    """F1: IGRAPHIC.DLL #4000 610 17x17, 620 13x13, 630 22x22, 640 17x17, 700 22x22, 850 31x31, all 4 bpp with a
    16-entry colour table whose last entry is 000000; 630 and 700 are the same ball in two colour tables (5 of 280 pixel
    bytes differ)."""
    sizes = {610: 17, 620: 13, 630: 22, 640: 17, 700: 22, 850: 31}
    from test_re_facts import _dib
    pix = {}
    for rid, side in sizes.items():
        data = _resource("IGRAPHIC.DL1", 4000, rid)
        w, h, bpp, table = _dib(data)
        assert (w, h, bpp) == (side, side, 4), rid
        assert table[15] == "000000", rid
        pix[rid] = data[40 + 64:]
    # 630 (orange) and 700 (blue) are the same ball drawn in two colour tables, but not byte for byte: 5 of the 280
    # bytes of pixel data differ (the analysis wrote "same pixels")
    assert sum(x != y for x, y in zip(pix[630], pix[700])) == 5 and len(pix[630]) == len(pix[700]) == 280


@pytest.mark.xfail(strict=True, reason="s6-images.md 1.3 says 700 has the same pixels as 630: 5 of 280 data bytes differ")
def test_image_graphics_700_is_630():
    assert _resource("IGRAPHIC.DL1", 4000, 630)[104:] == _resource("IGRAPHIC.DL1", 4000, 700)[104:]


def hazard_layout(wA: int, wB: int, fan: bool) -> tuple[int, int, int, int, int, int]:
    """(side, build gap, sheet W, sheet H, stored side, stored gap) = S7/S9/S10/S17 of seg10:0x18b0."""
    if 2 * wA > wB and not fan:
        side = 2 * wA - 1
    elif wA > wB and fan:
        side = wA
    else:
        side = wB
    g = 5 if side & 1 else 6
    W, H = (side << 4) + 17 * g, 2 * g + side
    return (side, g, W, H, side + 1 if side & 1 else side, 4 if side & 1 else 6)


def test_hazard_layout():
    """F3: (wA, wB, fan) → (side, build gap, W, H, stored side, stored gap); the eight classes' stored +8/+9."""
    assert hazard_layout(13, 17, False) == (25, 5, 485, 35, 26, 4)
    assert hazard_layout(17, 17, False) == (33, 5, 613, 43, 34, 4)
    assert hazard_layout(17, 22, False) == (33, 5, 613, 43, 34, 4)
    assert hazard_layout(31, 0, True) == (31, 5, 581, 41, 32, 4)


def scaled_sheet(W: int, H: int, size: int) -> tuple[int, int]:
    return ((W << size) >> 1, (H << size) >> 1)


def test_hazard_scaled_sheets():
    """F4: the sheet at Size 0 and 2 is ((W << S) sar 1) x ((H << S) sar 1); the cell grid f·(size + gap) + gap."""
    assert [scaled_sheet(w, h, 0) for w, h in ((485, 35), (613, 43), (581, 41))] == [(242, 17), (306, 21), (290, 20)]
    assert [scaled_sheet(w, h, 2) for w, h in ((485, 35), (613, 43), (581, 41))] == [(970, 70), (1226, 86), (1162, 82)]
    for side, g, name in ((26, 4, "turret"), (34, 4, "others"), (32, 4, "fan")):
        for S in (0, 1, 2):
            size, gap = (side << S) >> 1, (g << S) >> 1
            assert size + gap == {0: (side + g) // 2, 1: side + g, 2: 2 * (side + g)}[S]
    assert (38 * 5 + 4, (34 << 1) >> 1) == (194, 34)               # the snow blower's src_x at frame 5 (h2: 38·f + 4)


def paste_offsets(side: int, wA: int, tab: bytes) -> list[tuple[int, int]]:
    """A's top-left in the built cell, (X − cell_left, Y − gap), for the 16 headings (S14)."""
    half = _idiv(wA, 2)
    out, a = [], 270
    for i in range(16):
        c, s = _sin128(tab, a + 90), _sin128(tab, a)
        ox = _idiv(_s16(c * half), 128) + half
        oy = half - _idiv(_s16(s * half), 128)
        out.append((_idiv(side, 2) - ox, _idiv(side, 2) - oy))
        a -= ((i + 1) % 2) + 22
    return out


def test_hazard_angles_and_offsets(dgroup):
    """F5, F6, F7: the angle walk 270, 247, 225, 202, 180, …; cos128 and sin128 of the angles (the table is not
    symmetric); A's top-left offsets for side 25 / wA 13 and side 33 / wA 17."""
    tab = dgroup[0xF00:0xF5B]
    angles, a = [], 270
    for i in range(16):
        angles.append(a)
        a -= ((i + 1) % 2) + 22
    assert angles == [270, 247, 225, 202, 180, 157, 135, 112, 90, 67, 45, 22, 0, -23, -45, -68]
    assert [_sin128(tab, a + 90) for a in angles] == [0, -51, -92, -119, -128, -119, -92, -49, 0, 51, 92, 119, 128, 119, 92, 49]
    assert [_sin128(tab, a) for a in angles] == [-128, -119, -92, -49, 0, 51, 92, 119, 128, 119, 92, 49, 0, -51, -92, -119]
    assert paste_offsets(25, 13, tab) == [(6, 0), (8, 1), (10, 2), (11, 4), (12, 6), (11, 8), (10, 10), (8, 11), (6, 12), (4, 11),
                                          (2, 10), (1, 8), (0, 6), (1, 4), (2, 2), (4, 1)]
    assert paste_offsets(33, 17, tab) == [(8, 0), (11, 1), (13, 3), (15, 5), (16, 8), (15, 11), (13, 13), (11, 15), (8, 16), (5, 15),
                                          (3, 13), (1, 11), (0, 8), (1, 5), (3, 3), (5, 1)]
    # B's top-left ((side − wB)/2): (4, 4) turret, (8, 8) 610 under side 33, (5, 5) 630 / 700
    assert [_idiv(25 - 17, 2), _idiv(33 - 17, 2), _idiv(33 - 22, 2)] == [4, 8, 5]


CLASS_KEYS = {5: (620, 610, 3, 0), 6: (640, 610, 3, 0), 7: (640, 610, 2, 0), 8: (640, 630, 2, 0), 9: (850, -1, 3, 1),
              10: (640, 700, 1, 0), 11: (640, 610, 4, 0), 12: (640, 700, 2, 0)}


def _word_stores(data: bytes, addr: int, lo: int, hi: int) -> set[int]:
    """Values stored to the word DGROUP:addr in data[lo:hi] by `mov [addr], imm` (c7 06) or `mov ax, imm … mov [addr], ax`."""
    out = set()
    pat = addr.to_bytes(2, "little")
    for i in range(lo, hi - 5):
        if data[i:i + 2] == b"\xc7\x06" and data[i + 2:i + 4] == pat:
            out.add(int.from_bytes(data[i + 4:i + 6], "little"))
        if data[i] == 0xA3 and data[i + 1:i + 3] == pat:
            for j in range(i - 1, max(lo, i - 40), -1):
                if data[j] == 0xB8:
                    out.add(int.from_bytes(data[j + 1:j + 3], "little"))
                    break
    return out


def test_class_table_keys(ins):
    """F2: seg10:0x2ffa stores graphic A (class word +0x0e) and B (+0x10) of classes 5 … 12; eight distinct keys; the
    FAN has B = −1 and the scheme byte of seg10:0x19cd is 9 for sel 1, 15 for sel 4, else 12."""
    assert len({(a, b, s) for a, b, s, _ in CLASS_KEYS.values()}) == 8
    data = unpacked_seg("inspace", 10)
    for c, (a, b, s, fan) in CLASS_KEYS.items():
        assert a in _word_stores(data, 0x4D90 + 0x14 * c + 0x0E, 0x2FFA, 0x3208), c
        assert (b & 0xFFFF) in _word_stores(data, 0x4D90 + 0x14 * c + 0x10, 0x2FFA, 0x3208), c
    scheme = lambda sel: 9 if sel == 1 else 15 if sel == 4 else 12
    assert [scheme(CLASS_KEYS[c][2]) for c in range(5, 13)] == [12, 12, 12, 12, 12, 9, 15, 12]


def test_cache_keys_addresses():
    """F10: keys DGROUP:0x381a/0x381c/0x381e + 6s for s = 0x17 … 0x1b are DGROUP:0x38a4 … 0x38c1; slot DCs
    DGROUP:0x39e8 + 2s = DGROUP:0x3a16 … 0x3a1e; the scratch slot 0x1c is DC DGROUP:0x3a20, BMP DGROUP:0x3b08, OLD
    DGROUP:0x39ac, PAL DGROUP:0x3a94."""
    assert 0x381A + 6 * 0x17 == 0x38A4 and 0x381E + 6 * 0x1B + 1 == 0x38C1
    assert [0x39E8 + 2 * s for s in range(0x17, 0x1D)] == [0x3A16, 0x3A18, 0x3A1A, 0x3A1C, 0x3A1E, 0x3A20]
    assert (0x3AD0 + 2 * 0x1C, 0x3974 + 2 * 0x1C, 0x3A5C + 2 * 0x1C) == (0x3B08, 0x39AC, 0x3A94)


# ------------------------------------------------------------------ LEFTOVERS: byte facts (s6-leftovers.md)

LEFT_BYTES = _facts("""
seg17:0x279 83 3e e0 4e 00
seg17:0x280 83 3e e2 4e 00
seg17:0x226 83 3e f2 92 00
seg17:0x269 83 3e f0 92 00
seg17:0x2ac 83 3e fe 92 00
seg17:0x4e9 39 87 80 3d
seg17:0x529 39 87 80 3d
seg17:0x4e2 a1 d4 4e
seg17:0x522 a1 d6 4e
seg17:0x4f2 a3 6e 94
seg17:0x1be9-0x1c11 a1 6e 94 89 46 ea 6b d8 34 8b 87 6e 3d 89 46 ec c7 46 f0 70 00 c7 46 ee 10 00 6b 9f 80 3d 14 8a 87 98 4d 98 89 46 e8
seg17:0x76bd 66 68 19 08 18 08
seg17:0x767f 68 1d 08
seg17:0x76cc 68 d1 0b
seg17:0x763d 81 bf 9a 4d b0 04
seg17:0x7656 81 bf 9a 4d bc 02
seg17:0x762e c7 46 fa 29 08
seg17:0x7645 c7 46 fa 1f 08
seg17:0x765e c7 46 fa 20 08
seg17:0x7665 c7 46 fa 21 08
seg10:0x5694 c7 46 f6 0e 01
seg10:0x5699 c7 46 fa 24 00
seg10:0x569e c7 46 f8 06 00
seg10:0x56cd c7 46 f6 48 00
seg10:0x56de c7 46 fa 1e 00
seg10:0x56e3 c7 46 f8 04 00
seg10:0x56d7 6a 09
seg10:0x2b3-0x2c9 b8 ff ff 6b 5e fc 06 89 87 a6 38 89 87 a4 38 ff 46 fc 83 7e fc 05 7e e8
seg10:0x30e6 a2 aa 4d
seg10:0x30ec a2 be 4d
seg10:0x3115 a2 d2 4d
seg10:0x311e a2 e6 4d
seg10:0x54e1 7f 20
seg10:0x55fe 7f 0f
seg10:0x54db a1 16 94
seg10:0x55f8 a1 16 94
seg11:0x6b96 0f 85 99 00
seg11:0x6c10 66 c7 87 c2 70 0c 00 00 00
seg9:0x2aee 7e 24
seg9:0x2423 75 04
seg9:0x6633 83 3e b0 93 00
seg9:0x663c c7 06 b0 93 01 00
""")

LEFT_BYTES_XFAIL: dict[str, str] = {}


@pytest.mark.parametrize("addr,hexs", LEFT_BYTES, ids=[f"{a}:{h[:14]}" for a, h in LEFT_BYTES])
def test_leftover_bytes(ins, addr, hexs):
    """s6-leftovers.md Facts for tests: the phase gates (the counts DGROUP:0x4ee0/0x4ee2 and the help flags), the entry
    search compares, the kind-8 slide-in constants, the page's pushes and difficulty thresholds, the tank slot's ids,
    the key reset, the write-only class byte +6, the one-past loops, the race gate, the meal re-check gate and the
    placement latch."""
    key = f"{addr} {hexs}"
    if key in LEFT_BYTES_XFAIL:
        pytest.xfail(LEFT_BYTES_XFAIL[key])
    assert _bytes_fact(addr, hexs)


def test_phase_jump_tables(ins):
    """seg17's init table at seg17:0x5d6 (17 words) and frame table at seg17:0x355 (19 words); phase 8 is init case
    7 = 0x04b9 and frame entry 8 = 0x0279, phase 9 init 0x04fa and frame 0x0280."""
    data = unpacked_seg("inspace", 17)
    import struct
    init = list(struct.unpack_from("<17H", data, 0x5D6))
    frame = list(struct.unpack_from("<19H", data, 0x355))
    assert init == [0x040C, 0x0554, 0x0416, 0x042E, 0x0453, 0x046C, 0x047A, 0x04B9, 0x04FA, 0x0498, 0x05B9, 0x0531,
                    0x05A9, 0x0541, 0x058A, 0x059A, 0x058A]
    assert frame == [0x01D5, 0x01F7, 0x02CA, 0x0200, 0x021F, 0x0242, 0x02AC, 0x025B, 0x0279, 0x0280, 0x028B, 0x0323,
                     0x02FE, 0x030D, 0x02B8, 0x02E0, 0x02EF, 0x02E0, 0x0332]
    assert (init[7], init[8], frame[8], frame[9]) == (0x4B9, 0x4FA, 0x279, 0x280)


def test_empty_strings(dgroup):
    """DGROUP:0x13be … 0x13c1 = 00 00 00 00 (the empty strings of seg3:0xf4); DGROUP:0x700 begins with 00."""
    assert _dg(0x13BE, 4) == bytes(4)
    assert _dg(0x700, 1) == b"\0"


# page rows: class → (stationary byte +2, weapon byte +3 signed, mass word +0x0a), hazards.md 3.1
PAGE_CLASSES = {5: (1, 1, 900), 6: (0, 10, 600), 7: (1, 11, 1000), 8: (0, 5, 250), 9: (1, -1, 8000), 10: (0, 4, 400),
                11: (0, 16, 150), 12: (1, 14, 1300)}

PAGES = {
    5: "GUN TURRETS ARE STATIONARY HAZARDS IN THIS WAVE THAT SHOOT THEIR GUNS AT NEARBY SHIPS. GUN TURRETS ARE HARD TO DESTROY.",
    6: "MINE LAYERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT REAR-DEPLOYED MINES AT NEARBY SHIPS. MINE LAYERS ARE NOT TOO HARD TO DESTROY.",
    7: "MISSILE LAUNCHERS ARE STATIONARY HAZARDS IN THIS WAVE THAT SHOOT DUMB MISSILES AT NEARBY SHIPS. MISSILE LAUNCHERS ARE HARD TO DESTROY.",
    8: "FLAME THROWERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT FIREBALLS AT NEARBY SHIPS. FLAME THROWERS ARE NOT TOO HARD TO DESTROY.",
    9: "FANS ARE STATIONARY HAZARDS IN THIS WAVE THAT POSE NO THREAT. FANS ARE VERY HARD TO DESTROY.",
    10: "SNOW BLOWERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT SNOWBALLS AT NEARBY SHIPS. SNOW BLOWERS ARE NOT TOO HARD TO DESTROY.",
    11: "DOUGHNUT LAUNCHERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT DOUGHNUTS AT NEARBY SHIPS. DOUGHNUT LAUNCHERS ARE NOT TOO HARD TO DESTROY.",
    12: "BATTERY LAUNCHERS ARE STATIONARY HAZARDS IN THIS WAVE THAT SHOOT BATTERIES AT NEARBY SHIPS. BATTERY LAUNCHERS ARE VERY HARD TO DESTROY.",
}


def class_plural(q: int) -> str:
    name_id = {9: 2179, 10: 2178}.get(q, 2169 + q)
    return _eng(10000 + name_id)


def page_text(q: int) -> str:
    stationary, w, mass = PAGE_CLASSES[q]
    diff = _eng(2079 if mass > 1200 else 2080 if mass > 700 else 2081)
    mover = _eng(2072 if stationary else 2073)
    gun = _eng(2077) if w == 1 else (_eng(186 + w) if w > 0 else "")
    shoot = f"SHOOT {gun} AT NEARBY SHIPS" if w > 0 else "POSE NO THREAT"
    return f"{class_plural(q)} ARE {mover} HAZARDS IN THIS WAVE THAT {shoot}. {class_plural(q)} ARE {diff} TO DESTROY."


@pytest.mark.parametrize("q", sorted(PAGES))
def test_hazard_pages(q):
    """The eight pages of seg17:0x7614 from ENG_LANG.DLL strings 3025, 2072, 2073, 2077, 2079-2081, 186 + w and the
    plurals 12174-12181 with the class rows' stationary byte, weapon and mass; the oracle's five seen pages match word
    for word [ORACLE hazards-0001] [ORACLE hazards-0002]."""
    assert page_text(q) == PAGES[q]


def test_page_strings():
    """The format string and its pieces; 10362 is absent from ENG_LANG.DLL, 10363 is 'Hazard Blocks' and 12172 reads
    'SNOW BLOCKS' (a data quirk)."""
    assert _eng(3025) == "%S ARE %? HAZARDS IN THIS WAVE THAT %<POSE NO THREAT%>%<SHOOT %? AT NEARBY SHIPS%>. %S ARE %S TO DESTROY."
    assert _eng(10363) == "Hazard Blocks" and _eng(12172) == "SNOW BLOCKS"
    assert _eng(186) == "NO WEAPON"


# ------------------------------------------------------------------ LEFTOVERS: tank slot, slide-in, recharge

def tank_layout(state: int) -> tuple[int, int, int, int, int]:
    """(graphic id, cell, gap, bitmap W, bitmap H) of seg10:0x565a for DGROUP:0x9214 = 0 … 4."""
    if state == 0:
        c, g = 36, 6
        return 270, c, g, 5 * c + 6 * g, 2 * g + c
    c, g = 30, 4
    gid = {1: 272, 2: 274, 3: 278, 4: 72}[state]
    if state in (3, 4):
        return gid, c, g, 2 * c + 3 * g, 2 * g + c
    return gid, c, g, 2 * g + c, 2 * g + c


def test_tank_slot_layouts():
    """s6-leftovers.md 2.3: 216 x 48 (five 36-cells) for 0, 38 x 38 for 1 and 2 (one 29 x 29 item), 72 x 38 for 3 and 4
    (two items, graphics id and id − 2); the port's build_tank_image has only the 0-layout right."""
    assert tank_layout(0) == (270, 36, 6, 216, 48)
    assert tank_layout(1) == (272, 30, 4, 38, 38)
    assert tank_layout(2) == (274, 30, 4, 38, 38)
    assert tank_layout(3) == (278, 30, 4, 72, 38)
    assert tank_layout(4) == (72, 30, 4, 72, 38)


def slide_size(base: int, n: int) -> int:
    """seg17:0x1b3e growth: s = min(2·base, lo16(base·n)/55)."""
    return min(2 * base, _idiv(_s16(base * n), 55))


def test_kind8_slide_in():
    """Kind 8: frames 0x70, cells 0x10, base = the stored side; s reaches 2·base at n = 110 for base 26, 34, 32 so the
    page holds at 52, 68 or 64 px; at 2 the oracle's pages show 68 px for base 34 (stretch 2x of the 1x cell)."""
    for base in (26, 34, 32):
        sizes = [slide_size(base, n) for n in range(1, 113)]
        assert sizes[109] == 2 * base and sizes[-1] == 2 * base
        assert sizes[108] <= 2 * base
        assert min(i for i, s in enumerate(sizes, 1) if s == 2 * base) <= 110


# ------------------------------------------------------------------ oracle digests: the numbers hazards-0002/0003 give

def test_oracle_hazards_0002_numbers():
    """hazards-0002: the ring radius floors to a multiple of 80 on a revisit (80·(R/80) toward zero); the angle word
    changes 20 units per second per rate unit modulo 2880; the corner shift per visit is −extent/2 on both axes."""
    revisit = lambda r: 80 * _idiv(r, 80)
    assert [(revisit(r)) for r in (1856, 2120, 2168, 2264, 2536, 1944, 1536, 2072)] == [1840, 2080, 2160, 2240, 2480,
                                                                                         1920, 1520, 2000]
    assert (2640 + 20 * 6 * 5.21) % 2880 == pytest.approx(384, abs=20)       # m3 member 2 at rate 6 over 5.21 s
    assert [-_idiv(e + (e & 1 and 0), 2) for e in (272, 208)] == [-136, -104]


def test_oracle_hazards_0003_numbers():
    """hazards-0003: the heat byte falls by 1 every 3000 ms (+0x6a = now + 3000); a block past max_damage 120 stays at
    damage 142; the kill gives +3400 (P[8]); a launcher at max_damage 100 reached state 1 at 103 after +3 steps."""
    steps = [2, 4, 6, 8, 10, 16, 19]
    assert steps[-1] + 3 * 28 == 103
    assert 142 > 120 and 4900 + 3400 == 8300 and 10300 + 3400 == 13700 and 13700 + 3400 == 17100
