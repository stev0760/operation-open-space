// The F12 toggle's call into the wave's frame (play_mode_win32.h). Win32 only: the host build
// compiles this file empty.
#ifdef _WIN32
#include "world/play_mode_win32.h"

#include "world/flight_runtime_win32.h"
#include "world/player_tick.h"

namespace is::world {

void program_command_line() {
    FlightRuntime& r = rt();
    if (!r.world) return;
    UpdateCtx c = make_ctx(r);
    ship_goal_text(c, r.g.player);
}

}  // namespace is::world
#endif
