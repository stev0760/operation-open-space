// seg2:0x170e and seg2:0x18b8, the menu refresh: see defender_menu.h. M5 stage 5, track PICTURES.
#include "hud/defender_menu.h"

namespace is::hud {

unsigned menu_flag(int v, int player_game_95bc, int screen_state_90f4) {
    int r = v;                           // [BYTES seg2:0x18c5-0x18c8]
    if (player_game_95bc == 0) r = 0;    // [BYTES seg2:0x18cb-0x18d2]
    const int s = static_cast<std::int16_t>(screen_state_90f4);
    if (s == 0 || s == 4 || s == 5) r = 0;  // `or; je` and `sub 4; jl; jo; dec; jg` [BYTES seg2:0x18d7-0x18e8]
    return static_cast<std::int16_t>(r) == 0 ? kMenuGrayed : kMenuEnabled;  // [BYTES seg2:0x18ed-0x18ff]
}

int player_defender_count(int in_use, std::int16_t player, const std::function<DefenderOwner(int k)>& owner) {
    if (!owner) return 0;
    // for k < DGROUP:0x940a: owner pool == 14 (literal) and owner rec == DGROUP:0x9646 -> 1, stop
    // [BYTES seg2:0x17a8-0x17d1]
    for (int k = 0; k < static_cast<std::int16_t>(in_use); ++k) {
        const DefenderOwner o = owner(k);
        if (o.pool == 14 && o.rec == player) return 1;
    }
    return 0;
}

std::vector<MenuStep> menu_refresh_plan(const MenuRefreshWords& w) {
    std::vector<MenuStep> p;
    if (w.menu_on == 0) return p;  // [BYTES seg2:0x171b-0x1720]
    const int m = w.play_mode != 0 ? 1 : 0;  // [BYTES seg2:0x1724-0x1732]
    const auto f = [&w](int v) { return menu_flag(v, w.player_game, w.screen_state); };
    const unsigned ships = f(w.all_ships);                         // [BYTES seg2:0x1737-0x1740]
    p.push_back(MenuStep{m + 1, kMenuAllItems, ships});           // [BYTES seg2:0x1743-0x177b]
    p.push_back(MenuStep{m + 3, 1, ships});                       // [BYTES seg2:0x177d-0x1796]
    p.push_back(MenuStep{m + 3, 2, ships});                       // [BYTES seg2:0x179b-0x17a3]
    p.push_back(MenuStep{m + 2, kMenuAllItems, f(w.defenders)});  // [BYTES seg2:0x17d4-0x1818]
    p.push_back(MenuStep{m + 3, 3, f(w.icons_left)});             // [BYTES seg2:0x181a-0x183c]
    const unsigned one = f(1);                                     // [BYTES seg2:0x1841-0x1848]
    p.push_back(MenuStep{0, 0, one});                              // [BYTES seg2:0x184b-0x185f]
    p.push_back(MenuStep{0, 3, one});                              // [BYTES seg2:0x1864-0x186c]
    if (w.player_game == 0) p.push_back(MenuStep{m, kMenuAllItems, one});  // [BYTES seg2:0x1871-0x18ae]
    return p;
}

unsigned defenders_menu_flag(const MenuRefreshWords& w) {
    return menu_flag(w.defenders, w.player_game, w.screen_state);
}

#ifdef _WIN32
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
#endif

}  // namespace is::hud
