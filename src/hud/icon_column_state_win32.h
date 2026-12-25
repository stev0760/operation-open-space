// What the IS_ICON column window (icon_column_win32.h) keeps for the program's whole run. Win32
// only.
#pragma once

#ifdef _WIN32

namespace is::hud {

// HudModule::icon_column. No constructor written by hand (module_win32.h).
struct IconColumn {};
IconColumn& icon_column();

}  // namespace is::hud
#endif
