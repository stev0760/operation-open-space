// What the files of the pilot's decisions share (pilot_think.h; pilot_think.cpp, pilot_goal.cpp,
// pilot_hazard.cpp, pilot_weapon.cpp). Included by these files only.
#pragma once

#include <cstdint>

#include "base/guard.h"
#include "world/guard_scratch.h"
#include "world/pilot_think.h"

namespace is::world {

// The one-time logs, one flag for each kind of line: the first place that meets it logs its own
// address, the other places stay silent.
struct PilotLogOnce {
    base::LogOnce obj, ship, grudge, last, divisor;
    base::LogOnce design, relation, strength, team, message;
    base::LogOnce target, visible, wsys, wuse;
    base::LogOnce thrust, gun, callin, gate, ambulance;
    base::LogOnce touched, wdisplay, reactions, gate_goal;
    base::LogOnce report, defenders_return, capture_command;
    base::LogOnce announce_help, demons, duel, manual;
    base::LogOnce pod_word, tallies, greed_div;
    base::LogOnce wword, vcount, ventry, mark;
    base::LogOnce estimate0, help;
    base::LogOnce steal, watch, tail, notice;
};
extern PilotLogOnce pilot_log_once;  // pilot_think.cpp

// The owner of the ship_or_zero scratch record these files share (pilot_guards.h).
struct ThinkScratch {
    static constexpr ShipRecord GuardScratch::* kShip = &GuardScratch::pilot_think_ship;
};

std::int16_t pod_recipient_of(PilotCtx& c, int k, const char* address);  // pilot_think.cpp
std::int16_t pool8_word(PilotCtx& c, int rec, int off);                  // pilot_hazard.cpp

}  // namespace is::world
