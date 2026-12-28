// The scratch records of the guards (ADR 0016 decision 2). A routine that gives out a reference to
// a record of the World gives one of these for an index the World's table does not hold: zeroed at
// each such access, so that the reads see 0 and the writes are lost. The World owns them
// (world_parts.h). Portable, no Win32.
#pragma once

#include <cstdint>

#include "world/effects.h"
#include "world/records.h"
#include "world/world.h"

namespace is::world {

// One member for each routine that gives such a reference, or for each file whose routines share
// one, and not one for each type: two references can be held at the same time, and a write through
// one must not show in the other.
struct GuardScratch {
    ObjectRecord ambulance_object{};  // ambulance.cpp
    ShipRecord ambulance_ship{};      // ambulance.cpp
    ObjectRecord contact_object{};    // collide.h obj
    ShipRecord contact_ship{};        // collide.h ship_at
    ShipRecord command_ship{};        // command_ship.h command_ship
    IconRecord damage_icon{};         // damage.cpp
    ObjectRecord defender_object{};   // defenders.cpp
    ShipRecord defender_ship{};       // defenders.cpp
    PodRecord pod{};                  // effects.h pod_record
    IconRecord effect_icon{};         // icon_effects.cpp
    IconRecord mover_icon{};          // icon_mover.cpp
    ShipRecord pilot_think_ship{};    // pilot_guards.h ship_or_zero, for pilot_think_internal.h's files
    ShipRecord pilot_orders_ship{};   // the same for pilot_orders.cpp
    ShipRecord pilot_tick_ship{};     // the same for pilot_tick.cpp
    ObjectRecord pilot_object{};      // pilot_think.h PilotCtx::obj
    std::int16_t team_word = 0;       // relations.h team_word
    RosterRecord roster_record{};     // roster_build.cpp
    std::int16_t avenger = 0;         // roster_build.cpp
    LinkSlot link{};                  // tether.cpp
};

// The records of World w (world_parts.cpp).
GuardScratch& guard_scratch(World& w);

// Icon record i of DGROUP:0x57a8; outside the 32 the caller's scratch record, zeroed
// [DESIGN ADR 0016 decision 2].
inline IconRecord& icon_or_scratch(World& w, int i, IconRecord& scratch) {
    if (i < 0 || i >= kIconRecords) return scratch = IconRecord{};
    return w.icons[static_cast<std::size_t>(i)];
}

}  // namespace is::world
