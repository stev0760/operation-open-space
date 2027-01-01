// How the driver of whole games (game_driver.h) chooses the next wave in the Navigation window: a row of
// the directory list, for a race or a duel the choices of its box, and Enter, as a player clicks them. What it
// knows is what the list shows (event_source.h NavigationRow). Portable.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/event_source.h"
#include "nav/files.h"

namespace is::debug {

class NavigationPlayer {
public:
    // `sought`: most of its choices are a race or a duel, where the list has one that is open.
    explicit NavigationPlayer(std::optional<nav::RowKind> sought = std::nullopt) : sought_(sought) {}
    // The window has opened.
    void begin();
    // One act; the milliseconds to the next one, or nothing when no row is left to try.
    std::optional<std::uint32_t> act(const StateView& view, DriverHand& hand, DriverRandom& random);

private:
    enum class Step : std::uint8_t { kChoose,
                                     kEnter,
                                     kLook };
    struct Choice {
        std::size_t row = 0;
        bool unfold = false;  // shows its directories, else Enter
    };
    std::optional<Choice> choose(const std::vector<NavigationRow>& rows, DriverRandom& random) const;
    // The choices of the box that a race's or a duel's row shows, or now and then the INI's.
    static void draw_options(nav::RowKind kind, DriverHand& hand, DriverRandom& random);

    std::optional<nav::RowKind> sought_;
    Step step_ = Step::kChoose;
    Choice choice_;
    std::vector<bool> left_out_;  // the rows that Enter has refused, while the list stays as it is
    int refused_ = 0;             // in this visit
};

}  // namespace is::debug
