#include "debug/key_driver.h"

#include <algorithm>
#include <array>
#include <cstddef>

#include "debug/keys.h"
#include "shell/frame_scheduler.h"
#include "shell/game_state.h"

namespace is::debug {

namespace {

// A tap and the chord let go before the shortest time to the next act, so that no two acts mix.
constexpr std::uint32_t kTapMs = 50;
constexpr std::uint32_t kShortestActMs = 60, kActSpreadMs = 350;
constexpr std::uint32_t kPeriodMs = 2000;  // outside a wave

constexpr std::uint32_t kNavigationMs = 1500;    // the first act in the Navigation window
constexpr std::uint32_t kRowToButtonMs = 500;
constexpr int kDirectoryList = 101, kEnterButton = 1;
constexpr std::uint32_t kIntroMs = 12'000;       // the intro measures the speed in this time
constexpr std::uint32_t kScreenMs = 5000;        // a screen between the waves is looked at so long
constexpr std::uint32_t kWaveQuietMs = 1000;     // no key at the start of a wave
constexpr std::uint32_t kWaveStartMs = 3500;     // then Delete alone, which turns the cheat keys on and off
constexpr std::uint32_t kDestructMs = 120'000;   // no self-destruction (Ctrl+Alt+X) before

constexpr std::uint16_t kKeyDelete = 0x2e;
constexpr std::uint16_t kKeyLeft = 0x25, kKeyUp = 0x26, kKeyRight = 0x27, kKeyDown = 0x28;
constexpr std::uint16_t kKeyPlus = 0x6b, kKeyMinus = 0x6d;

// The thrust stands three times, so that the ship moves about.
constexpr std::array<std::uint16_t, 6> kFlightKeys = {kKeyLeft, kKeyRight, kKeyUp, kKeyUp, kKeyUp, kKeyDown};
// Left out, because they open the help, change the rules for the session or leave the mode: F1, F2,
// F6, F9, F12, Esc and Alt+S.
// clang-format off
constexpr std::array<std::uint16_t, 37> kTapKeys = {
    0x09, 0x0d, 'Z', 'T', 'R', 'I', 'Y', 'V', 'U', 'B', 'M', 'W', 'P', 'S', 'D', 'A', 'E', 'G', 'C', 'F',
    kKeyCapsLock, kKeyPlus, kKeyMinus, kKeyDelete, 0x72, 0x73, 0x74, 0x76, 0x77,
    '2', '3', '4', '5', '7', '8', '9', 'H'};
// clang-format on
constexpr std::array<std::uint16_t, 11> kCtrlKeys = {'T', 'C', 'D', 'E', 'F', 'G', 'H', 'S', 'A', kKeyPlus, kKeyMinus};
constexpr std::array<std::uint16_t, 2> kAltKeys = {'I', 'R'};

// Out of a hundred acts in a wave, up to which draw each kind goes; the rest is the self-destruction.
constexpr std::uint32_t kFlightShare = 40, kFireShare = 55, kTapShare = 88, kCtrlShare = 95, kAltShare = 98;

}  // namespace

void KeyDriver::Hand::tap(std::uint16_t vk) {
    key(vk, true);
    key(vk, false, kTapMs);
}

std::uint32_t KeyDriver::draw(std::uint32_t below) {
    random_ = random_ * 1103515245u + 12345u;
    return below == 0 ? 0 : (random_ >> 16 & 0x7fffu) % below;
}

void KeyDriver::toggle(std::uint16_t vk, Hand& hand) {
    const auto held = std::find(held_.begin(), held_.end(), vk);
    const bool press = held == held_.end();
    if (press) held_.push_back(vk);
    else held_.erase(held);
    hand.key(vk, press);
}

void KeyDriver::step(const StateView& view, std::vector<Event>& out) {
    Hand hand(view.tick, out);
    if (view.state != state_ || view.navigation != navigation_) {
        state_ = view.state;
        navigation_ = view.navigation;
        state_since_ = view.tick;
        next_ = view.tick;
        row_chosen_ = false;
        for (const std::uint16_t vk : held_) hand.key(vk, false);
        held_.clear();
    }
    if (!shell::tick_reached(view.tick, next_)) return;
    const std::uint32_t in_state = view.tick - state_since_;
    std::uint32_t wait = 0;
    if (view.navigation) wait = choose_in_navigation(view, hand);
    else if (view.state == shell::kWave) wait = play_wave(in_state, hand);
    else wait = leave_state(view, hand);
    next_ = view.tick + wait;
}

std::uint32_t KeyDriver::choose_in_navigation(const StateView& view, Hand& hand) {
    const std::uint32_t in_state = view.tick - state_since_;
    if (in_state < kNavigationMs) return kNavigationMs - in_state;
    ControlAct act;
    if (row_chosen_) {
        row_chosen_ = false;
        act.kind = ControlAct::Kind::kPress;
        act.id = kEnterButton;
        hand.act(NavigationEvent{act});
        return kPeriodMs - kRowToButtonMs;
    }
    if (view.navigation_rows <= 0) return kPeriodMs;  // nothing to choose yet
    act.kind = ControlAct::Kind::kRow;
    act.id = kDirectoryList;
    act.number = static_cast<int>(draw(static_cast<std::uint32_t>(view.navigation_rows)));
    hand.act(NavigationEvent{act});
    row_chosen_ = true;
    return kRowToButtonMs;
}

std::uint32_t KeyDriver::leave_state(const StateView& view, Hand& hand) {
    if (view.state == shell::kHelp) return kPeriodMs;
    const std::uint32_t in_state = view.tick - state_since_;
    const std::uint32_t patience = view.state == shell::kIntro ? kIntroMs : kScreenMs;
    if (in_state < patience) return patience - in_state;
    if (view.state == shell::kIntro) hand.act(StartEvent{});
    else hand.tap(static_cast<std::uint16_t>(shell::kVkEscape));
    return kPeriodMs;
}

std::uint32_t KeyDriver::play_wave(std::uint32_t in_state, Hand& hand) {
    if (in_state < kWaveQuietMs) return kWaveQuietMs - in_state;
    const std::uint32_t wait = kShortestActMs + draw(kActSpreadMs);
    if (in_state < kWaveStartMs) {
        hand.tap(kKeyDelete);
        return wait;
    }
    const std::uint32_t kind = draw(100);
    if (kind < kFlightShare) {
        toggle(kFlightKeys[draw(kFlightKeys.size())], hand);
    } else if (kind < kFireShare) {
        toggle(kKeySpace, hand);
    } else if (kind < kTapShare) {
        hand.tap(kTapKeys[draw(kTapKeys.size())]);
    } else if (kind < kCtrlShare) {
        hand.act(KeyMessageEvent{kCtrlKeys[draw(kCtrlKeys.size())], false});
    } else if (kind < kAltShare) {
        hand.act(KeyMessageEvent{kAltKeys[draw(kAltKeys.size())], true});
    } else if (in_state >= kDestructMs) {
        hand.key(kKeyCtrl, true);
        hand.key(kKeyAlt, true, 1);
        hand.key('X', true, 2);
        hand.key('X', false, kTapMs);
        hand.key(kKeyAlt, false, kTapMs + 1);
        hand.key(kKeyCtrl, false, kTapMs + 2);
    }
    return wait;
}

}  // namespace is::debug
