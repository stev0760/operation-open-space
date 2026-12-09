"""Mechanical facts of the M5 stage 5 part B readings that the reviewer (work/world/m5s5/review.md, "Readings no
verifier has checked") CONFIRMED or CORRECTED, as landed in docs/re/defenders.md and docs/re/hazards.md: the defender
shot's dead aim local, path H's target check, the first pass's force gate, the burst's PatBlt, the 1500 ms block's
goal words and gate record, the gun's direct on_damage call, the capture's timer write, the dispatcher's defender
block, the writers of DGROUP:0x914e, 0x1048 and 0x57a0, the briefing's virus page and its cells, the key exit's order,
the target picture's case 2, the menu flag and the phase-7 label.

The listing model, the fixtures and the helpers come from test_re_facts.py and test_re_facts_m4s7.py. The byte facts
are data-driven: ``"segN:0xOFF  hex bytes"``; a single address needs the bytes there, a range needs them somewhere in
it. Tests skip when ``work/`` or ``original/`` is absent.
"""
from __future__ import annotations

import json

import pytest

from test_re_facts import (  # noqa: F401  (ins is a pytest fixture)
    A, WORK, ins, is_write, require,
)
from test_re_facts_m4s7 import _bytes_fact, _facts

FACTS = _facts("""
seg8:0x9186 66 26 ff 71 04
seg8:0x914f 66 89 46 f0
seg8:0x8f72 39 84 ec 92
seg8:0x8f76 7d 0d
seg8:0x8969 83 3e 74 18 00
seg8:0x82b3 83 3e 74 18 04
seg8:0x92eb 26 8b 44 22 40 40 50 50
seg8:0x92f3 6a 00 6a 42
seg8:0x9ba6 66 ff b7 c2 70
seg8:0x9b0e 99 2b c2 d1 f8
seg8:0x9b16 c4 1e 28 1e
seg8:0x768f ff 36 38 94
seg8:0x76a7 26 ff 58 5e
seg8:0x6159 a1 24 93
seg8:0x616a 83 3e 0c 0b 00
seg13:0x1802 2d 01 00 83 da 00
seg13:0x180e 89 87 e6 71
seg7:0xdce 83 3e 1a 95 00
seg11:0x6c5b c7 06 de 13 01 00
seg11:0x6c61 c7 06 8e 96 00 00
seg11:0x6c67 9a 6c 0d
seg17:0x2ac 83 3e fe 92 00
seg17:0x269 83 3e f0 92 00
seg17:0x1bd3 c7 46 ec 16 00
seg17:0x1bd8 c7 46 f0 66 00
seg17:0x1bdd c7 46 ee 09 00
seg17:0x1be2 c7 46 e8 26 00
seg10:0x58db 83 3e 14 3a 00
seg10:0x58e2 83 3e 30 91 00
seg10:0x58eb 83 3e 56 96 00
seg10:0x58ff c7 46 f8 25 00
seg10:0x5904 c7 46 f6 05 00
seg10:0x5921 68 54 01
seg10:0x59d6 6a 00 6a 42
seg10:0x5b23 6a 16
seg9:0x2707 83 3e 18 94 00
seg9:0x2710 9a ce 58
seg13:0x5cc6 ff b7 6c 57
seg13:0x5cd2 66 c7 46 ee ca 00 c0 00
seg13:0x5cfd c7 46 fc 16 00
seg13:0x6096 b8 2b 00
seg2:0x18f3 c7 46 fa 01 04
seg2:0x18fa c7 46 fa 00 04
seg17:0x5607 6a 22
seg17:0x5688 66 68 ff 80 00 02
""")


@pytest.mark.parametrize("addr,hexs", FACTS, ids=[f"{a}:{h[:14]}" for a, h in FACTS])
def test_m5s5b_bytes(ins, addr, hexs):
    """defenders.md 3.3, 3.7, 3.9, 4.1-4.3, 5.5, 5.6, 6, 7 and hazards.md 2.5, 2.7: the bytes the readings rest on."""
    assert _bytes_fact(addr, hexs)


def test_shot_aim_local_is_never_read(ins):
    """defenders.md 3.7: in seg8:0x90fa-0x929c every access of [bp - 0x10] / [bp - 0xe] (the cloak test's aim point) is
    a write, so the shot measures to the target object's own point."""
    lo, hi = A("seg8:0x90fa")[1], A("seg8:0x929c")[1]
    hits = [i for i in ins.insns if i.seg == 8 and lo <= i.off <= hi and i.mem and "bp" in i.mem.regs
            and (i.mem.disp - 0x10000 if i.mem.disp >= 0x8000 else i.mem.disp) in (-0x10, -0xe)]
    assert hits, "the cloak test's stores"
    assert all(is_write(i) for i in hits), [i.text for i in hits if not is_write(i)]


@pytest.mark.parametrize("lo,hi,writers", [
    (0x914E, 0x914F, ["seg7:0x8b2", "seg8:0x95b5"]),
    (0x1048, 0x1049, ["seg11:0x73a9"]),
    (0x57A0, 0x57A3, ["seg8:0x9016", "seg8:0x962f"]),
], ids=["914e", "1048", "57a0"])
def test_defender_word_writers(ins, lo, hi, writers):
    """defenders.md 1.4: the warning flag's two writers, the launch switch's one (F9), the reversal moment's two."""
    assert sorted(f"seg{i.seg}:{i.off:#x}" for i in ins.writers(lo, hi)) == sorted(writers)


def test_watch_submenu_has_three_items():
    """defenders.md 6, Menu: the Watch submenus of ENG_LANG.DLL MENU 101 and 102 have items 0 ... 2, so seg2:0x170e's
    call for item 3 by DGROUP:0x91fc changes nothing."""
    menus = json.loads(require(WORK / "assets" / "eng_lang.dll" / "menus.json").read_text())
    watch = []

    def walk(items):
        for it in items:
            if it.get("text") == "Wa&tch":
                watch.append(len(it.get("items", [])))
            walk(it.get("items", []) or [])

    for m in menus if isinstance(menus, list) else menus.values():
        walk(m.get("items", []) if isinstance(m, dict) else m)
    assert watch == [3, 3]
