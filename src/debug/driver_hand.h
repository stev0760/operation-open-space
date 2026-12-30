// The hand of a driver (event_source.h Driver): the events of one step, stamped from the step's first
// tick on. Portable.
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "debug/event.h"

namespace is::debug {

class DriverHand {
public:
    // How long a tapped key stays down.
    static constexpr std::uint32_t kTapMs = 50;

    // `tick` is the view's; what the hand does comes after it.
    DriverHand(std::uint32_t tick, std::vector<Event>& out) : first_(tick + 1), out_(out) {}

    // Each acts `after` milliseconds after the step's first tick.
    void act(What what, std::uint32_t after = 0) { out_.push_back({first_ + after, std::move(what), 0}); }
    void key(std::uint16_t vk, bool down, std::uint32_t after = 0) { act(KeyEvent{vk, down}, after); }
    void tap(std::uint16_t vk, std::uint32_t after = 0) {
        key(vk, true, after);
        key(vk, false, after + kTapMs);
    }
    // The program's Ctrl+key or Alt+key message.
    void ctrl(std::uint16_t vk, std::uint32_t after = 0) { act(KeyMessageEvent{vk, false}, after); }
    void alt(std::uint16_t vk, std::uint32_t after = 0) { act(KeyMessageEvent{vk, true}, after); }
    void note(std::string text) { act(NoteEvent{std::move(text)}); }

private:
    std::uint32_t first_ = 0;
    std::vector<Event>& out_;
};

}  // namespace is::debug
