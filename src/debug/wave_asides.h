// What a driver of whole games (game_driver.h) does beside its plan, as a player does now and then: another
// display, an order to another ship, the menus, the window. Nothing here leaves the wave or closes the
// program. Portable.
#pragma once

#include <cstdint>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/event_source.h"

namespace is::debug {

// Each gives the milliseconds after which the driver goes on.

// With the program's window, on any screen: the menus and the options, the popup menu, the manual, the
// window small or away for a moment, a click in the picture.
std::uint32_t window_aside(DriverHand& hand, DriverRandom& random);

class WaveAsides {
public:
    void begin(std::uint32_t tick);
    // One of a wave's: the keys of the displays and of the talk to the other ships, the menu's commands, or
    // one with the window.
    std::uint32_t act(const StateView& view, DriverHand& hand, DriverRandom& random);

private:
    std::uint32_t command_after_ = 0;  // the next order to another ship
};

}  // namespace is::debug
