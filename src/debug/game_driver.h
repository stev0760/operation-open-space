// The drivers of whole games, from the intro to the high scores and into the next game (docs/debug-mode.md
// "Drivers"): "strategy", "action", and "races" and "duels", which look for these. They are one but for what they
// choose in Navigation and for their waves, which a WavePlayer plays: in Command mode (strategy_wave.h) or by the
// ship's own controls (action_wave.h). A race and a duel have players of their own (race_wave.h, duel_wave.h),
// the same for all. The driver knows a way through
// every screen, waits for each as long as a player would, and ends the run where the screen does not end: a
// check that cannot hold, behind a note that names the screen. The dialogs are the script's to answer. What it
// does is a function of its seed and of the views it is shown. Portable.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "debug/duel_wave.h"
#include "debug/event_source.h"
#include "debug/race_wave.h"
#include "debug/strategy_navigation.h"
#include "debug/wave_player.h"
#include "nav/files.h"

namespace is::debug {

class GameDriver final : public Driver {
public:
    // How a driver plays beside its ordinary waves.
    struct Taste {
        bool by_orders = false;              // it fights its duels in Command mode
        std::optional<nav::RowKind> sought;  // what it mostly chooses in Navigation
    };
    // `wave` plays the waves that are neither a race nor a duel, and is never null.
    GameDriver(std::uint32_t seed, std::unique_ptr<WavePlayer> wave, const Taste& taste)
        : random_(seed), navigation_player_(taste.sought), wave_(std::move(wave)), duel_(taste.by_orders) {}
    void step(const StateView& view, std::vector<Event>& out) override;

private:
    // Something that a visit to a screen gets beside what leads on, once.
    enum class Extra : std::uint8_t { kNone,
                                      kTitleKey,       // the intro: a key of its own, such as the demo's
                                      kMonitorClicks,  // the ambulance: at the screen on its left side
                                      kSave,           // the debriefing: a saved game
                                      kWindow };       // any: the menus, the window (wave_asides.h)

    // The screen has changed: its plan.
    void enter_screen(const StateView& view, DriverHand& hand);
    void enter_wave(const StateView& view, DriverHand& hand);
    void draw_extra(const StateView& view);
    // Gives the milliseconds after which the driver goes on.
    std::uint32_t play_extra(const StateView& view, DriverHand& hand);
    // One act on a screen other than the wave and Navigation; the milliseconds to the next one, or
    // nothing when the screen has had its time.
    std::optional<std::uint32_t> leave_screen(const StateView& view, DriverHand& hand);
    // The wave's seconds have not gone on for a minute of the clock.
    bool wave_stands_still(const StateView& view);
    void give_up(const StateView& view, DriverHand& hand);

    DriverRandom random_;
    NavigationPlayer navigation_player_;
    std::unique_ptr<WavePlayer> wave_;
    RaceWave race_;
    DuelWave duel_;
    WavePlayer* playing_ = nullptr;  // the one of the three that plays the wave, from its start to its end
    int state_ = -1;            // of the last view
    bool navigation_ = false;   // the Navigation window was open in the last view
    std::uint32_t since_ = 0;   // the tick at which the screen came
    std::uint32_t next_ = 0;    // the tick of the next act
    std::optional<std::uint32_t> escape_ms_;  // when the screen gets an Esc before its time is over
    Extra extra_ = Extra::kNone;
    std::uint32_t extra_ms_ = 0;     // and when it gets this
    int seconds_ = 0;                // of the wave, in the last view
    std::uint32_t seconds_at_ = 0;   // the tick at which they came
    int waves_ = 0;             // of this game
    int game_waves_ = 0;        // so many it is to have
    bool gave_up_ = false;
};

}  // namespace is::debug
