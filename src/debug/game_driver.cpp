#include "debug/game_driver.h"

#include <algorithm>
#include <array>
#include <string>

#include "debug/keys.h"
#include "debug/wave_asides.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "shell/game_state.h"
#include "world/world.h"

namespace is::debug {

namespace {

constexpr std::uint32_t kInsistPeriodMs = 5000;
constexpr std::uint32_t kNavigationMs = 1000, kNavigationSpreadMs = 2000;  // before the first act there
constexpr std::uint32_t kNavigationPatienceMs = 120'000;
constexpr std::uint32_t kStandstillMs = 60'000;  // a wave whose seconds do not go on for so long is stuck
constexpr std::uint32_t kStickMiddle = 0x8000;
constexpr int kFewestWaves = 6;
constexpr std::uint32_t kWavesSpread = 20;

// What the driver does with a screen that a player only looks at.
struct Screen {
    int state = 0;
    std::uint32_t escape_percent = 0;  // so often it gets an Esc,
    std::uint32_t escape_ms = 0, escape_spread_ms = 0;  // so long after it came
    std::uint32_t insist_ms = 0;       // from here on it gets one every five seconds
    std::uint32_t patience_ms = 0;     // and here it should have ended
};
// The intro asks for a new game after Esc. The debriefing opens Navigation by itself in Command mode.
// The Hall of Justice takes no input [BYTES seg7:0x197].
constexpr std::array<Screen, 9> kScreens = {{{shell::kIntro, 100, 3000, 0, 8000, 120'000},
                                             {shell::kDebriefing, 0, 0, 0, 30'000, 90'000},
                                             {shell::kBriefing, 90, 0, 10'000, 180'000, 240'000},
                                             {shell::kGameOver, 50, 0, 10'000, 60'000, 90'000},
                                             {shell::kHighScores, 50, 0, 20'000, 60'000, 90'000},
                                             {shell::kAmbulance, 25, 0, 20'000, 90'000, 180'000},
                                             {shell::kHelp, 0, 0, 0, 60'000, 60'000},
                                             {shell::kJustice, 0, 0, 0, 180'000, 180'000},
                                             {shell::kEnding, 0, 0, 0, 180'000, 180'000}}};

// One visit in so many gets the screen's own extra, and one in so many something with the window.
constexpr std::uint32_t kOwnExtraOneIn = 6, kWindowOneIn = 12;
// The intro takes keys once it has measured the speed, and its Esc comes after three seconds.
constexpr std::uint32_t kTitleKeyMs = 1800;
constexpr std::uint32_t kExtraSpreadMs = 8000;
constexpr std::uint32_t kExtraEndsMs = 1000;  // before the screen goes on by the driver
// The title's keys: the new demo, the demo, its start, the order form, the next page
// [BYTES seg11:0x7959-0x7b13].
constexpr std::array<std::uint16_t, 5> kTitleKeys = {'S', 'D', 'C', 'R', kKeySpace};
constexpr std::uint16_t kSaveCommand = 0x1a6;  // shell/command_table.h

const Screen& screen_of(int state) {
    for (const Screen& s : kScreens)
        if (s.state == state) return s;
    return kScreens.back();
}

}  // namespace

void GameDriver::step(const StateView& view, std::vector<Event>& out) {
    if (gave_up_) return;
    DriverHand hand(view.tick, out);
    // A joystick stands beside the keyboard from the start. A program that finds none leaves it for good.
    if (state_ == -1) hand.act(JoystickEvent{JoystickReading{kStickMiddle, kStickMiddle, 0}});
    if (view.state != state_ || view.navigation != navigation_) enter_screen(view, hand);
    if (!shell::tick_reached(view.tick, next_)) return;
    const std::uint32_t here = view.tick - since_;
    std::optional<std::uint32_t> wait;
    if (!view.navigation && view.state != shell::kWave) wait = leave_screen(view, hand);
    else if (!view.navigation) wait = wave_stands_still(view) ? std::nullopt : playing_->act(view, hand, random_);
    else if (here < kNavigationPatienceMs) wait = navigation_player_.act(view, hand, random_);
    if (!wait) return give_up(view, hand);
    next_ = view.tick + *wait;
}

void GameDriver::enter_screen(const StateView& view, DriverHand& hand) {
    const int before = state_;
    if (before == shell::kWave) playing_->let_go(hand);
    if (playing_ != nullptr && !shell::within_a_wave(view.state)) {
        playing_->ended(view, hand);
        playing_ = nullptr;
    }
    state_ = view.state;
    navigation_ = view.navigation;
    since_ = view.tick;
    next_ = view.tick;
    seconds_at_ = view.tick;
    escape_ms_.reset();
    extra_ = Extra::kNone;
    if (view.navigation) {
        navigation_player_.begin();
        next_ = view.tick + kNavigationMs + random_.below(kNavigationSpreadMs);
    } else if (view.state != shell::kWave) {
        const Screen& s = screen_of(view.state);
        if (random_.below(100) < s.escape_percent) escape_ms_ = s.escape_ms + random_.below(s.escape_spread_ms);
        // In Action mode nothing opens Navigation for the player.
        const bool by_hand = view.world != nullptr && view.world->play_mode == world::PlayMode::kAction;
        if (view.state == shell::kDebriefing && by_hand) escape_ms_ = kInsistPeriodMs;
        if (view.state == shell::kIntro) waves_ = 0;
        draw_extra(view);
    } else if (playing_ != nullptr) {
        playing_->resume(view);
    } else {
        enter_wave(view, hand);
    }
}

void GameDriver::enter_wave(const StateView& view, DriverHand& hand) {
    if (waves_ == 0) game_waves_ = kFewestWaves + static_cast<int>(random_.below(kWavesSpread));
    ++waves_;
    playing_ = wave_.get();
    if (view.world != nullptr && view.world->kind == world::kRaceWave) playing_ = &race_;
    if (view.world != nullptr && view.world->kind == world::kDuelWave) playing_ = &duel_;
    playing_->begin(view, waves_ > game_waves_, hand, random_);
}

bool GameDriver::wave_stands_still(const StateView& view) {
    if (view.seconds != seconds_) {
        seconds_ = view.seconds;
        seconds_at_ = view.tick;
    }
    return view.tick - seconds_at_ >= kStandstillMs;
}

// ---- beside what leads on

void GameDriver::draw_extra(const StateView& view) {
    const bool own = random_.one_in(kOwnExtraOneIn);
    extra_ms_ = random_.below(kExtraSpreadMs);
    if (random_.one_in(kWindowOneIn)) extra_ = Extra::kWindow;
    if (!own) return;
    if (view.state == shell::kIntro) {
        extra_ = Extra::kTitleKey;
        extra_ms_ = kTitleKeyMs;
    } else if (view.state == shell::kAmbulance) {
        extra_ = Extra::kMonitorClicks;
    } else if (view.state == shell::kDebriefing) {
        extra_ = Extra::kSave;
    }
}

std::uint32_t GameDriver::play_extra(const StateView& view, DriverHand& hand) {
    const Extra extra = extra_;
    extra_ = Extra::kNone;
    switch (extra) {
    case Extra::kNone: break;
    case Extra::kWindow: return window_aside(hand, random_);
    case Extra::kTitleKey: hand.tap(kTitleKeys[random_.below(kTitleKeys.size())]); break;
    case Extra::kSave: hand.act(CommandEvent{kSaveCommand}); break;
    case Extra::kMonitorClicks: {
        // Its place goes with the size of the picture: some clicks over the left half find it.
        constexpr std::uint32_t kClicks = 6, kBetweenMs = 400;
        const auto below = [&](int size) { return static_cast<int>(random_.below(static_cast<std::uint32_t>(std::max(size, 1)))); };
        for (std::uint32_t i = 0; i < kClicks && view.world != nullptr; ++i) {
            const int x = below(view.world->W / 2);
            const int y = view.world->H / 4 + below(view.world->H / 2);
            hand.act(ButtonEvent{Button::kLeft, Press::kDown, x, y}, i * kBetweenMs);
            hand.act(ButtonEvent{Button::kLeft, Press::kUp, x, y}, i * kBetweenMs + DriverHand::kTapMs);
        }
        return kClicks * kBetweenMs;
    }
    }
    return kExtraEndsMs;
}

std::optional<std::uint32_t> GameDriver::leave_screen(const StateView& view, DriverHand& hand) {
    const Screen& s = screen_of(view.state);
    const std::uint32_t here = view.tick - since_;
    if (here >= s.patience_ms) return std::nullopt;
    const std::uint32_t end = s.patience_ms - here;
    if (extra_ != Extra::kNone && here >= extra_ms_) return std::min(play_extra(view, hand), end);
    if ((escape_ms_ && here >= *escape_ms_) || here >= s.insist_ms) {
        hand.tap(static_cast<std::uint16_t>(shell::kVkEscape));
        escape_ms_.reset();
        return std::min(kInsistPeriodMs, end);
    }
    std::uint32_t wait = (escape_ms_ ? *escape_ms_ : s.insist_ms) - here;
    if (extra_ != Extra::kNone) wait = std::min(wait, extra_ms_ - here);
    return wait;
}

// The note names the screen, and the check behind it ends the run; both are in the record, which so
// ends the same way without the driver.
void GameDriver::give_up(const StateView& view, DriverHand& hand) {
    const std::string where = view.navigation ? "the Navigation window in state " : "state ";
    hand.note("driver: no way out of " + where + std::to_string(view.state) + " after " +
              std::to_string((view.tick - since_) / 1000) + " s");
    hand.act(CheckEvent{ValueName::kState, Compare::kEqual, -1});
    gave_up_ = true;
}

}  // namespace is::debug
