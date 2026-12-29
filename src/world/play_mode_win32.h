// The F12 toggle's call into the wave's frame (play_mode.h PlayModeHost). Win32 only.
#pragma once

#ifdef _WIN32

namespace is::world {

// seg13:0x2f30(DGROUP:0x9646) on the program's World outside a frame: the command line from what the
// player's ship is doing (player_tick.h ship_goal_text). Nothing before the first wave.
void program_command_line();

}  // namespace is::world
#endif
