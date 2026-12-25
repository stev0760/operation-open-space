// The state of the wave's modules that the World owns beside its own fields: the words of the
// original's DGROUP that the module headers declare, and what the drawing side keeps of a wave (its
// brushes, the ships' sheets, the briefing's icon pictures). The World holds it through one pointer
// (World::parts), because those headers include world.h. Code reaches each member through its
// module's accessor (shop(w) of purchases.h, contact_words(w) of relations.h, ...); they are all
// defined in world_parts.cpp, the one file that needs this header. Portable, no Win32.
#pragma once

#include <cstdint>

#include "briefing/debriefing.h"
#include "world/ambulance.h"
#include "world/cheats.h"
#include "world/commands.h"
#include "world/defender_mover.h"
#include "world/defenders.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/icon_effects.h"
#include "world/law.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/pilot_steer.h"
#include "world/player_sheet.h"
#include "world/player_tick.h"
#include "world/purchases.h"
#include "world/relations.h"
#include "world/rescale.h"
#include "world/rock_images.h"
#include "world/roster_build.h"
#include "world/shift.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/tether.h"
#include "world/viruses.h"
#include "world/visit.h"

namespace is::world {

// What the port keeps of the ships' sheets beside the image slots 0x28 + i (player_sheet.h,
// ship_entry.h).
struct SheetParts {
    ShipSheets copies;
    FlameStrip flames;
    ShipSlotCache slots;
    DesignSources sources;
};

// Made with its World and alive as long; never reset or replaced as a whole. No constructor written
// by hand (world.h): make_world_parts makes it zeroed first.
struct WorldParts {
    WorldParts() = default;
    WorldParts(const WorldParts&) = delete;
    WorldParts& operator=(const WorldParts&) = delete;

    // ---- the words of the original
    Shop shop;
    AmbulanceState ambulance{shop};  // two of its words are the shop's, so the shop stands before it
    ContactWords contacts;
    LawWords law;
    SteerGlobals steer;
    VirusState viruses;
    DefenderMoverState defender_mover;
    DefenderTable defenders;
    CheatState cheats;
    CommandWords commands;
    MissileState missiles;
    BoltState bolt;
    EffectState effects;
    ShotState shots;
    TetherState tethers;
    PlayerTickState player_tick;
    RosterWords roster;
    RosterSide roster_side;
    ShiftWords shift;
    std::int16_t shield_direction = 0;  // DGROUP:0x9522 (input.h shield_direction)
    SizeSession size_session;
    VisitState visit;
    briefing::RelationsSnapshot relations_at_start;
    DesignStore designs;
    // ---- the drawing state
    WaveGraphics wave_graphics;
    PlanQueue icon_plans;
    SheetParts sheets;
};

}  // namespace is::world
