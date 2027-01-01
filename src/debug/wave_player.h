// How the driver of whole games (game_driver.h) plays a wave: in Command mode (strategy_wave.h) or by the
// ship's own controls (action_wave.h), a race (race_wave.h) and a duel (duel_wave.h). A player of waves reads the World and never changes it. Portable.
#pragma once

#include <cstdint>
#include <optional>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/event_source.h"

namespace is::debug {

class WavePlayer {
public:
    virtual ~WavePlayer() = default;
    // A wave begins: draws its plan and notes it. In the `last` wave of a game the driver drops the game.
    virtual void begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) = 0;
    // The wave goes on after another screen, the ambulance's.
    virtual void resume(const StateView& view) = 0;
    // One decision. Gives the milliseconds to the next one, or nothing when the wave has no way out that
    // was not tried.
    virtual std::optional<std::uint32_t> act(const StateView& view, DriverHand& hand, DriverRandom& random) = 0;
    // Another screen has come: what is held is let go.
    virtual void let_go(DriverHand& hand) = 0;
    // The wave is over, and `view` shows the screen behind it: what became of it, as a note where the soak counts it.
    virtual void ended(const StateView& /*view*/, DriverHand& /*hand*/) {}
};

}  // namespace is::debug
