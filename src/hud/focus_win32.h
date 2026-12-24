// The input focus of the HUD's owned windows (IS_ICON, IS_WATCH, IS_SMART). Win32 only.
#pragma once

#include <windows.h>

#include "app/app.h"

namespace is::hud {

// SetActiveWindow(main) as the original calls it after a window's creation, move and scale
// (seg7:0x649b, seg7:0x6273). On the original's Windows that call returned the input focus to
// main. Under a window manager (Wine on a desktop) the new owned window keeps the X focus,
// GetForegroundWindow stays on it and the timer's focus test (seg2:0x1327) pauses the game
// until the player clicks main; so the port also restores the foreground window
// [DESIGN ADR 0013 decision 3]. A host without a window manager (headless Wine) leaves main
// active and both calls do nothing.
inline void reactivate_main() {
    if (!app::g.main) return;
    SetActiveWindow(app::g.main);
    if (GetForegroundWindow() != app::g.main) SetForegroundWindow(app::g.main);
}

}  // namespace is::hud
