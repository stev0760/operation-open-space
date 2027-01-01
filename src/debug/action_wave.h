// How the driver "action" (game_driver.h) plays a wave: by the ship's own controls, as a player in Action
// mode (docs/re/world.md "Polled keys", "Joystick"). It heads for one thing after another: icons and pods to
// fly into, ships, viruses, guns and rocks to shoot at, the tank. Then it flies out
// by a gate. It holds the arrow keys, or the stick where the program reads a joystick. What it cannot leave
// that way it leaves in Command mode (strategy_wave.h). Portable.
#pragma once

#include <cstdint>
#include <optional>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/event_source.h"
#include "debug/helm.h"
#include "debug/strategy_wave.h"
#include "debug/wave_asides.h"
#include "debug/wave_player.h"

namespace is::debug {

class ActionWave final : public WavePlayer {
public:
    void begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) override;
    void resume(const StateView& view) override;
    std::optional<std::uint32_t> act(const StateView& view, DriverHand& hand, DriverRandom& random) override;
    void let_go(DriverHand& hand) override;

private:
    // What the ship heads for.
    struct Aim {
        int pool = 0, rec = 0;
        bool attack = false;      // to shoot at, else to fly into
        std::uint32_t until = 0;  // the patience with it
    };
    void draw_aim(const StateView& view, DriverRandom& random);
    // The gate to leave by; false when the wave has none.
    bool aim_at_gate(const StateView& view);
    bool aim_holds(const StateView& view) const;
    Controls steer(const StateView& view, DriverRandom& random) const;
    void see_to_needs(const StateView& view, DriverHand& hand);
    // From here on the way out in Command mode, by the gate or in the last wave of a game by Esc.
    std::optional<std::uint32_t> hand_over(const StateView& view, DriverHand& hand, DriverRandom& random,
                                           StrategyWave::Way way);

    int limit_s_ = 0;             // of the wave's seconds
    bool last_ = false;           // the last wave of the game
    bool any_ship_ = false;       // attacks friends as well
    bool self_destruct_ = false;  // the way out
    std::optional<Aim> aim_;
    std::optional<std::uint32_t> out_until_;  // it flies to the gate, until then
    Helm helm_;
    WeaponKeys weapons_;
    std::uint32_t needs_after_ = 0, aside_after_ = 0;
    WaveAsides asides_;
    StrategyWave way_out_;
    bool handed_over_ = false;
};

}  // namespace is::debug
