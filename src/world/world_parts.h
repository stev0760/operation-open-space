// The state of the wave's modules that the World owns beside its own fields: the words of the
// original's DGROUP that the module headers declare, what the drawing side keeps of a wave (its
// brushes, the ships' sheets, the briefing's icon pictures), the slots through which the modules
// call the rest of the program, the modules' hosts over those slots, a generator for a World without
// a program, and the guards' scratch records (guard_scratch.h). The World holds it through one
// pointer (World::parts), because those headers include world.h. Code reaches each member through its
// module's accessor (shop(w) of purchases.h, missile_links(w) of missile.h, ...); they are all defined
// in world_parts.cpp. Beside it only state_digest.cpp needs this header, to read every member; a member
// that is added goes into the digest there. Portable, no Win32.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include "briefing/debriefing.h"
#include "shell/rng.h"
#include "world/ambulance.h"
#include "world/callin.h"
#include "world/cheats.h"
#include "world/commands.h"
#include "world/defender_mover.h"
#include "world/defenders.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/guard_scratch.h"
#include "world/icon_effects.h"
#include "world/input.h"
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
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/shift.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/sprite.h"
#include "world/target_shown.h"
#include "world/tether.h"
#include "world/update.h"
#include "world/viruses.h"
#include "world/visibility.h"
#include "world/visit.h"
#include "world/weapon_load.h"
#include "world/wildcard.h"

namespace is::world {

// What the port keeps of the ships' sheets beside the image slots 0x28 + i (player_sheet.h,
// ship_entry.h).
struct SheetParts {
    ShipSheets copies;
    FlameStrip flames;
    ShipSlotCache slots;
    DesignSources sources;
};

// The slots of the modules' calls out into the rest of the program, each struct declared in its
// module's header. The program's install functions fill them once (src/world/flight_hooks.cpp,
// src/world/hooks.cpp, src/hud, src/hall/hooks.cpp); in a World without a program they stay empty,
// and an empty slot does what its header says.
struct WorldLinks {
    AmbulanceLinks ambulance;
    CallInLinks callin;
    CheatLinks cheats;
    CommandLinks commands;
    DefenderMoverLinks defender_mover;
    EffectLinks effects;
    IconEffectLinks icon_effects;
    KeyLinks keys;
    LightningLinks lightning;
    MissileLinks missiles;
    SpriteLinks sprites;
    PlayerTickLinks player_tick;
    AttitudeOut attitude;
    ShiftLinks shift;
    TetherLinks tethers;
    SmallMoverLinks small_movers;
    VirusLinks viruses;
    VisitLinks visit;
    WildcardLinks wildcard;
    // ---- one slot each
    std::function<CollideGlobals*()> pool5_tables;                       // fuel_balls.h
    PurchasePass purchase_pass;                                          // roster.h
    TargetShownSource target_shown;                                      // target_shown.h
    std::function<void()> hall_entry;                                    // wave_end.h
    std::function<void(shell::GameState&, int arg)> debrief_entry;       // wave_end.h
    WeaponImageHook weapon_image;                                        // weapon_load.h
    std::function<std::shared_ptr<gfx::Surface>(int slot)> slot_images;  // world.h
    // ---- objects of the program, null without one
    SystemsHost* systems = nullptr;                 // input.h
    Blitter* blitter = nullptr;                     // sprite.h: set and cleared by the Blitter itself
    const VisibilityGlobals* visibility = nullptr;  // visibility.h
    // ---- the generator (world.h world_rng), never null: WorldParts::own_rng without a program
    shell::Rng* rng = nullptr;
};

// The modules' hosts over those slots, made by make_world_parts: each keeps its World's reference
// and reads the slots at each call.
struct ProgramHosts {
    std::unique_ptr<AmbulanceHost> ambulance;
    std::unique_ptr<CallInHost> callin;
    std::unique_ptr<CheatHost> cheats;
    std::unique_ptr<LawHost> law;
    std::unique_ptr<LightningHost> lightning;
    std::unique_ptr<MissileHost> missiles;
    std::unique_ptr<ShiftHost> shift;
    std::unique_ptr<TetherHost> tethers;
    std::unique_ptr<TetherLinkHooks> tether_hooks;
    std::unique_ptr<WildcardHost> wildcard;
    SystemsHost no_systems;  // stands for the program's while WorldLinks::systems is null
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
    // ---- the calls out
    WorldLinks links;
    ProgramHosts hosts;
    shell::Rng own_rng;  // what WorldLinks::rng points to until a program lends its generator
    // ---- what the guards give out for an index outside a table
    GuardScratch scratch;
};

}  // namespace is::world
