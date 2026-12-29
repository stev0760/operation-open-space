// What the play mode turns in the program (docs/re/shell.md "The F12 toggle"): the calls the F12 key
// makes outside the World (world/play_mode.h PlayModeHost), the menu bar of the mode seg2:0x16a2 and
// the relayout of the screen seg2:0xba4. install_play_mode_hooks binds them.
#include <windows.h>

#include <exception>
#include <string>

#include "app/app.h"
#include "assets/asset_store.h"
#include "audio/audio.h"
#include "base/guard.h"
#include "dialogs/hooks.h"
#include "gfx/gfx_win32.h"
#include "hud/program_win32.h"
#include "shell/geometry.h"
#include "world/hooks.h"
#include "world/input.h"
#include "world/play_mode.h"
#include "world/play_mode_win32.h"
#include "world/world.h"

namespace is::app {

namespace {

class ProgramPlayMode final : public world::PlayModeHost {
public:
    bool confirm_command_mode() override { return dialogs::confirm_command_mode(); }
    void rebuild_command_line() override { world::program_command_line(); }
    void request_relayout() override { g.relayout = true; }  // DGROUP:0x1038
    void post_menu_reload() override { post(kMsgMenuReload); }
};

void f12_key() {
    ProgramPlayMode host;
    world::World& w = world::current();
    const int before = world::play_mode_int(w.play_mode);
    world::toggle_play_mode(w, host);
    log("F12 seg11:0x6d6c: PlayMode " + std::to_string(before) + " -> " +
        std::to_string(world::play_mode_int(w.play_mode)));
}

void black(const shell::Box& b) {
    PatBlt(gfx::surface_dc(*g.gfx), b.x, b.y, b.cx, b.cy, BLACKNESS);
}

}  // namespace

void reload_menu() {
    // The original first runs the menu refresh seg2:0x170e on the old menu, which it then destroys
    // [BYTES seg2:0x16c0-0x16cf]: that has no effect, so the new menu shows every item enabled, as
    // the resource has them, until the next refresh. The port leaves the call out [DESIGN].
    if (g.menu) {
        SetMenu(g.main, nullptr);  // out of the window, then DestroyMenu
        g.menu.reset();
    }
    const int id = world::computer_flies(world::current().play_mode) ? 102 : 101;  // [BYTES seg2:0x16d4-0x16ed]
    try {
        const auto t = g.store->menu_template(id);
        g.menu.reset(LoadMenuIndirectW(reinterpret_cast<const MENUTEMPLATEW*>(t.data())));
    } catch (const std::exception& x) {
        g.menu.reset();
        log(std::string("menu: ") + x.what());
    }
    if (g.keys.menu) SetMenu(g.main, g.menu.get());  // [BYTES seg2:0x16f5-0x1701]
    log("menu bar seg2:0x16a2: MENU " + std::to_string(id));
}

void use_play_area(const shell::PlayArea& area, const shell::Clip& clip) {
    g.area = area;
    g.clip = clip;
    g.sound->set_area(area.w, area.play_h);
    world::World& w = world::current();
    w.W = static_cast<std::int16_t>(area.w);
    w.H = static_cast<std::int16_t>(area.play_h);
    w.play_rect = world::rect16(clip.play.left, clip.play.top, clip.play.right, clip.play.bottom);
}

void relayout() {
    g.relayout = false;  // [BYTES seg2:0xbb2]
    if (!g.main || !g.gfx || g.gfx->surface().empty()) return;
    RECT rc{};
    GetClientRect(g.main, &rc);
    world::World& w = world::current();
    int x = 0, y = 0, size = 0;
    if (w.player >= 0 && w.player < w.pools.records(w.roles.ships)) {
        const world::ObjectRecord& o = w.ship_object(w.player);
        x = o.scr_x;
        y = o.scr_y;
        size = o.size;
    } else {  // reads 0 [DESIGN ADR 0016 decision 2]
        static base::LogOnce once;
        base::guard_todo(once, "the relayout's player outside the ship pool's records", "seg2:0xc08");
    }
    // Logical pixels: the client and the screen divided by the scale factor (ADR 0006).
    const shell::Relayout r = shell::relayout_plan(
        shell::play_area_from_client(logical(rc.right), logical(rc.bottom), logical(g.screen_cx), logical(g.screen_cy)),
        g.keys.border != 0, world::computer_flies(w.play_mode), x, y, size);
    use_play_area(r.area, r.clip);
    black(r.player_square);  // [BYTES seg2:0xc08-0xc33]
    if (hud::links().pin_player) hud::links().pin_player();    // seg7:0x11cc [BYTES seg2:0xc38]
    if (hud::links().draw_player) hud::links().draw_player();  // seg7:0x1208 [BYTES seg2:0xc3d]
    black(r.blackout);  // [BYTES seg2:0xc55-0xc86]
    // PostMessage(WM_PAINT) [BYTES seg2:0xc8b-0xc97]; Win32 asks for it through the update region
    // [DESIGN]. The repaint it brings reseeds rand() (rng.md "Seeds").
    InvalidateRect(g.main, nullptr, FALSE);
}

void relayout_if_due() {
    if (g.relayout) relayout();  // [BYTES seg7:0x793-0x79a]
}

void install_play_mode_hooks(App& app) {
    world::key_links(world::current()).toggle_play_mode = [] { f12_key(); };
    app.game.hooks().game_start = [](shell::GameState&) { reload_menu(); };
}

}  // namespace is::app
