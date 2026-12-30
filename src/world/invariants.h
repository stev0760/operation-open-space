// The World's invariants: conditions that hold between any two frames of a game, whatever it plays.
// A debug run checks them after every frame, so that a fault is met at the frame that makes it and
// not where it is felt much later. Each condition has the original's evidence beside it in
// invariants.cpp. A check reads the World and nothing else: it changes nothing and draws no number,
// and it allocates only for the text of a breach. Portable.
#pragma once

#include <optional>
#include <string>

namespace is::world {

class World;

// A condition that does not hold.
struct Breach {
    const char* name = "";  // the condition's, such as "ship-count"
    int pool = -1;          // the record that broke it, -1 for none
    int rec = -1;
    std::string what;  // the word that broke it, with its value and the values it may have
};

// The first condition that does not hold between two frames, in the order of the list in
// invariants.cpp. `in_wave`: the screen is the wave or one that a wave goes on after (the ambulance's
// visit, the help), the states 1, 6 and 7 of shell/game_state.h; outside them the conditions on what a
// placement makes and its frames keep are left out.
std::optional<Breach> first_breach(const World& w, bool in_wave);

// A breach as a line of a log: "ship-systems: pool 14 record 2: ship word +0x2a is -3, outside 0 ... 101".
std::string breach_text(const Breach& b);

}  // namespace is::world
