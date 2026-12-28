"""Mechanical facts of the ambulance's drop with nobody served (work/analysis/m5/amb-drop.md with the verifier's
amb-drop-verify.md; docs/re/core.md "Into the visit and back"; ADR 0016): the writers of the visit's deadline
DGROUP:0x1e88 and of the served ship DGROUP:0x952e, the test for a served ship that is gone, the park, the deadline's
branch, the drop's call of the purchases with the served ship, the read that faults for ship -1, the size of the ship
pool's block, and the message routine's test of its recipient.

The helpers come from test_re_facts.py and test_re_facts_m4s7.py. The byte facts are data-driven:
``"segN:0xOFF  hex bytes"``. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import pytest

from test_re_facts import ins, unpacked_seg  # noqa: F401  (ins is a pytest fixture)
from test_re_facts_m4s7 import _bytes_fact, _facts

AMBDROP_BYTES = _facts("""
seg7:0x5e1 66 c7 06 88 1e 00 00 00 00
seg7:0x5ea a1 2e 95 39 06 46 96 75 18
seg7:0x60b 9a a0 32
seg7:0xe03 83 3e 2e 95 00 7c 31
seg16:0x234 83 3e 49 9e 09 74 30 83 3e 2e 95 00 7c 29
seg16:0x262 66 c7 06 49 9e 09 00 b0 04
seg16:0x8c1 c7 06 49 9e 0a 00 c7 06 2e 95 ff ff c7 06 1e 11 00 00 66 c7 06 a8 6d 00 00 00 00
seg16:0x32aa 66 c7 06 41 9e ff ff 32 00 66 c7 06 45 9e 05 00 0f 00
seg16:0x32f2 c7 06 49 9e 06 00 c7 06 1e 11 00 00
seg16:0x87c 6a 00 ff 36 2e 95 0e
seg16:0x889 6a 54 6a 00 6a 07 ff 36 2e 95
seg16:0x8f3 69 5e 08 5a 01 80 bf d7 71 01 75 09 83 3e 30 91 00 0f 84 3c 02
seg3:0x6fa a1 46 96 39 46 06 0f 85 36 0e
seg7:0x18b7 26 c7 41 18 01 00
seg7:0x19d1 26 c6 40 2e ff
seg7:0x1cfa c7 46 be 0a 00
seg13:0x34a7 6b 5e 06 70 8b 36 24 93 c1 e6 02 c4 b4 f8 1d 26 8b 40 44
seg16:0x35db 6b 46 06 70 8b 1e 24 93 c1 e3 02 c4 9f f8 1d 03 d8 26 8b 4f 22
seg6:0x1bb1 6a 42 6a 00 68 60 04
""")


@pytest.mark.parametrize("addr,hexs", AMBDROP_BYTES, ids=[f"{a}:{h[:14]}" for a, h in AMBDROP_BYTES])
def test_ambdrop_bytes(ins, addr, hexs):
    """amb-drop.md Facts for tests: the deadline's clear and its test of the served ship against the player, the far
    call of seg16:0x32a0, the re-entry watch's leave for a negative served ship, the gates of the lost-ship test and
    its dword store (state 9, distance 1200), the park's four stores, the drop's two lift dwords and its last two
    stores, the pushes of DGROUP:0x952e for seg16:0x3784 and for seg3:0x6ec with code 0x54, the carried ship that is
    not destroyed, the message routine's recipient test, the vanish's end (`state` 1, byte +0x2e = 0xff), ten cells a
    pass, the two reads of the ship pool indexed by 0x70 times the ship, and GlobalAlloc(0x42, 0x460)."""
    assert _bytes_fact(addr, hexs), f"{addr}: expected {hexs}"


def test_the_records_before_the_tables():
    """Ship record -1 and the ship pool's record -1: the addresses a ship index of -1 computes."""
    assert 0x7090 - 0x15A == 0x6F36  # the ship table DGROUP:0x7090, records of 0x15a bytes
    assert 0x6E38 + 20 * 0x1E == 0x7090  # the watch displays' table ends where the ship table starts
    record = -0x70 & 0xFFFF  # the ship pool's records are 0x70 bytes
    assert record == 0xFF90
    assert [record + field for field in (0x22, 0x26, 0x3C, 0x44)] == [0xFFB2, 0xFFB6, 0xFFCC, 0xFFD4]
    assert 0xFFD4 >= 0x460  # past the block GlobalAlloc gives the pool


def _refs(needle: bytes) -> list[tuple[int, int]]:
    """Every (segment, offset) of the code segments 1 to 18 where ``needle`` stands."""
    found = []
    for seg in range(1, 19):
        data = unpacked_seg("inspace", seg)
        at = data.find(needle)
        while at >= 0:
            found.append((seg, at))
            at = data.find(needle, at + 1)
    return found


def test_the_deadline_has_four_stores(ins):
    """DGROUP:0x1e88 is stored at four places: the arming in the ambulance's mover and three stores of 0. Its other
    four references compare it."""
    assert sorted(_refs(bytes.fromhex("66 c7 06 88 1e 00 00 00 00"))) == [(7, 0x5E1), (9, 0x5D58)]  # dword = 0
    assert _refs(bytes.fromhex("66 2b c0 66 a3 88 1e")) == [(9, 0xDA1)]  # sub eax, eax; mov [0x1e88], eax
    assert _refs(bytes.fromhex("a3 88 1e 89 16 8a 1e")) == [(16, 0x568)]  # the low word, then dx to the high word
    compares = _refs(bytes.fromhex("66 83 3e 88 1e 00")) + _refs(bytes.fromhex("66 39 06 88 1e"))
    assert sorted(compares) == [(3, 0x1DFC), (7, 0x5CE), (7, 0x5DA), (7, 0xE1F)]


def test_the_served_ship_gets_minus_one_at_two_places(ins):
    """DGROUP:0x952e = -1 in the park and at the briefing's entry, six bytes before that clears the deadline."""
    stores = _refs(bytes.fromhex("c7 06 2e 95 ff ff"))
    assert sorted(stores) == [(9, 0x5D52), (16, 0x8C7)]
    assert 0x5D58 - 0x5D52 == 6
