"""Every member of the World and of the records its digest names one by one is in the digest, or is left out here
with its reason (src/world/state_digest.cpp; ADR 0018 decision 5). A member in neither would hide a difference
between two runs until it reached another part of the game."""
from __future__ import annotations

import re

import pytest

from conftest import REPO_ROOT

WORLD = REPO_ROOT / "src" / "world"

# What the digest does not read, by class and member.
LEFT_OUT = {
    "World": {
        "parts": "WorldParts, below",
        "program_path": "a path of the machine, which the game only compares",
        "pool8_scratch": "what a guard gives out for an index outside the table",
    },
    "WorldParts": {
        "wave_graphics": "the drawing side's brushes and images",
        "icon_plans": "pictures still to be drawn",
        "sheets": "the ships' pictures and what they were made from",
        "links": "the program's calls; its generator is a part of its own",
        "hosts": "objects over those calls",
        "own_rng": "the generator that `links` names, until a program lends its own",
        "scratch": "what the guards give out",
    },
    "EffectState": {
        "piece_src": "ids of the drawing side",
        "piece_src_owned": "with piece_src",
        "brushes": "ids of the drawing side",
        "brushes_made": "with brushes",
    },
    "TetherState": {"pens": "ids of the drawing side"},
    "RaceState": {"timed": "a ship's finish alone sets it, and that changes `start` too"},
    "ShotState": {"scratch_": "what the accessor gives out for a slot outside the table"},
    "DefenderTable": {"scratch_": "what at() gives out for an entry outside the table"},
    "CollideGlobals": {"pool5_scratch": "what a guard gives out"},
    "DebrisEntry": {"dc": "an id of the drawing side", "mask": "an id of the drawing side", "gdi": "ids of the drawing side"},
    "Shop": {"dlg": "a window", "sell_dlg": "a window"},
    "AmbulanceState": {"served_alive": "Shop::alive, by reference", "sold": "Shop::sold_total, by reference"},
    "KeyLatch": {"down_": "read through down()", "pressed_": "read through pressed()"},
}

# The header of each class whose members the digest names.
CLASSES = {
    "World": "world.h", "WaveHandover": "world.h", "IconRecord": "world.h", "IconSlot": "world.h", "Star": "world.h",
    "WorldParts": "world_parts.h", "DesignRating": "rating.h", "DesignBody": "design_words.h", "DesignStore": "design_words.h",
    "DebrisEntry": "debris.h", "CollideGlobals": "collide.h", "WaveGlobals": "flight.h", "FrameGlobals": "update.h",
    "ViewState": "view.h", "KeyLatch": "input.h", "VisitState": "visit.h", "Shop": "purchases.h", "AmbulanceState": "ambulance.h",
    "EffectState": "effects.h", "ShotState": "shots.h", "BoltState": "lightning.h", "TetherState": "tether.h",
    "RaceState": "race_state.h", "SteerGlobals": "pilot_steer.h", "PilotGlobals": "pilot.h", "CommandWords": "commands.h", "ContactWords": "relations.h", "PlayerTickState": "player_tick.h",
    "DefenderMoverState": "defender_mover.h", "DefenderTable": "defenders.h", "SizeSession": "rescale.h",
    "FlightWords": "state_digest.h", "WaveSummary": "state_digest.h",
}

# How state_digest.cpp names a member of the two classes that share many names with the others.
READ_AS = {"World": r"\bw\.", "WorldParts": r"(?:\bp\.|\bw\.parts->)"}
OTHERS_READ_AS = r"(?:\.|->)"


def without_comments(text: str) -> str:
    return re.sub(r"//[^\n]*", "", text)


def members(header: str, name: str) -> list[str]:
    """The data members of a class, in the order of their declarations."""
    text = without_comments((WORLD / header).read_text(encoding="utf-8"))
    head = re.search(rf"^(?:struct|class) {name}\b[^;{{]*{{", text, re.M)
    assert head, f"{name} is not in {header}"
    end = text.index("\n};", head.end())
    body = text[head.end():end]
    while (shorter := re.sub(r"\{[^{}]+\}", "{}", body)) != body:  # what stands in braces says nothing here
        body = shorter
    while (shorter := re.sub(r"<[^<>]*>", "", body)) != body:
        body = shorter
    body = re.sub(r"\b(?:public|private|protected):|\btemplate\b", "", body)
    body = re.sub(r"[^;{}]*\([^;]*?\)\s*(?:const\s*)?(?::[^{};]*)?\{\}", "", body)  # a function with its body
    out: list[str] = []
    for statement in body.split(";"):
        if "operator" in statement:
            continue
        statement = re.sub(r"=[^,]*|\{\}|&", " ", statement).strip()
        if not statement or "(" in statement or re.match(r"(?:using|static|enum|struct)\b", statement):
            continue
        out += [declarator.split()[-1] for declarator in statement.split(",")]
    return out


def test_the_reader_of_the_headers():
    assert members("world.h", "WaveHandover") == ["directory", "demons_gate", "race", "duel"]
    assert members("tether.h", "TetherState") == ["pen_phase", "impulse_t", "impulse_h", "pens"]
    world = members("world.h", "World")
    assert {"parts", "pools", "crimes_served", "sheet_due", "categories", "particles", "race", "served_ship"} <= set(world)
    assert "ship" not in world and "Particle" not in world


@pytest.mark.parametrize("name", CLASSES)
def test_every_member_is_in_the_digest_or_left_out(name):
    digest = without_comments((WORLD / "state_digest.cpp").read_text(encoding="utf-8"))
    found = members(CLASSES[name], name)
    left_out = LEFT_OUT.get(name, {})
    read = {member for member in found if re.search(rf"{READ_AS.get(name, OTHERS_READ_AS)}{member}\b", digest)}
    assert found
    assert set(found) - read - set(left_out) == set(), "put it in the digest, or name it above with the reason"
    assert set(left_out) - set(found) == set(), "it is no member any more"
