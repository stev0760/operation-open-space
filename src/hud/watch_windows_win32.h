// What the watch windows IS_WATCH and IS_SMART (watch_win32.cpp) keep for the program's whole run.
// Win32 only.
#pragma once

#ifdef _WIN32

namespace is::hud {

// HudModule::watch. No constructor written by hand (module_win32.h).
struct WatchWindows {};
WatchWindows& watch_windows_state();

}  // namespace is::hud
#endif
