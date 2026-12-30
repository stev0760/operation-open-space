// The driver "keys": random keys in a wave, and between the waves the least that leads to the next
// one. What it does is a function of its seed and of the views it is shown. The Navigation window
// counts as a state of its own. Portable.
#pragma once

#include <cstdint>
#include <vector>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/event_source.h"

namespace is::debug {

class KeyDriver final : public Driver {
public:
    explicit KeyDriver(std::uint32_t seed) : random_(seed) {}
    void step(const StateView& view, std::vector<Event>& out) override;

private:
    // Each acts for one state of the program and gives the milliseconds to the next act.
    std::uint32_t choose_in_navigation(const StateView& view, DriverHand& hand);
    std::uint32_t leave_state(const StateView& view, DriverHand& hand);
    std::uint32_t play_wave(std::uint32_t in_state, DriverHand& hand);
    void toggle(std::uint16_t vk, DriverHand& hand);

    DriverRandom random_;
    int state_ = -1;                   // of the last view
    bool navigation_ = false;          // the Navigation window was open in the last view
    std::uint32_t state_since_ = 0;    // the tick at which the state came, or the window opened or closed
    std::uint32_t next_ = 0;           // the tick of the next act
    bool row_chosen_ = false;          // in the Navigation window: the button is next
    std::vector<std::uint16_t> held_;  // the keys it holds down from one act to a later one
};

}  // namespace is::debug
