// The menu refresh seg2:0x170e on the window's menu: the Win32 half of defender_menu.h. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <vector>

#include "hud/defender_menu.h"

namespace is::hud {

// The plan on the window's menu: GetSubMenu, GetMenuItemCount for an all-items step, and
// EnableMenuItem; then DrawMenuBar is not called (the original calls none) [BYTES seg2:0x170e-0x18b6].
void apply_menu_plan(HMENU menu, const std::vector<MenuStep>& plan);

}  // namespace is::hud
#endif
