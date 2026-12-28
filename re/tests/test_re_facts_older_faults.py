"""Mechanical facts behind the fixes of older faults listed in docs/PLAN.md (maintainability pass, step 6): the
briefing entry's clears of the two virus-request stamps, and the release of the icon fragments' bitmaps with its two
callers.

The helpers come from test_re_facts.py and test_re_facts_m4s7.py. The byte facts are data-driven:
``"segN:0xOFF  hex bytes"``. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import pytest

from test_re_facts import ins, unpacked_seg  # noqa: F401  (ins is a pytest fixture)
from test_re_facts_m4s7 import _bytes_fact, _facts

OLDER_FAULTS_BYTES = _facts("""
seg9:0x5d24 c7 06 b0 93 00 00 66 2b c0 66 a3 14 87 66 a3 10 87 b8 01 00 a3 5b 9e
seg9:0x10a5 8b 5e fc 03 db 83 bf 94 4e 00 74 11 ff b7 94 4e 8b f3 9a
seg9:0x10bc c7 84 94 4e 00 00 ff 46 fc 83 7e fc 20 7c da
seg9:0x6d21 9a 92 10
seg10:0x31e 9a 92 10
""")


@pytest.mark.parametrize("addr,hexs", OLDER_FAULTS_BYTES, ids=[f"{a}:{h[:14]}" for a, h in OLDER_FAULTS_BYTES])
def test_older_faults_bytes(ins, addr, hexs):
    """The briefing entry seg9:0x5cca: DGROUP:0x93b0 = 0, then eax = 0 stored to the dwords DGROUP:0x8714 and
    DGROUP:0x8710, then DGROUP:0x9e5b = 1. seg9:0x1092: for 0x20 words at DGROUP:0x4e94, a non-zero word is pushed
    for DeleteObject and zeroed; the wave end seg9:0x6cc4 and the wave teardown seg10:0x22e call it."""
    assert _bytes_fact(addr, hexs), f"{addr}: expected {hexs}"
