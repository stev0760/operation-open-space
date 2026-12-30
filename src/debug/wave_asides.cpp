#include "debug/wave_asides.h"

#include <array>
#include <vector>

#include "debug/keys.h"
#include "shell/command_table.h"
#include "shell/frame_scheduler.h"

namespace is::debug {

namespace {

constexpr std::uint32_t kCommandEveryMs = 5000;  // the talk cooldown of the player in Command mode
constexpr std::uint32_t kAwayMs = 2500;
constexpr int kInPicture = 200, kInPictureSpread = 300;  // points of the picture on every screen

constexpr std::uint16_t kKeyF3 = 0x72;
constexpr std::uint16_t kKeyPlus = 0x6b, kKeyMinus = 0x6d;

// The commands of the menus and accelerators (shell/command_table.h).
constexpr std::uint16_t kAbort = 0x67, kExit = 0x6a, kExitGame = 0xb0;  // these end the game or the program
constexpr std::uint16_t kBossKey = 0x19c;
constexpr std::uint16_t kNoItem = 0xe0;                                 // the program's own: in no menu, on no key
constexpr std::uint16_t kFaster = 0x191, kSlower = 0x19b;               // the speed of the game
constexpr std::uint16_t kManual = 0xf0;

void click(Button button, DriverHand& hand, DriverRandom& random) {
    const int x = kInPicture + static_cast<int>(random.below(kInPictureSpread));
    const int y = kInPicture + static_cast<int>(random.below(kInPictureSpread));
    hand.act(ButtonEvent{button, Press::kDown, x, y});
    hand.act(ButtonEvent{button, Press::kUp, x, y}, DriverHand::kTapMs);
}

// The first act, and after a while the one that takes it back.
std::uint32_t there_and_back(const What& there, const What& back, DriverHand& hand, DriverRandom& random) {
    hand.act(there);
    hand.act(back, kAwayMs);
    return kAwayMs + thought(random);
}

// One of the commands of the menus and the accelerators. The speed's have an act of their own, so that the
// game does not end at another speed, and so has the one that hides the window. It is sent whether or not the
// menu greys its item at the moment, as those of the defenders without one: what a run meets that way is a
// player's only if the item can be chosen there.
std::uint16_t harmless_command(DriverRandom& random) {
    std::vector<std::uint16_t> ids;
    for (const shell::CommandEntry& e : shell::command_table()) {
        const bool left_out = e.id == kAbort || e.id == kExit || e.id == kExitGame || e.id == kBossKey ||
                              e.id == kFaster || e.id == kSlower || e.id == kNoItem;
        if (!left_out) ids.push_back(e.id);
    }
    return ids[random.below(static_cast<std::uint32_t>(ids.size()))];
}

}  // namespace

std::uint32_t window_aside(DriverHand& hand, DriverRandom& random) {
    const auto system = [](std::uint16_t code) { return SystemEvent{code}; };
    switch (random.below(9)) {
    case 0: return there_and_back(FocusEvent{false}, FocusEvent{true}, hand, random);
    case 1: return there_and_back(system(shell::kScMinimize), system(shell::kScRestore), hand, random);
    case 2: return there_and_back(CommandEvent{kBossKey}, system(shell::kScRestore), hand, random);
    case 3: return there_and_back(system(shell::kScMainMenus), system(shell::kScMainMenus), hand, random);
    case 4: {  // the second press of a double click turns the full screen into a window, and back
        const What press = ButtonEvent{Button::kLeft, Press::kDouble, kInPicture, kInPicture};
        return there_and_back(press, press, hand, random);
    }
    case 5: hand.act(CommandEvent{shell::kScGameOptions}); break;
    case 6: hand.act(CommandEvent{kManual}); break;
    case 7: click(Button::kLeft, hand, random); break;
    default: click(Button::kRight, hand, random); break;  // the popup menu
    }
    return thought(random);
}

void WaveAsides::begin(std::uint32_t tick) { command_after_ = tick + kCommandEveryMs; }

std::uint32_t WaveAsides::act(const StateView& view, DriverHand& hand, DriverRandom& random) {
    static constexpr std::array<std::uint16_t, 9> kOrders = {'T', 'C', 'D', 'E', 'F', 'G', 'H', 'S', 'A'};
    static constexpr std::array<std::uint16_t, 3> kDefenderOrders = {'A', 'E', 'H'};
    static constexpr std::array<std::uint16_t, 2> kWindows = {'I', 'R'};
    // The displays, the sound of the mark and the radar; V and U step the mark through viruses and defenders.
    static constexpr std::array<std::uint16_t, 9> kKeys = {'W', 'B', 'M', 'Z', 'V', 'U',
                                                           kKeyCapsLock, kKeyPlus, kKeyMinus};
    const auto one_of = [&](const auto& keys) { return keys[random.below(static_cast<std::uint32_t>(keys.size()))]; };
    switch (random.below(15)) {
    case 0:
    case 1:
    case 2:
        if (!shell::tick_reached(view.tick, command_after_)) break;
        command_after_ = view.tick + kCommandEveryMs;
        hand.ctrl(one_of(kOrders));
        break;
    case 3: hand.alt(one_of(kDefenderOrders)); break;
    case 4: hand.ctrl(random.one_in(2) ? kKeyPlus : kKeyMinus); break;  // the size of the picture
    case 5: hand.alt(one_of(kWindows)); break;
    case 6: hand.tap('P'); break;  // the view shifts to the marked ship
    case 7: hand.tap(static_cast<std::uint16_t>('1' + random.below(9))); break;
    case 8: hand.tap(static_cast<std::uint16_t>(kKeyF3 + random.below(7))); break;
    case 9:
    case 10: return window_aside(hand, random);
    case 11: hand.act(CommandEvent{harmless_command(random)}); break;
    case 12: {
        const bool faster = random.one_in(2);
        return there_and_back(CommandEvent{faster ? kFaster : kSlower}, CommandEvent{faster ? kSlower : kFaster}, hand,
                              random);
    }
    default: hand.tap(one_of(kKeys)); break;
    }
    return thought(random);
}

}  // namespace is::debug
