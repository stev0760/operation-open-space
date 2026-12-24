// What the files of the pilot's decisions share (pilot_think.h; pilot_think.cpp, pilot_goal.cpp,
// pilot_hazard.cpp, pilot_weapon.cpp). Included by these files only.
#pragma once

#include <cstdint>

#include "world/pilot_think.h"

namespace is::world {

// The one-time logs, one flag per site.
struct Once {
    bool obj = false, ship = false, grudge = false, last = false, divisor = false, pod = false;
    bool design = false, relation = false, strength = false, team = false, message = false;
    bool target = false, visible = false, executor = false, wsys = false, wuse = false;
    bool thrust = false, gun = false, callin = false, gate = false, ambulance = false;
    bool touched = false, wdisplay = false, revenge = false, reactions = false, gate_goal = false;
    bool report = false, systems = false, voice = false, defenders_return = false, capture_command = false;
    bool announce_help = false, strategy = false, demons = false, duel = false, manual = false;
    bool pod_word = false, tallies = false, greed_div = false;
};
extern Once g_once;  // pilot_think.cpp

// The owner of the ship_or_zero scratch record these files share (pilot_guards.h).
struct ThinkScratch;

struct Once2 {
    bool wword = false, vcount = false, ventry = false, mark = false;
    bool estimate0 = false, help = false;
};
extern Once2 g_once2;  // pilot_think.cpp

std::int16_t pod_recipient_of(PilotCtx& c, int k, const char* address);  // pilot_think.cpp
std::int16_t pool8_word(PilotCtx& c, int rec, int off);                  // pilot_hazard.cpp

}  // namespace is::world
