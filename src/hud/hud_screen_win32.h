// What the HUD's hooks (hooks.cpp) keep for the program's whole run. Win32 only.
#pragma once

#ifdef _WIN32

namespace is::hud {

// HudModule::screen. No constructor written by hand (module_win32.h).
struct HudScreen {};
HudScreen& hud_screen();

}  // namespace is::hud
#endif
