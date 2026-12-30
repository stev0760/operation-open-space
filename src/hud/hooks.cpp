// The hook point of src/hud (install_hud_hooks, called by WinMain after the other modules'):
// the wave HUD on the surface (ADR 0013), the repaint of states 1 and 7 (seg11:0xafe), the HUD's
// part of the state-1 entry (seg11:0x0), the IS_INFO panels' paint after each wave frame, the
// scrollbar's relayout and seg11:0x2f0 at the end of the wave states. Win32 only: the host build
// compiles this file empty.
#ifdef _WIN32
#include "hud/hooks.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "app/app.h"
#include "app/ship_dir.h"
#include "assets/asset_store.h"
#include "briefing/debriefing.h"
#include "briefing/hooks.h"
#include "formats/ships.h"
#include "gfx/surface.h"
#include "hud/activity.h"
#include "hud/command_line.h"
#include "hud/defender_menu_win32.h"
#include "hud/design.h"
#include "hud/gdi_canvas.h"
#include "hud/hud.h"
#include "hud/hud_screen_win32.h"
#include "hud/icon_column_win32.h"
#include "hud/program_win32.h"
#include "hud/screens.h"
#include "hud/scrollbar_win32.h"
#include "hud/target.h"
#include "hud/visit_program_win32.h"
#include "hud/watch.h"
#include "hud/watch_windows_win32.h"
#include "hud/wave_win32.h"
#include "hud/weapons.h"
#include "settings/settings.h"
#include "shell/game_state.h"
#include "world/callin.h"
#include "world/cheats.h"
#include "world/commands.h"
#include "world/defenders.h"
#include "world/flight_hooks.h"
#include "world/hooks.h"
#include "world/input.h"
#include "world/player_tick.h"
#include "world/shift.h"
#include "world/target_shown.h"
#include "world/update.h"
#include "world/viruses.h"
#include "world/world.h"

