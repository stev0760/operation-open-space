// How the driver "strategy" (game_driver.h) plays a wave: in Command mode, by the orders that a player
// gives the ship with the letter keys (docs/re/pilots.md "The key decode", "The player as a commanded
// ship"); a race and Demon's Gate, which know no Command mode, by hand. Each wave has a plan, drawn at
// its start: what to capture and to attack, and when to leave. Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/event_source.h"
#include "debug/wave_asides.h"
#include "debug/wave_player.h"

namespace is::debug {

class StrategyWave final : public WavePlayer {
public:
    // The steps of the way out.
    enum class Way : std::uint8_t { kGate,
                                    kNewPilot,
                                    kSelfDestruct,
                                    kDropGame,
                                    kNone };

    void begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) override;
    void resume(const StateView& view) override;
    std::optional<std::uint32_t> act(const StateView& view, DriverHand& hand, DriverRandom& random) override;
    void let_go(DriverHand&) override {}  // it holds no key
    // Nothing more is to do in this wave: it is left from here on, by the step `first` and those behind it.
    void leave_by(const StateView& view, Way first);

private:
    // What a wave may hold, beside the way out.
    enum class Task : std::uint8_t { kCapture,     // an icon or a pod
                                     kAttackShip,
                                     kAttackIcon,  // a crime, when an Enforcer sees it
                                     kAttackGun,   // a hazard that shoots
                                     kAmbulance,   // called without a need
                                     kCount };
    struct Plan {
        std::array<std::uint32_t, static_cast<std::size_t>(Task::kCount)> tasks{};  // how many of each are left
        bool any_ship = false;       // attacks friends as well
        bool stays = false;          // finds more to do until its time is over
        bool self_destruct = false;  // the way out: else the gate
        bool drop_game = false;      // the way out: Esc
        int limit_s = 0;             // of the wave's seconds

        std::uint32_t& of(Task t) { return tasks[static_cast<std::size_t>(t)]; }
        std::uint32_t of(Task t) const { return tasks[static_cast<std::size_t>(t)]; }
        std::uint32_t left() const;
        // Takes out the task number `n` of those that are left, of which there must be more than n.
        Task take(std::uint32_t n);
    };
    // A target is sought: a key steps through the objects of its kind until the mark is on a right one,
    // which then gets the order.
    struct Search {
        std::uint16_t key = 0;
        int pool = 0;
        int rec = -1;  // -1: any that is worth it
        std::uint16_t order_key = 0;
        std::uint32_t patience_ms = 0;  // of the order
        int steps = 0;
    };
    struct WayOut {
        std::uint32_t after_ms = 0;  // since the driver began to leave
        Way way = Way::kGate;
    };
    static const std::array<WayOut, 12> kWaysOut;

    static std::string words_of(const Plan& plan);
    void draw_tasks(const StateView& view, DriverRandom& random);

    // ---- each a decision, and the milliseconds to the next one
    std::uint32_t play(const StateView& view, DriverHand& hand, DriverRandom& random);
    // Nothing where the ship needs nothing, or no request is to be granted.
    std::optional<std::uint32_t> see_to_needs(const StateView& view, DriverHand& hand, DriverRandom& random);
    std::optional<std::uint32_t> answer_request(const StateView& view, DriverHand& hand, DriverRandom& random);
    std::uint32_t next_task(const StateView& view, DriverHand& hand, DriverRandom& random);
    std::uint32_t seek(int pool, const StateView& view, DriverHand& hand);
    std::uint32_t step_search(const StateView& view, DriverHand& hand);
    static std::uint32_t fly_between(DriverHand& hand, DriverRandom& random);
    static std::uint32_t fly_by_hand(DriverHand& hand, DriverRandom& random);
    // Nothing when every way was tried.
    std::optional<std::uint32_t> leave(const StateView& view, DriverHand& hand);

    void order(std::uint16_t key, std::uint32_t patience_ms, const StateView& view, DriverHand& hand);
    static void fly_second(std::uint32_t after, DriverHand& hand, DriverRandom& random);
    void start_leaving(std::uint32_t tick, Way first);

    Plan plan_;
    std::optional<Search> search_;
    WaveAsides asides_;
    std::uint32_t order_until_ = 0;     // the patience with the last order
    std::uint32_t needs_after_ = 0;     // the next look at the needs
    std::uint32_t request_seen_ = 0;    // the time of the last request that was looked at
    std::uint32_t leaving_since_ = 0;
    std::size_t way_ = 0;               // of kWaysOut, the next
    int mode_keys_ = 0;                 // the F12 of the way out that have not led to Command mode
    bool leaving_ = false;
    bool no_guns_ = false;              // a search has found none that shoots
};

}  // namespace is::debug
