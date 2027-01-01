// How every driver of whole games (game_driver.h) plays a race: by the ship's own controls, for a race refuses the
// Command mode (docs/re/races.md). It waits for the gun, rounds one flag after the other on the side that its turn
// leaves open, takes a fuel tank when it runs low, crosses the line, and leaves by the gate when the race is over; now and then it goes another way: Esc
// before the finish or behind it, or its own end. What takes too long is stopped and left by the exit box. Portable.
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
#include "world/race_course.h"

namespace is::debug {

// Where a ship rounds flag `f` of a course: beside it, on the side to which no wall of its corner reaches.
Point beside_flag(const world::RaceCourse& course, int f);
// Where to fly from `from` to come to `to`: straight there, or where a wall stands in the way first past one of the
// posts.
Point round_the_walls(const world::RaceCourse& course, const Point& from, const Point& to);

class RaceWave final : public WavePlayer {
public:
    void begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) override;
    void resume(const StateView& view) override;
    std::optional<std::uint32_t> act(const StateView& view, DriverHand& hand, DriverRandom& random) override;
    void let_go(DriverHand& hand) override { helm_.let_go(hand); }
    void ended(const StateView& view, DriverHand& hand) override;

private:
    // What the plan makes of the race. While it runs there is no way out through the gate, which stands behind the
    // walls on all three courses.
    enum class Plan : std::uint8_t { kFinish,
                                     kEscape,  // Esc: it ends the race of a test track, once the gun has gone off
                                     kDies };  // the self-destruction
    // What comes after its own finish, while the others race on.
    enum class After : std::uint8_t { kWait,     // for them, and after a while the next
                                      kAgain,    // over the line once more, which ends the race for all
                                      kEscape,   // which does the same
                                      kExitBox };

    static std::string words_of(After after);
    // Takes down how far the ship has come.
    void look(const StateView& view);
    // Why the wave cannot go on, after the time that each part of it may take.
    std::optional<std::string> too_long(const StateView& view) const;
    // What the plan does now, beside the flight; nothing when it is not its time.
    std::optional<std::uint32_t> next_step(const StateView& view, DriverHand& hand, DriverRandom& random);
    // Esc to the running race of a test track; nothing when it has had enough of them.
    std::optional<std::uint32_t> end_race(const world::World& w, DriverHand& hand);
    // Out of the wave by the steps from `first` on, behind the Esc that a running race takes for itself.
    std::optional<std::uint32_t> leave(const StateView& view, StrategyWave::Way first, DriverHand& hand,
                                       DriverRandom& random);
    void fly(const StateView& view, DriverHand& hand, DriverRandom& random);
    // Where to, for a ship at a place of the world; nothing where it waits.
    std::optional<Point> goal(const StateView& view, const Point& own);
    // A fuel tank of the course near the ship, when it runs low.
    std::optional<Point> tank_point(const StateView& view, const Point& own);
    // The next flag, or the one before it for a ship that a wall holds up.
    Point flag_point(const world::RaceCourse& course, const Point& own) const;
    // The finish line, which counts from its left side to its right one.
    Point line_point(const world::World& w, const world::RaceCourse& course, const Point& own);

    Plan plan_ = Plan::kFinish;
    After after_ = After::kWait;
    int step_s_ = 0;                            // of the wave's seconds: when a plan other than the finish acts
    std::optional<std::uint32_t> out_until_;    // it flies to the gate, until then
    std::optional<StrategyWave::Way> leaving_;  // the way out without the gate has begun
    int escapes_ = 0;                           // so many Esc went to the running race
    bool handed_over_ = false;                  // to way_out_

    // ---- how far it has come
    int laps_ = 0, flag_ = -1;
    std::uint32_t progress_at_ = 0;      // the tick of the last flag or line
    bool past_line_ = false;             // on the right of the line without a crossing that counted
    std::optional<std::uint32_t> back_until_;  // it flies back to the flag before, off a wall that holds it up
    std::optional<std::uint32_t> tank_from_;   // it looks for a tank from then on, for a while
    std::optional<int> gun_s_, finished_s_;    // of the wave's seconds
    int place_ = 0;
    std::string stopped_;                // why the driver gave the wave up

    Helm helm_;
    WeaponKeys weapons_;
    WaveAsides asides_;
    std::uint32_t aside_after_ = 0;
    StrategyWave way_out_;
};

}  // namespace is::debug
