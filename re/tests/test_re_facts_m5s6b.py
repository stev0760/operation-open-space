"""Mechanical facts of the readings M5 stage 6 part B landed (docs/re/hazards.md 3.6 and 3.13, docs/re/world.md
"Update loop", docs/re/shell.md "Screen states" and "Phases 8 and 9", docs/re/rng.md "Seeds"): the readings the
implementers made from the listing and the stage's reviewer confirmed (work/world/m5s6/review.md, "Readings no
verifier has checked"), and the arithmetic of the fixer's reading of the category draws' stall (work/world/m5s6/
fix-report.md, "Readings no verifier has checked"), whose bytes are world.md's.

The listing model, the fixtures and the helpers come from test_re_facts.py and test_re_facts_m4s7.py. The byte facts
are data-driven: ``"segN:0xOFF  hex bytes"``; a single address needs the bytes there, a range needs them somewhere in
it. The arithmetic (the oscillator's run, the window message the dispatch reaches, the kind-0 stall of the category
draws) is restated here from the bytes. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import pytest

from test_re_facts import ins  # noqa: F401  (a pytest fixture)
from test_re_facts_m4s7 import _bytes_fact, _facts


FACT_BYTES = _facts("""
seg12:0x6375 a1 06 0d
seg12:0x6378 01 06 08 0d
seg12:0x637c 83 3e 08 0d 04
seg12:0x6381 7f 07
seg12:0x6383 83 3e 08 0d 02
seg12:0x6388 7d 04
seg12:0x638a f7 1e 06 0d
seg10:0x208 a1 f4 90
seg10:0x214 6a 01
seg10:0x217 e8 14 00
seg10:0x21d 0b c0
seg10:0x21f 74 ec
seg10:0x221 48
seg10:0x222 74 f0
seg10:0x224 b8 01 00
seg2:0x2b5 2d 08 00
seg2:0x2b8 0f 84 f0 04
seg2:0x306 2d 0b 01
seg2:0x309 0f 84 be 02
seg2:0x5cb 83 3e 0e 92 00
seg9:0x42b2 c6 87 22 18 01
seg9:0x3f04 b9 05 00
seg9:0x3f60 3d 78 00
seg9:0x3f70 83 7e e8 00
seg9:0x3f74 74 84
seg9:0x16c5 89 8f 82 3d
seg9:0x16d0 26 c6 40 54 01
seg9:0x16d5 83 7e be 00
seg9:0x1863 39 46 fa
seg9:0x1866 7c d6
seg9:0x1b22 26 39 47 2c
seg9:0x1b26 7d 0a
seg9:0x1b2c 26 c7 41 18 01 00
seg12:0x576b 0b d2
seg12:0x576d 75 1e
seg12:0x5747 c7 87 76 3d ff ff
seg12:0x574d c7 87 7c 3d 20 4e
seg12:0x6805 8b 0e a0 05
seg12:0x6809 80 e1 fe
seg12:0x680c c1 e1 02
seg13:0x5c9d 66 c7 46 ec 00 00 20 00
seg13:0x5ca5 c7 46 f0 cc 00
seg17:0x4ef 8b 46 fc
seg17:0x4f2 a3 6e 94
""")


@pytest.mark.parametrize("addr,hexs", FACT_BYTES, ids=[f"{a}:{h[:14]}" for a, h in FACT_BYTES])
def test_fact_bytes(ins, addr, hexs):
    assert _bytes_fact(addr, hexs)


def test_block_oscillator_runs_one_to_five():
    # seg12:0x6375-0x638e: d08 += d06, then the step is negated when d08 > 4 (`jg`) or d08 < 2 (`jge` 2 skips);
    # the value itself is kept, so 5 and 1 hold for one pass each. DGROUP:0xd06 = 1 and DGROUP:0xd08 = 2 in the image.
    d06, d08 = 1, 2
    seen = []
    for _ in range(12):
        d08 += d06
        if d08 > 4 or d08 < 2:
            d06 = -d06
        seen.append(d08)
    assert seen == [3, 4, 5, 4, 3, 2, 1, 2, 3, 4, 5, 4]
    assert min(seen) == 1 and max(seen) == 5


def test_seg2_dispatch_reaches_query_new_palette():
    # The message switch of seg2:0x297-0x309 steps the message down with dec and sub; the case at seg2:0x2b8 is
    # WM_PAINT (0x0f) and the case at seg2:0x309 WM_QUERYNEWPALETTE (0x30f).
    steps_to_paint = [1, 1, 1, 2, 2, 8]
    assert sum(steps_to_paint) == 0x0F
    steps_to_query = steps_to_paint + [7, 0x0E, 0xDC, 1, 0x10, 1, 1, 2, 0xEB, 1, 2, 1, 0x10B]
    assert sum(steps_to_query) == 0x30F


def test_teardown_state_switch():
    # seg10:0x208-0x222: ax = DGROUP:0x90f4; `or ax, ax; je` takes state 0 to seg15:0x5932, `dec ax; je` state 1 to
    # seg10:0x22e(1); the rest falls to seg10:0x224 and returns 1.
    def target(state: int) -> str:
        if state == 0:
            return "seg15:0x5932"
        if state - 1 == 0:
            return "seg10:0x22e(1)"
        return "none"
    assert [target(s) for s in range(4)] == ["seg15:0x5932", "seg10:0x22e(1)", "none", "none"]


def test_kind0_category_draws_can_stall():
    # world.md "Categories": weights 1, 1, 3, 5, 5; kind 0 takes back the increment of c = 2, 3 and 4, and c = 0 or 1
    # is refused while DGROUP:0x933a + DGROUP:0x933c > 120 (`cmp ax, 0x78; jle`, seg9:0x3f60). Then every accepted
    # draw leaves S as it was, so a target above S never ends seg9:0x3efa-0x4079 by its own test.
    weights = [1, 1, 3, 5, 5]
    counts = [57, 64, 0, 0, 0]
    s_before = sum(w * n for w, n in zip(weights, counts))
    for c in (2, 3, 4):
        after = list(counts)
        after[c] += 1
        after[c] -= 1  # kind 0
        assert sum(w * n for w, n in zip(weights, after)) == s_before
    assert counts[0] + counts[1] > 0x78
    assert s_before == 121