namespace is::hud {

using app::g;

void refresh_player_design() {
    HudScreen& screen = hud_screen();
    screen.design = PlayerDesign{};
    if (!g.store) return;
    try {
        std::string name = "EAGLE";
        if (g.ini) name = g.ini->get_string(settings::kGameSection, "MainShip", "EAGLE", 20);
        const assets::Ships ships = g.store->ships(app::wave_ship_dir());
        const fmt::ShipRecord* shp = ships.find(name);
        if (!shp && !ships.ships.records.empty()) shp = &ships.ships.records.front();
        const fmt::BodyRecord* body = shp ? ships.body(*shp) : nullptr;
        if (!shp || !body) return;
        screen.design.found = true;
        screen.design.panels = design_panels(*shp, *body);
        screen.design.shp = *shp;
        screen.design.body = *body;
    } catch (const std::exception& x) {
        app::log_caught(std::string("hud: the player's design: ") + x.what());
    }
}

bool player_design_records(fmt::ShipRecord& shp, fmt::BodyRecord& body) {
    HudScreen& screen = hud_screen();
    if (!screen.design.found) return false;
    shp = screen.design.shp;
    body = screen.design.body;
    return true;
}

void set_fragment_images(std::function<gfx::ImagePtr(int k)> f) { hud_screen().fragment_images = std::move(f); }
gfx::ImagePtr fragment_image(int k) { return hud_screen().fragment_images ? hud_screen().fragment_images(k) : nullptr; }

// seg13:0x5f49's inputs for icon rec (hud/target.h CellInputs): pool-1 record 0's size and gap
// (far DGROUP:0x1dfc) [BYTES seg13:0x5f49-0x5f58], and per quarter the fragment index byte
// DGROUP:0x57c3 + 0x23·rec + i (cbw), pool-1 record k's `state` and its icon word DGROUP:0x6038 +
// 2k [BYTES seg13:0x5f94-0x5fb3]. The bytes and the icon words are the shatter's (links()).
void fill_fragment_inputs(int rec, CellInputs& in) {
    world::World& wd = world::current();
    if (wd.pools.records(1) > 0) {
        in.frag_size = wd.pools.rec(1, 0).size;
        in.frag_gap = wd.pools.rec(1, 0).gap;
    }
    for (int i = 0; i < 4; ++i) {
        CellInputs::Fragment& f = in.frags[i];
        f.index = links().fragment_index ? static_cast<std::int8_t>(links().fragment_index(rec, i)) : -1;
        f.state = f.index >= 0 && f.index < wd.pools.records(1) ? int{wd.pools.rec(1, f.index).state} : 1;
        f.parent = links().fragment_parent && f.index >= 0 ? links().fragment_parent(f.index) : -1;
    }
}

CellMotion cell_motion(const world::ObjectRecord& o) {
    const world::ViewState& view = world::flight_view();
    return CellMotion{o.vx, o.vy, world::flight_globals().shake_vx, view.shake_x, view.shake_y};
}

namespace {

// The HUD's part of the key switch seg11:0x6b64 (world::KeyActions, set_key_actions).
class HudKeyActions final : public world::KeyActions {
public:
    void target_code(bool ctrl, int code) override {
        if (Hud* h = hud()) h->info().target_code(ctrl, code);  // seg11:0x772e
    }
    void toggle_manual_target() override {
        if (Hud* h = hud()) h->info().toggle_manual();  // seg11:0x7138
    }
    void zoom_changed(std::int32_t zoom) override {
        if (links().zoom_changed) return links().zoom_changed(zoom);
        // seg11:0x723a-0x7247: SetScrollPos(600 - zoom), then the radar.
        set_scroll_pos(static_cast<std::int16_t>(600 - static_cast<std::int16_t>(zoom)));
        if (links().radar) links().radar();
    }
    // B, M and seg10:0x7e1c's repaint.
    void show_frame_rate() override {
        if (Hud* h = hud()) h->info().show_frame_rate();  // seg11:0x71d4
    }
    void show_messages() override {
        if (Hud* h = hud()) h->info().show_messages();  // seg11:0x71a9
    }
    void info_repaint() override {
        if (Hud* h = hud()) h->info().invalidate(kInfoTarget);  // PostMessage(DGROUP:0xa7c, WM_PAINT)
    }
};

// seg11:0x0's HUD part, once (while DGROUP:0x5042 = 0 in the original) [BYTES seg11:0xd].
void ensure_loaded() {
    HudScreen& screen = hud_screen();
    if (!screen.hud || screen.hud->is_loaded() || screen.load_failed || !g.gfx || g.gfx->surface().empty())
        return;
    std::string why;
    if (!screen.canvas->load(&why)) {
        screen.load_failed = true;
        app::log_caught("hud: the HUD bitmaps did not load: " + why);
        return;
    }
    screen.hud->loaded();
    app::log("hud: seg11:0x0 loaded METAL, 250, 240, 45, 260, DIGITAL, SYSTEMS");
}

}  // namespace

std::unique_ptr<world::KeyActions> make_key_actions() { return std::make_unique<HudKeyActions>(); }

HBRUSH metal_brush() { return hud_screen().canvas ? hud_screen().canvas->metal_brush() : nullptr; }

void pictures_tick() {
    HudScreen& screen = hud_screen();
    world::World& wd = world::current();
    if (screen.hud) {
        const int m = screen.host.info_mode();
        // DGROUP:0x6e18 + 0x1e·DGROUP:0xa76 is the pool word of mark (mode - 2) [BYTES
        // seg13:0x6800-0x6805]; outside modes 2 and 3 seg13:0x58dc returns at its own mode test.
        if ((m == kModeTarget || m == kModeMessage) && screen.hud->info().mark(m - 2).pool != wd.roles.ships)
            screen.hud->info().target_picture_now(0);  // seg13:0x58dc(0, 0)
    }
    icon_column_rows_tick();  // seg7:0x64ac(0, 0, -1)
}

namespace {

void info_mode_now(int mode) {
    world::current().info_mode = static_cast<std::int16_t>(mode);
    world::frame_globals().info_mode = static_cast<std::int16_t>(mode);
    if (hud_screen().hud) hud_screen().hud->info().switch_mode(mode);
}

// seg9:0x6a12's inputs from the program: DGROUP:0x91f8 is the briefing's wave counter, the
// player's words +0xd2 and +0xd0, the score dword DGROUP:0x1e58. DGROUP:0x95bc (a player game)
// is taken as set: state 4 follows a player's game [OPEN: the demo's path to state 4].
std::vector<briefing::GameOverLine> game_over_lines_now() {
    world::World& wd = world::current();
    int captured = 0, destroyed = 0;
    if (wd.player >= 0 && wd.player < world::kShipCount) {
        captured = wd.ship(wd.player).captured;
        destroyed = wd.ship(wd.player).destroyed;
    }
    return briefing::game_over_lines(g.area.w, g.area.h, briefing::wave(), captured, destroyed, wd.score,
                                     true, [](int id) { return lang_text(id); });
}

void close_hud() {
    HudScreen& screen = hud_screen();
    if (screen.scroll) screen.scroll->destroy();  // seg11:0x2fa-0x30a: DGROUP:0xa7a
    if (screen.hud) screen.hud->info().close();   // seg11:0x310-0x336: DGROUP:0xa7c, DGROUP:0xa7e
}

// ---- The HUD's calls of the computer pilots, the contact routines and the
// perspective shift (world/flight_hooks.h PilotLinks, world/shift.h ShiftLinks)
void bind_pilot_hud() {
    world::PilotLinks& pl = world::pilot_links();
    pl.set_target = [](int s, int p, int r) { hud_screen().host.set_target(s, p, r); };  // seg3:0xf4
    pl.visible = [](int p, int r) { return hud_screen().host.target_ok(p, r); };         // seg3:0x0
    pl.weapon_display = [] { weapon_picture_refresh(); };                                // seg11:0x2f8c
    pl.manual_target = [] {  // DGROUP:0xa62 = 1
        if (hud_screen().hud) hud_screen().hud->info().set_manual(true);
    };
    pl.info_paint = [] {  // PostMessage(DGROUP:0xa7c, WM_PAINT, 0, 0L)
        if (hud_screen().hud) hud_screen().hud->info().invalidate(kInfoTarget);
    };
    pl.mark0 = [](std::int16_t& pool, std::int16_t& rec) {  // DGROUP:0x6e54 / 0x6e52
        HudScreen& screen = hud_screen();
        if (!screen.hud) return;
        pool = static_cast<std::int16_t>(screen.hud->info().mark(0).pool);
        rec = static_cast<std::int16_t>(screen.hud->info().mark(0).rec);
    };
    // seg13:0x6890(i)'s left display: seg13:0x58dc(0, 2) when DGROUP:0x6e18 / 0x6e16 +
    // 0x1e·DGROUP:0xa76 is (ship pool, i); seg13:0x58dc returns outside modes 2 and 3 [BYTES
    // seg13:0x68da-0x68f6].
    pl.watch_ship = [](int i) {
        watch_ship(i);  // seg13:0x6890(i)'s IS_SMART and IS_WATCH parts (hud/watch.h)
        HudScreen& screen = hud_screen();
        if (!screen.hud) return;
        const int m = screen.host.info_mode();
        if (m != kModeTarget && m != kModeMessage) return;
        const Mark& k = screen.hud->info().mark(m - 2);
        if (k.pool == world::current().roles.ships && k.rec == i) screen.hud->info().target_picture_now(2);
    };
    // seg4:0x702e's text (world/pilot_orders.h): ENG_LANG strings, the pilot name DGROUP:0x380c
    // (INI ThePlayer, as AppMessageHost::pilot) and MASTER.SHP's name +0x0a, read from the ship
    // path as seg14:0x3eda loads it [BYTES seg4:0x713d seg4:0x71de seg4:0x722a-0x7262].
    pl.lang = [](int id) { return lang_text(id); };
    pl.pilot = [] { return hud_screen().message_host->pilot(); };
    pl.shp_name = [](int n) -> std::string {
        if (!g.store) return {};
        try {
            const assets::Ships ships = g.store->ships(world::program_ship_dir());
            if (n < 0 || n >= static_cast<int>(ships.ships.records.size())) return {};  // [DESIGN ADR 0016 decision 2]
            return ships.ships.records[static_cast<std::size_t>(n)].name;
        } catch (const std::exception& x) {
            app::log_caught(std::string("hud: a design's name: ") + x.what());
            return {};
        }
    };
    world::ShiftLinks& sh = world::shift_links(world::current());
    sh.message = [](int r, int p, int k, int c) { post_message(r, p, k, c); };  // seg3:0x6ec
    sh.next_target = [] { return hud_screen().host.next_target(); };                       // seg13:0x2206
    sh.set_target = [](int s, int p, int r) { hud_screen().host.set_target(s, p, r); };    // seg3:0xf4
    sh.lamps = [](int s, int) {  // seg11:0x3cc2(s, 1)
        if (hud_screen().hud) hud_screen().hud->lamp_repaint(s);
    };
    sh.weapon_slot = [] {  // seg11:0xae94 (hud/weapons.h wave_start_slot)
        world::World& wd = world::current();
        if (wd.player < 0 || wd.player >= world::kShipCount) return;
        world::ShipRecord& r = wd.ship(wd.player);
        r.weapon_slot = static_cast<std::int16_t>(wave_start_slot(r.weapon_slot, r.slots, wd.restored));
    };
    sh.weapon_picture = [] { weapon_picture_refresh(); };  // seg11:0x2f8c
    sh.info_mode = [](int m) { switch_info_mode(m); };     // DGROUP:0xa76 = m and WM_PAINT
    sh.todo = [](const std::string& what, const char* address) { app::log_todo(what, address); };
}

// ---- the steps of install_hud_hooks, in the order they run

// The watch windows (hud/watch.h) and the W key.
void bind_watch_windows() {
    // The 0x9b4 handler seg2:0x513 (Alt+R and seg13:0x65f2(0)'s post): IS_SMART.
    app::smart_watch() = app::WatchToggle{[] { return smart_exists(); }, [] { smart_create(); },
                                          [] { smart_destroy(); }};
    // seg11:0x7127: W with any modifier is seg13:0x563c(ctrl, alt).
    world::key_links(world::current()).watch = [](bool ctrl, bool alt) {
        const int r = watch_key(ctrl, alt);
        app::log(std::string("watch key seg13:0x563c(") + (ctrl ? "1" : "0") + ", " + (alt ? "1" : "0") + ") -> " +
                 std::to_string(r) + (watch_exists() ? ", the watch window exists" : ""));  // [DESIGN: a diagnostic]
    };
    world::PilotLinks& wl = world::pilot_links();
    wl.watch_tail = [] { watch_tail(); };          // seg13:0x50b0(0, 0)
    wl.smart_window = [] { return smart_exists(); };  // DGROUP:0x95fe != 0
    wl.all_ships_notice = [](int n) { all_ships_notice(n); };
    world::wave_links().watch_window = [] { return watch_exists(); };  // DGROUP:0x95fc != 0
}

// seg13:0x59e8's words (world/target_shown.h) for its three callers: the icon dissolve, the ship
// mover's body thrust and the virus mover.
void bind_target_shown() {
    world::set_target_shown_source(world::current(), [] {
        world::TargetShownWords s;
        s.icon_column = icon_column_exists();          // DGROUP:0x9458
        s.smart_window = smart_exists();               // DGROUP:0x95fe
        s.watch_window = watch_exists();               // DGROUP:0x95fc
        s.info_mode = world::frame_globals().info_mode;  // DGROUP:0xa76, the frame's copy
        s.ship_pool = world::current().roles.ships;                 // DGROUP:0x9324
        if (Hud* h = ::is::hud::hud())
            for (int k = 0; k < 3; ++k) {
                s.mark_pool[k] = static_cast<std::int16_t>(h->info().mark(k).pool);  // DGROUP:0x6e54 + 0x1e·k
                s.mark_rec[k] = static_cast<std::int16_t>(h->info().mark(k).rec);    // DGROUP:0x6e52 + 0x1e·k
            }
        return s;
    });
    world::virus_links(world::current()).shown = [](int pool, int rec) {  // seg12:0x5510
        return world::target_shown(world::current(), pool, rec);
    };
}

// The command line DGROUP:0x8630 (world/command_line.h): its text, the name an order notice puts in
// it, and its draw seg7:0x1f38 from the wave pass and from the repaint of states 1 and 7.
void bind_command_line() {
    // seg13:0x2f30's call of seg3:0x1d0a [BYTES seg13:0x2fb6].
    world::player_tick_links(world::current()).activity_text = command_line_activity;
    // seg3:0x33b4's call of seg3:0x1542(0, pool, rec, buf, 0) [BYTES seg3:0x33e9-0x3401].
    world::command_links(world::current()).object_name = [](int pool, int rec) {
        return object_name(world::current(), *watch_windows_state().activity_host, 0, pool, rec, 0);
    };
    const auto draw = [] {
        if (!hud_screen().canvas || !g.gfx || g.gfx->surface().empty()) return;
        draw_command_line(world::current(), *hud_screen().canvas, g.clip.text_line, lang_text);
    };
    world::small_mover_links(world::current()).draw_command_line = draw;     // [BYTES seg7:0x7fb]
    links().command_line_changed = [] { world::current().command_line_changed = 1; };  // [BYTES seg11:0x15ea]
    links().draw_command_line = draw;                                        // [BYTES seg11:0x15f0]
}

// seg2:0x170e on the window's menu DGROUP:0x90fa (hud/defender_menu.h).
void bind_menu_refresh() {
    world::wave_links().menu_refresh = [] {
        world::World& wd = world::current();
        MenuRefreshWords m;
        m.menu_on = g.keys.menu;                            // DGROUP:0x90f6
        m.play_mode = wd.play_mode;                         // DGROUP:0x9134
        m.all_ships = smart_rows_count();                   // DGROUP:0x95fa
        m.icons_left = wd.icons_b;                          // DGROUP:0x91fc
        m.player_game = wd.player_game;                     // DGROUP:0x95bc
        m.screen_state = static_cast<int>(g.game.state());  // DGROUP:0x90f4
        m.defenders = player_defender_count(wd.pools.in_use(2), wd.player, [](int k) {
            const world::Defender& e = world::defender_table(world::current()).at(k);
            return DefenderOwner{e.owner_pool, e.owner_rec};
        });
        apply_menu_plan(g.menu.get(), menu_refresh_plan(m));
    };
}

// The other modules' calls on the watch windows and the panels, and the cheat words the HUD reads.
void bind_late_links() {
    world::wave_end_links().watch_windows = [](int m) { return watch_windows(m); };  // seg13:0x65f2(m)
    // seg3:0x1d0a's demo give-up calls seg4:0x78(s) [BYTES seg3:0x2223-0x2226];
    // the design byte +0x44 (body byte +9 bit 0x20) has no home in the port's design words, so
    // design_flags44 stays unbound and reads 0 [OPEN: English articles do not depend on it].
    watch_windows_state().links.think = [](int s) { world::program_think(s); };
    // The score panel's colours: DGROUP:0x951c (the cheat word) and DGROUP:0x104c (god mode),
    // and the cheat keys' score redraw DGROUP:0x5018 = 0xffffffff [BYTES seg11:0x535 seg11:0x53c
    // seg11:0x6f1a].
    links().score_alt = [] { return world::cheat_state(world::current()).cheat_mode != 0; };
    links().god_mode = [] { return world::collide_globals().god_mode != 0; };
    // The call-in's seg11:0x238e(DGROUP:0xa7c, 0): the left display painted now [BYTES
    // seg13:0xb440-0xb44b].
    world::callin_links(world::current()).info_paint_now = [] {
        if (hud_screen().hud) hud_screen().hud->info().paint(kInfoTarget);
    };
    world::cheat_links(world::current()).score_redraw = [] {
        if (Hud* h = ::is::hud::hud()) h->panels().state().score_shown = 0xffffffffu;
    };
    // The palette message's InvalidateRect(main, NULL, TRUE) reaches the IS_INFO children too
    // (src/app/wndproc.cpp palette_message): both panels are due and paint after the next frame.
    app::children_invalidated() = [] {
        HudScreen& screen = hud_screen();
        if (!screen.hud) return;
        screen.hud->info().invalidate(kInfoTarget);
        screen.hud->info().invalidate(kInfoWeapon);
    };
}

// States 1 and 7: the repaint, the entry's loads, the panels after each frame, the weapon keys and
// the scrollbar at a new play area. Each hook keeps the one that was there before.
void hook_wave_states(shell::GameState::Hooks& h) {
    // seg11:0xafe for states 1 and 7 (shell::GameState::repaint runs entry 1 for both): the HUD
    // and then the state dispatch; the IS_INFO panels paint after it, as the new child windows'
    // first WM_PAINT did [DESIGN ADR 0013 decision 4].
    h.repaint[shell::kWave] = [](shell::GameState&) {
        ensure_loaded();
        hud_screen().hud->repaint();
        hud_screen().hud->info().flush();
    };
    // The state-1 entry (seg10:0x0, whose seg10:0x112 runs seg11:0x0 once) [BYTES seg10:0x112].
    auto prev_enter = h.enter[shell::kWave];
    h.enter[shell::kWave] = [prev_enter](shell::GameState& s) {
        if (prev_enter) prev_enter(s);
        // seg11:0x0 loads while its bitmap DGROUP:0x5042 is 0, so a load that failed is tried
        // again at the next entry; the repaints between two entries do not try [DESIGN].
        hud_screen().load_failed = false;
        ensure_loaded();
        load_wave_resources();  // the rock images and the radar
    };
    // After each wave frame: the IS_INFO panels a PostMessage(WM_PAINT) marked (ADR 0013
    // decision 4).
    auto prev_frame = h.frame[shell::kWave];
    h.frame[shell::kWave] = [prev_frame](shell::GameState& s) {
        if (prev_frame) prev_frame(s);
        if (s.state() == shell::kWave) weapon_line_watch();  // the launch's WM_PAINT
        if (s.state() == shell::kWave || s.state() == shell::kHelp) hud_screen().hud->info().flush();
    };
    // The weapon keys ahead of the flight role's router.
    auto prev_route = h.route_input;
    h.route_input = [prev_route](shell::GameState& s, const shell::Input& in) {
        if (weapon_keys(s, in)) return;
        if (prev_route) prev_route(s, in);
    };
    // The play area changed (seg2:0x1ac8): the scrollbar follows the scale factor [DESIGN].
    auto prev_area = h.play_area;
    h.play_area = [prev_area](shell::GameState& s) {
        if (prev_area) prev_area(s);
        if (hud_screen().scroll) hud_screen().scroll->relayout();
    };
}

// seg11:0x2f0 at the wave teardown (seg10:0x259) and at the entries of the states that leave the wave
// (shell.md "Closing the HUD"); state 7 keeps the HUD.
void hook_wave_leave(shell::GameState::Hooks& h) {
    auto prev_teardown = h.teardown;
    h.teardown = [prev_teardown](shell::GameState& s) {
        if (prev_teardown) prev_teardown(s);
        close_hud();
    };
    for (int st = 0; st < shell::kStateCount; ++st) {
        if (st == shell::kWave || st == shell::kHelp) continue;
        auto prev = h.enter[static_cast<std::size_t>(st)];
        h.enter[static_cast<std::size_t>(st)] = [prev](shell::GameState& s) {
            close_hud();
            if (prev) prev(s);
        };
    }
}

// The icon column at the entries of states 5, 4 and 0, and the GAME OVER screen.
void hook_screens_after_the_wave(shell::GameState::Hooks& h) {
    // State 5's entry seg6:0x5d58 calls seg13:0x65f2(1) and seg11:0x2f0 [BYTES seg6:0x5d9e
    // seg6:0x5da4]: the IS_ICON column goes with the HUD.
    auto prev_scores = h.enter[shell::kHighScores];
    h.enter[shell::kHighScores] = [prev_scores](shell::GameState& s) {
        if (icon_column_exists()) icon_column_destroy();
        if (prev_scores) prev_scores(s);
    };
    // State 4, GAME OVER: seg9:0xd6c's blackout and seg9:0x6a12 at the entry
    // (GameState::enter_game_over runs the hook only with no request pending, so the blackout of
    // a call with DGROUP:0x13de = 1 is not drawn [OPEN]), and seg11:0xafe's case 4, seg9:0x6a12
    // alone [BYTES seg9:0xdcc-0xde9 seg11:0x16af].
    auto prev_over = h.enter[shell::kGameOver];
    h.enter[shell::kGameOver] = [prev_over](shell::GameState& s) {
        // The column is not closed by the bytes read so far on this path (seg9:0xd6c; the state
        // teardown seg10:0x1fe is unread, shell.md "Exit"); the port closes it with the wave
        // [OPEN seg10:0x1fe] [DESIGN].
        if (icon_column_exists()) icon_column_destroy();
        if (prev_over) prev_over(s);
        if (!hud_screen().canvas || !g.gfx || g.gfx->surface().empty()) return;
        game_over_entry(*hud_screen().canvas, g.area.w, g.area.h, s.change_pending(), game_over_lines_now());
        // The original draws on the screen; the port's surface is presented here, because state 4
        // has no frame and the entry by Escape on the champions table makes no state change that
        // would present it: the table stayed on the screen under the drawn GAME OVER
        // [ORACLE gameover-0001] [DESIGN ADR 0007 decision 3].
        app::present_frame();
        app::log("hud: seg9:0xd6c GAME OVER drawn");
    };
    // The abort (0x991, request 0) and the demo's end return to state 0 with the column still
    // up; the same rule as above [OPEN seg10:0x1fe] [DESIGN].
    auto prev_intro = h.enter[shell::kIntro];
    h.enter[shell::kIntro] = [prev_intro](shell::GameState& s) {
        if (icon_column_exists()) icon_column_destroy();
        if (prev_intro) prev_intro(s);
    };
    auto prev_over_paint = h.repaint[shell::kGameOver];
    h.repaint[shell::kGameOver] = [prev_over_paint](shell::GameState& s) {
        if (prev_over_paint) prev_over_paint(s);
        if (!hud_screen().canvas || !g.gfx || g.gfx->surface().empty()) return;
        draw_game_over(*hud_screen().canvas, game_over_lines_now());
    };
}

}  // namespace

}  // namespace is::hud

