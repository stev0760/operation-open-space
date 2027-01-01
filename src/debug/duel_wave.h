// How every driver of whole games (game_driver.h) plays a duel (docs/re/races.md "The duel's rules"): in Command mode,
// with the orders to mark a ship and to attack it, or by hand with the guns, until no opponent is left and the gate
// opens; then it leaves through it. Now and then it leaves before the gate shuts, or by Esc, or ends its own ship. What
// takes too long is left by the exit box. Portable.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/event_source.h"
#include "debug/helm.h"
#include "debug/strategy_wave.h"
#include "debug/wave_asides.h"
#include "debug/wave_player.h"

namespace is::debug {

class DuelWave final : public WavePlayer {
public:
    // `by_orders`: most of its duels are fought in Command mode, else none.
    explicit DuelWave(bool by_orders) : by_orders_(by_orders) {}

    void begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) override;
    void resume(const StateView& view) override;
    std::optional<std::uint32_t> act(const StateView& view, DriverHand& hand, DriverRandom& random) override;
    void let_go(DriverHand& hand) override { helm_.let_go(hand); }
    void ended(const StateView& view, DriverHand& hand) override;

private:
    enum class Plan : std::uint8_t { kFight,
                                     kLeaveEarly,  // through the gate before it shuts, which the game takes for a win
                                     kEscape,
                                     kDies };

    // Nothing when the plan is the fight, or its time has not come.
    std::optional<StrategyWave::Way> way_out(const StateView& view) const;
    std::optional<std::uint32_t> leave(const StateView& view, StrategyWave::Way way, DriverHand& hand, DriverRandom& random);
    std::uint32_t fight_by_orders(const StateView& view, DriverHand& hand, DriverRandom& random);
    std::uint32_t fight_by_hand(const StateView& view, DriverHand& hand, DriverRandom& random);
    // By hand through the gate, as long as its patience lasts.
    bool flies_out(const StateView& view, DriverHand& hand, DriverRandom& random);

    bool by_orders_ = false;
    Plan plan_ = Plan::kFight;
    bool in_command_ = false;     // this duel is fought in Command mode
    int step_s_ = 0;              // of the wave's seconds: when a plan other than the fight acts
    int opponents_ = 0;           // at its start
    std::optional<int> won_s_;    // of the wave's seconds
    std::string stopped_;         // why the driver gave it up
    int mode_keys_ = 0;           // the F12 that have not led to the other mode
    std::uint32_t order_until_ = 0;            // the patience with the last order
    std::optional<std::uint32_t> out_until_;   // it flies to the gate, until then
    bool handed_over_ = false;                 // to way_out_

    Helm helm_;
    WeaponKeys weapons_;
    WaveAsides asides_;
    std::uint32_t aside_after_ = 0;
    StrategyWave way_out_;
};

}  // namespace is::debug
