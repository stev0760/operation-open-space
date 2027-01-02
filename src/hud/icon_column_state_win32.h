// What the IS_ICON column window (icon_column_win32.h) keeps for the program's whole run. Win32
// only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <array>
#include <memory>

#include "gfx/gfx.h"
#include "gfx/present_win32.h"
#include "hud/glint.h"
#include "world/world.h"

namespace is::hud {

// HudModule::icon_column. No constructor written by hand (module_win32.h).
struct IconColumn {
    bool registered = false;
    HWND window = nullptr;         // DGROUP:0x9458
    HMENU sys_menu = nullptr;      // DGROUP:0x945a, the window's system menu (GetSystemMenu): the window's
    int left = 0, top = 0;         // DGROUP:0x1de4 / 0x1de6 (IconLeft, IconTop)
    bool position_read = false;
    std::array<Glint, world::kIconRecords> glint{};  // of the row marks DGROUP:0x6e38 + 0x1e·(i + 3)
    gfx::ImagePtr image;
    std::unique_ptr<gfx::Presenter> presenter;
    int factor = 0;  // the main window's factor the window was last sized at; 0 before the first
};
IconColumn& icon_column();

}  // namespace is::hud
#endif