namespace is::app {

void install_hud_hooks(App& app) {
    using namespace is::hud;
    HudScreen& screen = hud_screen();
    screen.canvas = std::make_unique<GdiCanvas>(*app.gfx, [] { return g.font.get(); });
    // The position 600 - zoom comes from the radar (links().scroll_pos); 600 - 120 before it
    // is linked [BYTES DGROUP:0xa6c].
    screen.scroll = std::make_unique<ScrollBar>(
        [] { return links().scroll_pos ? links().scroll_pos() : 600 - 120; },
        [] { return g.main; }, [] { return g.gfx ? g.gfx->factor() : 1; },
        [] { app::child_moved(); });
    screen.hud = std::make_unique<Hud>(*screen.canvas, screen.host, screen.scroll.get());
    bind_program(
        screen.hud.get(), [](int pos) { hud_screen().scroll->set_pos(pos); }, [] { close_hud(); });

    bind_messages(post_message_now, info_mode_now);  // seg3:0x6ec, seg7:0x119c
    world::set_key_actions(screen.key_actions.get());
    // The 0x9aa handler seg2:0x4f0 (Alt+I and the wave-start post): the IS_ICON column.
    app::icon_watch() = app::WatchToggle{[] { return icon_column_exists(); }, [] { icon_column_create(); },
                                         [] { icon_column_destroy(); }};
    install_wave(app);  // the wave's integration, src/hud/wave_win32.cpp
    bind_pilot_hud();    // the computer ships' HUD calls
    install_visit(app);  // state 6, the ambulance visit
    bind_watch_windows();
    bind_target_shown();
    bind_command_line();
    bind_menu_refresh();
    bind_late_links();
    auto& h = app.game.hooks();
    hook_wave_states(h);  // after install_wave and install_visit: its route_input runs before theirs
    hook_wave_leave(h);
    hook_screens_after_the_wave(h);
}

}  // namespace is::app
#endif
