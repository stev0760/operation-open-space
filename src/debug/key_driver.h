// The driver "keys": random keys in a wave, and between the waves the least that leads to the next
// one. What it does is a function of its seed and of the views it is shown. The Navigation window
// counts as a state of its own. Portable.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "debug/event_source.h"

namespace is::debug {

class KeyDriver final : public Driver {
public:
    explicit KeyDriver(std::uint32_t seed) : random_(seed) {}
    void step(const StateView& view, std::vector<Event>& out) override;

private:
    // The events of one step, each due `after` milliseconds after the step's first tick.
    class Hand {
    public:
        Hand(std::uint32_t tick, std::vector<Event>& out) : first_(tick + 1), out_(out) {}
        void act(What what, std::uint32_t after = 0) { out_.push_back({first_ + after, std::move(what), 0}); }
        void key(std::uint16_t vk, bool down, std::uint32_t after = 0) { act(KeyEvent{vk, down}, after); }
        void tap(std::uint16_t vk);

    private:
        std::uint32_t first_ = 0;
        std::vector<Event>& out_;
    };

    // A number below `below`, from the driver's own generator; 0 below 0 and 1.
    std::uint32_t draw(std::uint32_t below);
    // Each acts for one state of the program and gives the milliseconds to the next act.
    std::uint32_t choose_in_navigation(const StateView& view, Hand& hand);
    std::uint32_t leave_state(const StateView& view, Hand& hand);
    std::uint32_t play_wave(std::uint32_t in_state, Hand& hand);
    void toggle(std::uint16_t vk, Hand& hand);

    std::uint32_t random_ = 0;
    int state_ = -1;                   // of the last view
    bool navigation_ = false;          // the Navigation window was open in the last view
    std::uint32_t state_since_ = 0;    // the tick at which the state came, or the window opened or closed
    std::uint32_t next_ = 0;           // the tick of the next act
    bool row_chosen_ = false;          // in the Navigation window: the button is next
    std::vector<std::uint16_t> held_;  // the keys it holds down from one act to a later one
};

}  // namespace is::debug
