// The play mode, DGROUP:0x9134 `PlayMode`: who flies the player's ship (docs/re/pilots.md "PlayMode:
// every writer and the readers"). The word has one home, World::play_mode (world.h); everything else
// reads it there or takes it as a parameter. Portable.
//
// The F12 key turns the word through toggle_play_mode, below; what it needs of the program comes
// through PlayModeHost.
//
// The original compares the word as a signed integer and copies it from an INI key and from a
// saved game's byte unchecked, so the type holds any 16-bit value and the predicates below are the
// original's compares; the INI and the saved game keep their integer.
#pragma once

#include <cstdint>

namespace is::world {

class World;

enum class PlayMode : std::int16_t {
    kAction = 0,          // Action mode: the player flies
    kCommand = 1,         // Command (Strategy) mode: the computer pilot flies the player's ship by the
                          // player's orders; also the demo, and the travel of a perspective shift
                          // [BYTES seg15:0x5a6a seg11:0xb050]
    kVirusedAction = 2,   // a virus has the ship of a player in Action mode [BYTES seg13:0x192b]
    kVirusedCommand = 3,  // a virus has the ship of a player in Command mode [BYTES seg13:0x1947]
    kVirusedDemo = 4,     // a virus has the demo's ship [BYTES seg13:0x195d]
};

// ---- the integer of the INI key `PlayMode` and of the saved game's header byte +0x16e
constexpr PlayMode play_mode_from_int(int v) { return static_cast<PlayMode>(static_cast<std::int16_t>(v)); }
constexpr std::int16_t play_mode_int(PlayMode m) { return static_cast<std::int16_t>(m); }

// ---- who flies
// The word is 0: the player's keys and stick fly the ship.
constexpr bool player_flies(PlayMode m) { return m == PlayMode::kAction; }
// The word is not 0: the computer pilot flies it.
constexpr bool computer_flies(PlayMode m) { return !player_flies(m); }
// The Strategy player: the computer pilot flies the ship of a player's game (`player_game` is
// DGROUP:0x95bc, 0 in the demo and while a virus has the player's ship).
constexpr bool flies_by_orders(PlayMode m, std::int16_t player_game) {
    return computer_flies(m) && player_game != 0;
}

// ---- the virus
// The word is above 1, signed: a virus has the player's ship.
constexpr bool is_virused(PlayMode m) { return play_mode_int(m) > play_mode_int(PlayMode::kCommand); }
// The word is above 2, signed: it took the ship while the computer pilot flew it.
constexpr bool is_virused_under_pilot(PlayMode m) {
    return play_mode_int(m) > play_mode_int(PlayMode::kVirusedAction);
}
// The mode a virus turns `m`, a mode that is not virused, into. The demo's ship is always under the
// computer pilot; a demo in Action mode, which the game never makes, keeps its mode [BYTES
// seg13:0x1905-0x195d].
constexpr PlayMode virused_mode(PlayMode m, std::int16_t player_game) {
    if (player_game != 0) return player_flies(m) ? PlayMode::kVirusedAction : PlayMode::kVirusedCommand;
    return player_flies(m) ? m : PlayMode::kVirusedDemo;
}
// The mode the end of the virus gives back; any other mode stays [BYTES seg4:0x4ac-0x4cc
// seg4:0x5d2-0x5de seg8:0x12d-0x184].
constexpr PlayMode mode_after_virus(PlayMode m) {
    if (m == PlayMode::kVirusedAction) return PlayMode::kAction;
    if (m == PlayMode::kVirusedCommand || m == PlayMode::kVirusedDemo) return PlayMode::kCommand;
    return m;
}
// Whether that end makes DGROUP:0x95bc 1 again: the ship was the player's, not the demo's.
constexpr bool returns_to_player(PlayMode m) {
    return m == PlayMode::kVirusedAction || m == PlayMode::kVirusedCommand;
}

// ---- the F12 key
// What the toggle reaches outside the World; the defaults do nothing, and refuse Command mode.
class PlayModeHost {
public:
    virtual ~PlayModeHost() = default;
    // seg10:0xa96c, the Command-mode prompt: true when the switch goes on (dialogs/dialogs_win32.h
    // confirm_command_mode).
    virtual bool confirm_command_mode() { return false; }
    // seg13:0x2f30(DGROUP:0x9646): the command line from what the player's ship is doing
    // (player_tick.h ship_goal_text).
    virtual void rebuild_command_line() {}
    // DGROUP:0x1038 = 1: the next wave pass lays the screen out again, seg2:0xba4.
    virtual void request_relayout() {}
    // PostMessage(DGROUP:0x16, 0x9a5, 0, 0): the menu bar of the mode, seg2:0x16a2.
    virtual void post_menu_reload() {}
};
// seg11:0x6d6c, WM_KEYUP VK_F12 in a player's game (input.h key_message holds the gates before it)
// [BYTES seg11:0x6d6c-0x6dc1 seg11:0x71c6-0x71cc]. Any mode but Action turns to Action, with no
// question and no other store. Action turns to Command unless the wave is a race (DGROUP:0x9320 = 6)
// or Demon's Gate (DGROUP:0x92e8 != 0) or the prompt is not answered Yes; the command line
// DGROUP:0x8630 is emptied and made again at once. Every path, the refused ones too, asks for the
// relayout, stores the mode in DGROUP:0x9378 (shift.h ShiftWords::saved_mode) and posts the menu
// reload, so a refused F12 also repaints the screen.
void toggle_play_mode(World& w, PlayModeHost& h);
// The last stores of the briefing entry seg9:0x5cca: a player's game flies a race and Demon's Gate in
// Action mode, and the mode stays so after the wave [BYTES seg9:0x5fc3-0x5fc8 seg9:0x6086-0x608d
// seg9:0x6099-0x60a7]. The placement, which copies the mode into DGROUP:0x9378, has run before them
// (seg9:0x5e5d, seg9:0x698a), so that word keeps the mode the wave was entered in.
void briefing_play_mode(World& w);

}  // namespace is::world
