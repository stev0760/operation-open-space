"""Mechanical facts behind the fixes of older faults listed in docs/PLAN.md (maintainability pass, step 6): the
briefing entry's clears of the two virus-request stamps.

The helpers come from test_re_facts.py and test_re_facts_m4s7.py. The byte facts are data-driven:
``"segN:0xOFF  hex bytes"``. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import pytest

from test_re_facts import ins, unpacked_seg  # noqa: F401  (ins is a pytest fixture)
from test_re_facts_m4s7 import _bytes_fact, _facts

OLDER_FAULTS_BYTES = _facts("""
seg9:0x5d24 c7 06 b0 93 00 00 66 2b c0 66 a3 14 87 66 a3 10 87 b8 01 00 a3 5b 9e
""")


@pytest.mark.parametrize("addr,hexs", OLDER_FAULTS_BYTES, ids=[f"{a}:{h[:14]}" for a, h in OLDER_FAULTS_BYTES])
def test_older_faults_bytes(ins, addr, hexs):
    """The briefing entry seg9:0x5cca: DGROUP:0x93b0 = 0, then eax = 0 stored to the dwords DGROUP:0x8714 and
    DGROUP:0x8710, then DGROUP:0x9e5b = 1."""
    assert _bytes_fact(addr, hexs), f"{addr}: expected {hexs}"
