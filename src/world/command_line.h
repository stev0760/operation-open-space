// The command line DGROUP:0x8630 (World::command_line): what the player's ship is doing, which
// Command mode shows at the foot of the play area (docs/re/pilots.md "The command line"). The
// activity text is written into it every 1500 ms (player_tick.h ship_goal_text), and a notice takes
// its place until the next of those writes. The drawing seg7:0x1f38 is hud/command_line.h's.
// Portable, no Win32.
#pragma once

#include <cstddef>
#include <string>

namespace is::world {

class World;

// DGROUP:0x8630 has 80 bytes: no instruction names DGROUP:0x8631 ... 0x867f, and DGROUP:0x8680 is
// the next table. No writer of the original bounds its text.
constexpr std::size_t kCommandLineMax = 79;

// `text` as the command line holds it: cut to 79 characters, a cut logged once [DESIGN ADR 0016
// decision 2].
std::string held_command_line(std::string text);

// LoadString into a 40-byte buffer, as the notices load their parts: at most 39 characters.
std::string loaded_40(std::string text);

// What every notice stores: the text, and DGROUP:0x58c = 1, which has the line drawn at the next pass.
// The time DGROUP:0x5c0 = now + 1200 that the original stores beside them is read by no instruction,
// so the port has no word for it [BYTES seg7:0x7ef-0x7f8].
void command_line_notice(World& w, std::string text);

}  // namespace is::world
