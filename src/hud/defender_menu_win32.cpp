// The menu refresh on the window's menu (defender_menu_win32.h). Win32 only: the host build
// compiles this file empty.
#ifdef _WIN32
#include "hud/defender_menu_win32.h"

namespace is::hud {

void apply_menu_plan(HMENU menu, const std::vector<MenuStep>& plan) {
    if (!menu) return;
    for (const MenuStep& s : plan) {
        HMENU sub = GetSubMenu(menu, s.submenu);  // USER.159 [BYTES seg2:0x174c]
        if (!sub) continue;
        if (s.item == kMenuAllItems) {
            const int n = GetMenuItemCount(sub);  // USER.263 [BYTES seg2:0x1755]
            for (int i = 0; i < n; ++i) EnableMenuItem(sub, static_cast<UINT>(i), s.flags);  // USER.155
        } else {
            EnableMenuItem(sub, static_cast<UINT>(s.item), s.flags);
        }
    }
}

}  // namespace is::hud
#endif
