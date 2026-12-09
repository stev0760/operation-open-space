// seg2:0x170e, the menu refresh, with its flag rule seg2:0x18b8 (docs/re/defenders.md section 6
// "Menu"; work/analysis/m5/s5-defenders.md claim 59, CONFIRMED by s5-defenders-verify.md; "Port
// plan" item 12). M5 stage 5, track PICTURES. The routine was read whole from the listing for
// this track [BYTES seg2:0x170e-0x18b6 seg2:0x18b8-0x1908] (pictures-report.md, "Readings no
// verifier has checked"):
//
//   if DGROUP:0x90f6 (INI Menu) == 0: return                                    seg2:0x171b
//   m = (PlayMode DGROUP:0x9134 != 0) ? 1 : 0                                     seg2:0x1724-0x1732
//   f = seg2:0x18b8(DGROUP:0x95fa)
//   every item of GetSubMenu(DGROUP:0x90fa, m + 1) (Ship Cmds): EnableMenuItem(f) seg2:0x1737-0x177b
//   GetSubMenu(m + 3) (Watch): items 1 and 2 with f                              seg2:0x177d-0x17a3
//   n = 1 at the first k < DGROUP:0x940a whose entry owner words are (14, DGROUP:0x9646)
//       (the literal 14, no `state` test; the loop stops there), else 0           seg2:0x17a8-0x17d1
//   f = seg2:0x18b8(n); every item of GetSubMenu(m + 2) (Defenders) with f        seg2:0x17d4-0x1818
//   f = seg2:0x18b8(DGROUP:0x91fc); GetSubMenu(m + 3) item 3 with f               seg2:0x181a-0x183c
//   f = seg2:0x18b8(1); GetSubMenu(0) (Game) items 0 and 3 with f                 seg2:0x1841-0x186c
//   if DGROUP:0x95bc == 0: every item of GetSubMenu(m) with that f                seg2:0x1871-0x18ae
//
//   seg2:0x18b8(v): r = v; r = 0 when DGROUP:0x95bc == 0 (the demo or a virused player) or the
//   screen state DGROUP:0x90f4 is 0, 4 or 5; return r ? 0x400 : 0x401             seg2:0x18c5-0x18ff
//   (MF_BYPOSITION | MF_ENABLED, MF_BYPOSITION | MF_GRAYED).
//
// The menu is ENG_LANG.DLL MENU 101 (or 102 with the Strategy submenu at position 1): Game, Ship
// Cmds, Defenders, Watch, Help [BYTES ENG_LANG.DLL MENU 101 MENU 102]. Its Watch submenu has three
// items, so the call for item 3 finds no item and changes nothing, as EnableMenuItem does for a
// position past the end [REF Win16 SDK EnableMenuItem]; the port makes the same call.
//
// Callers of seg2:0x170e: the capture with defenders handed over (seg13:0x1ba6), the gate's vanish
// (seg7:0x19fa) and the entry effect (seg7:0x1ae1), among others; the port's three hook points are
// world/capture.h, world/gate_exit.h and world/entry_effect.h `menu_refresh()`.
//
// The plan is portable; apply_menu_plan is the Win32 half.
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace is::hud {

constexpr unsigned kMenuEnabled = 0x400;  // MF_BYPOSITION | MF_ENABLED [BYTES seg2:0x18fa]
constexpr unsigned kMenuGrayed = 0x401;   // MF_BYPOSITION | MF_GRAYED [BYTES seg2:0x18f3]
constexpr int kMenuAllItems = -1;         // the loops over GetMenuItemCount's items

// seg2:0x18b8(v), the flag of a condition v [BYTES seg2:0x18c5-0x18ff].
unsigned menu_flag(int v, int player_game_95bc, int screen_state_90f4);

// One entry's owner words (DGROUP:0x5304 / DGROUP:0x5306 + 0x24k).
struct DefenderOwner {
    std::int16_t pool = 0, rec = 0;
};
// seg2:0x17a8-0x17d1: 1 when an entry k < in_use (DGROUP:0x940a) has the owner (14, player),
// stopping at the first, else 0. `owner(k)` gives entry k's owner words.
int player_defender_count(int in_use, std::int16_t player, const std::function<DefenderOwner(int k)>& owner);

// The words seg2:0x170e reads.
struct MenuRefreshWords {
    int menu_on = 1;            // DGROUP:0x90f6, INI Menu (0: no menu bar, the routine returns)
    int play_mode = 0;          // DGROUP:0x9134 PlayMode
    int all_ships = 0;          // DGROUP:0x95fa, the All Ships window's rows
    int defenders = 0;          // seg2:0x17a8's count (player_defender_count)
    int icons_left = 0;         // DGROUP:0x91fc, the icons still in play
    int player_game = 1;        // DGROUP:0x95bc (0: the demo, or a virused player)
    int screen_state = 1;       // DGROUP:0x90f4
};

// One EnableMenuItem(GetSubMenu(DGROUP:0x90fa, submenu), item, flags), every item of the submenu
// for item kMenuAllItems.
struct MenuStep {
    int submenu = 0;
    int item = 0;
    unsigned flags = 0;
    bool operator==(const MenuStep& o) const { return submenu == o.submenu && item == o.item && flags == o.flags; }
};
// The calls of seg2:0x170e in its order; empty when the menu is off.
std::vector<MenuStep> menu_refresh_plan(const MenuRefreshWords& w);

// The Defenders submenu's flag alone (position m + 2), the rule of claim 59.
unsigned defenders_menu_flag(const MenuRefreshWords& w);

#ifdef _WIN32
// The plan on the window's menu: GetSubMenu, GetMenuItemCount for an all-items step, and
// EnableMenuItem; then DrawMenuBar is not called (the original calls none) [BYTES seg2:0x170e-0x18b6].
void apply_menu_plan(HMENU menu, const std::vector<MenuStep>& plan);
#endif

}  // namespace is::hud
