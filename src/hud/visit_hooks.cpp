// State 6, the ambulance visit, in the program: its hosts, the desk machine
// of its launch, and install_visit, which install_hud_hooks calls. The visit's logic is
// src/world/visit.h, its screen visit_win32.h. Win32 only: the host build compiles this file empty.
#ifdef _WIN32
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>

#include "app/app.h"
#include "app/game_ini.h"
#include "app/sound.h"
#include "app/todo_once.h"
#include "assets/asset_store.h"
#include "base/arith16.h"
#include "base/clock.h"
#include "base/input_state.h"
#include "desk/desk.h"
#include "desk/gdi_desk.h"
#include "desk/hooks.h"
#include "desk/scene_gdi.h"
#include "dialogs/ambulance_options_win32.h"
#include "formats/ships.h"
#include "gfx/gfx.h"
#include "gfx/launch_ship.h"
#include "gfx/ship_flame.h"
#include "hall/hooks.h"
#include "hud/gdi_canvas.h"
#include "hud/hud.h"
#include "hud/hud_screen_win32.h"
#include "hud/program_win32.h"
#include "hud/visit_program_win32.h"
#include "hud/visit_win32.h"
#include "hud/watch.h"
#include "hud/wave_drawing_win32.h"
#include "hud/wave_win32.h"
#include "settings/settings.h"
#include "shell/game_state.h"
#include "shell/rng.h"
#include "shell/window_keys.h"
#include "world/ambulance.h"
#include "world/design_words.h"
#include "world/flight_hooks.h"
#include "world/hooks.h"
#include "world/missile.h"
#include "world/player_sheet.h"
#include "world/purchases.h"
#include "world/record_checks.h"
#include "world/roster.h"
#include "world/ship_entry.h"
#include "world/visit.h"
#include "world/world.h"

namespace is::hud {

using app::g;

namespace {

using app::now_tick;
using shell::Tick;

void visit_todo(const std::string& what, const char* address) {
    static app::TodoOncePerText once;
    once(what, address);
}

// The busy-waits of the visit: a GetCurrentTime loop without pumping, as the original's
// [BYTES seg16:0x123b-0x1258]; the screen is shown before the wait [DESIGN: the port's surface
// reaches the window only when presented].
void busy_ms(int ms) {
    app::present_frame();
    hold_since(*g.doors.clock, now_tick(), static_cast<Tick>(ms), Rest::kSleep, 1);
}

// seg16:0x3784's calls out on the program (world/purchases.h).
class ProgramPurchaseHost final : public world::WorldPurchaseHost {
public:
    ProgramPurchaseHost() : WorldPurchaseHost(world::current()) {
        todo_log = visit_todo;
        on_design_mass = [](int d) { return world::design_mass(d); };
        on_game_state = [] { return g.game.state(); };
        on_ini_main_ship = [] { return app::ini_main_ship(); };
        // The design name DGROUP:0x9742 + 0xad·n, design +0x70 (World::design_names, which
        // seg14:0x1b84 fills); INI MainShip before any placement.
        on_design_name = [](int n) {
            const world::World& wd = world::current();
            if (n >= 0 && n < world::kShipCount && !wd.design_names[static_cast<std::size_t>(n)].empty())
                return wd.design_names[static_cast<std::size_t>(n)];
            return g.ini ? g.ini->get_string(settings::kGameSection, "MainShip", "EAGLE", 20) : std::string();
        };
        // seg16:0x3468(i, 3)'s seg14:0x11a8 and DGROUP:0x3a38 + 2i on the program's sheet side
        // (world/player_sheet.h).
        // Inside seg14:0x0's loop the RosterHost's purchases() builds the sheet right after the
        // pass (ship_entry.h ship_sheet_build). The pass gets what seg14:0x11a8 leaves the ship with,
        // two whole wings, because it reads them next: for the roster record and for the guns [BYTES
        // seg14:0x13eb seg14:0x13ef seg16:0x366c-0x3692].
        on_build_sheet = [](int ship) {
            world::World& wd = world::current();
            if (!roster_building()) return world::build_sheet_program(wd, ship);
            if (ship < 0 || ship >= world::kShipCount) {  // [DESIGN ADR 0016 decision 2]
                static base::LogOnce once;
                base::guard_todo(once, "the wings of a ship outside the eight", "seg14:0x13eb");
                return;
            }
            wd.ship(ship).wing0 = 1;
            wd.ship(ship).wing1 = 1;
        };
        on_sheet_dc = [](int ship) { return world::sheet_dc_program(world::current(), ship); };
        // A new body (world/new_body.h): the ship files of seg14:0x3eda, the lock-out's clock, the preloads
        // and the flame's headings; then the design words the panels and the rescale keep of it.
        on_load_ships = [] {
            std::unique_ptr<assets::Ships> ships;
            try {
                if (g.store) ships = std::make_unique<assets::Ships>(g.store->ships(world::program_ship_dir()));
            } catch (const std::exception& x) {
                app::log_caught(std::string("visit: the ship files (seg14:0x3eda): ") + x.what());
            }
            return ships;
        };
        on_now = [] { return static_cast<std::uint32_t>(now_tick()); };
        on_preload_sound = [](int id) { is::sound::play_at(id, 0, 0, 5); };  // seg10:0x754a(id, 0, 0, 5)
        on_flame_headings = flame_headings_now;
        on_body_changed = [](int ship) { ship_body_changed(ship); };
        // PostMessage(DGROUP:0xa7e / 0xa7c, WM_PAINT): the IS_INFO panels due (ADR 0013 decision 4).
        on_post_info_paint = [] {
            if (Hud* h = hud()) {
                h->info().invalidate(kInfoTarget);
                h->info().invalidate(kInfoWeapon);
            }
        };
    }
};

world::WorldPurchaseHost& purchase_host() { return *visit_program().purchase_host; }

// seg16:0x2144's status data: the player's systems and fuel gauge, the design's lamp rows and
// the shield and cloak bytes.
VisitStatus visit_status() {
    VisitStatus st;
    world::World& w = world::current();
    world::ShipRecord& P = w.ship(w.player);
    for (int k = 0; k < 4; ++k) st.value[k] = world::system_word(P, k);
    const std::int16_t tank = purchase_host().design_word(P.design_index, world::desw::kTank);
    st.value[4] = tank != 0 ? world::div32(static_cast<std::int32_t>(P.fuel) * 100, tank) : 0;  // seg5:0x110
    for (int k = 0; k < 4; ++k) st.row[k] = purchase_host().design_word(P.design_index, world::desw::kLampRow + 2 * k);
    st.shield = P.has_shield != 0;
    st.cloak = P.has_cloak != 0;
    return st;
}

// The desk machine's calls in state 6 (src/desk/desk.h Host), for the visit's launch at phases
// 61 and 63.
class VisitDeskHost final : public desk::Host {
public:
    desk::Tick now() override { return now_tick(); }  // GetCurrentTime
    void sound(int id) override { is::sound::play(id); }  // seg10:0x744c
    void sound_at(int id, int x, int y, int mode) override { is::sound::play_at(id, x, y, mode); }  // seg10:0x754a
    void music(int code) override { is::sound::music(code, 1); }  // seg10:0x7480
    // seg10:0x740c is ISPACE.DLL ordinal 7 command 9 (the WaveMix pump) while the game's task
    // owns the active window, not a message pump (verified claim 22) [BYTES seg10:0x7419-0x7441];
    // the port shows the surface and lets the time pass without dispatching [DESIGN].
    void pump() override { app::present_frame(); }
    void pump_until(desk::Tick t) override { app::present_until(t); }
    void busy_until(desk::Tick t) override { app::present_until(t); }
    std::string lang(int id) override { return hud::lang_text(id); }
    std::string lang_text(int, int) override { return {}; }  // the desk monitor's only (state 0)
    // seg15:0x2a08's GetPrivateProfileString into 20 bytes [BYTES seg15:0x2a39-0x2a50].
    std::string ini(const char* key, const char* def) override {
        return app::ini_string(key, def, 20);
    }
    int ini_int(const char* key, int def) override {
        return app::ini_int(key, def);
    }
    desk::Clock clock() override { return {}; }  // the desk monitor's only (state 0)
    int rand() override { return g.rng.rand(); }
    int calibrate_value() override { return shell::kCalibrate; }  // ADR 0001 decision 9
    desk::Conditions conditions() override { return {}; }      // the scene's only (state 0)
    desk::Render render(int, int W, int H) override {          // the scene's only (state 0)
        desk::Render r;
        r.proj.W = W;
        r.proj.H = H;
        return r;
    }
    void todo(const std::string& what, const char* address) override { visit_todo(what, address); }
};

// The design words of the ship on the pad: those of the design of the ship the player flies
// (world/ship_entry.h pad_ship_design), so a teammate's after a perspective shift [BYTES
// seg15:0x20ec-0x20f8 seg15:0x2137-0x2165]. A design the fill has not registered is the set-up's
// own player ship (world/hooks.cpp ship_setup_player), whose records are INI MainShip's, the ones
// the HUD keeps [DESIGN].
std::optional<world::PadShipDesign> pad_design(const world::World& w) {
    if (std::optional<world::PadShipDesign> d = world::pad_ship_design(w)) return d;
    fmt::ShipRecord shp;
    fmt::BodyRecord body;
    if (!player_design_records(shp, body)) return std::nullopt;
    world::PadShipDesign d;
    d.graphic_id = body.bitmap_id;
    d.file = body.bitmap_file;
    d.colour_a = shp.byte_07;
    d.colour_b = shp.byte_08;
    d.flame = world::flame_design(shp.flags, body.flags, body.byte_19);
    d.flame_y = body.byte_19;
    d.band = body.byte_1a;
    return d;
}

// seg15:0x20ca's inputs for the player's ship (gfx/launch_ship.h VisitShipArt): the design words
// of the player's ship (pad_design: +0x36 = BOD +0x21, bytes +0x18 / +0x1a = SHP +0x07 / +0x08,
// the words +0x44 and +0x48 of world/player_sheet.h flame_design, and +0x28 =
// World::design_ratings special), the ship bytes +0xac, +0xad and +0xe4, the roster bytes +0x7a
// and +0x7b as phase 0 reads them, DGROUP:0x9e5b and `Detail` DGROUP:0x9208 [BYTES
// seg15:0x20d9-0x2134]. An empty art (no body) leaves the pad without a ship [DESIGN].
gfx::VisitShipArt visit_ship_look() {
    gfx::VisitShipArt v;
    world::World& w = world::current();
    const std::optional<world::PadShipDesign> design =
        g.store && world::ship_ok(w.player) ? pad_design(w) : std::nullopt;
    if (!design) {
        visit_todo("the pad ship: no design records for the player", "seg15:0x20ca");
        return v;
    }
    if (design->graphic_id == fmt::kBodyBitmapFromFile) {
        visit_todo("the pad ship of a body graphic in a .DIB file (M8)", "seg15:0x20ca");
        return v;
    }
    try {
        v.body = g.store->sprite(static_cast<std::uint16_t>(design->graphic_id));
        v.flame = g.store->sprite(gfx::kFlameGraphic);
    } catch (const std::exception& x) {
        app::log_caught_once(std::string("the pad ship (seg15:0x20ca): ") + x.what());
        return gfx::VisitShipArt{};
    }
    const world::ShipRecord& S = w.ship(w.player);
    v.id = design->graphic_id;
    v.a = design->colour_a;
    v.b = design->colour_b;
    v.flame_row = design->flame.type;
    v.behind = design->flame.behind ? 1 : 0;
    v.ability = S.design_index >= 0 && S.design_index < world::kShipCount
                    ? int{w.design_ratings[static_cast<std::size_t>(S.design_index)].special}
                    : -1;
    v.left_wing = S.wing0 != 0;
    v.right_wing = S.wing1 != 0;
    v.flame_on = S.has_flame != 0;
    v.size = static_cast<std::int8_t>(purchase_host().roster_byte(S.roster_index, world::rosw::kSize));
    v.gap = static_cast<std::int8_t>(purchase_host().roster_byte(S.roster_index, world::rosw::kGap));
    // seg15:0x20ca reads BOD +0x19 / +0x1a of the roster's SHP (roster +0x00 -> SHP +0x21 -> BOD)
    // [BYTES seg15:0x22d1 seg15:0x2c66-0x2c85]; the design holds the same body's bytes, since
    // seg14:0x1b84 fills it from the roster's SHP at the placement and for a new body
    // (roster_build.h design_fill, new_body.h).
    v.fy = design->flame_y;
    v.band = design->band;
    v.dead = world::shop(w).alive == 0;
    v.detail = w.detail;
    return v;
}

// The visit's calls on the program (world/visit.h VisitHost).
class ProgramVisitHost final : public world::VisitHost {
public:
    std::uint32_t now() override { return g.game.now(); }
    std::uint32_t current_time() override { return now_tick(); }
    void entry_step() override {  // seg7:0x158e
        world::run_entry_step(world::current());
    }
    void busy_wait(int ms) override { busy_ms(ms); }
    void pump_wait(int ms) override { busy_ms(ms); }  // seg10:0x740c's pump [OPEN: the port presents only]
    void sound(int id) override { is::sound::play(id); }
    void sound_at(int id, int a, int b, int mode) override { is::sound::play_at(id, a, b, mode); }
    std::string lang(int id) override { return lang_text(id); }
    // %D's seg3:0x1542(0, 14, ship, buf, 1): the name of the served ship's design behind its
    // article, "THE " [BYTES seg16:0xf37-0xf48 seg3:0x1582-0x159c] (hud/activity.h object_name).
    std::string ship_name(int ship) override { return program_object_name(0, world::kPoolShips, ship, 1); }
    std::string pilot() override { return app::ini_pilot(); }
    bool ctrl_held() override { return app::ctrl_held(); }
    // DGROUP:0x8f70, INI `QuickIntro` (formats.md), not bound here: its default, 0.
    int quick_intro() override { return 0; }
    // DGROUP:0x8ffc: the program's one Calibrate, so every Calibrate branch of the visit is the
    // fast machine's (ADR 0001 decision 9) [DESIGN].
    int calibrate() override { return shell::kCalibrate; }
    int depth() override { return g.depth; }
    int client_height() override { return g.area.h; }  // DGROUP:0x10
    bool limited() override { return g.edition.edition == 0; }
    void options_dialog() override;
    void body_chooser() override { visit_todo("the New Ship Body chooser of a dead ship (M8)", "seg10:0x82a2"); }
    void enter_calls() override {
        close();  // seg11:0x2f0
        visit_todo("the image-slot DCs freed and remade", "seg10:0xa856");
        // The head of the landing seg15:0x302e, before its sound: the watch windows hidden until
        // phase 63 shows them again (seg13:0x65f2(2) at seg16:0x1df6), and the wave's music off
        // in every state but 9 [BYTES seg15:0x3045-0x305d].
        ::is::hud::watch_windows(3);  // seg13:0x65f2(3)
        is::sound::music(-2, 1);      // seg10:0x7480(-2, 1)
    }
    void palette_back() override {
        if (g.gfx) {
            g.gfx->palette_restore(0);    // seg10:0x6dd4(0)
            g.gfx->palette_scheme(8, 0);  // seg10:0x6e76(8, 0)
        }
    }
    // Phase 61's seg15:0xcb0 and phase 63's seg15:0x10be: the desk machine in state 6 [BYTES
    // seg16:0x1b77 seg16:0x1b7f].
    void launch_enter(const world::VisitLayout& l, int end_y) override {
        visit_program().desk.enter_visit(now_tick(), l.W, l.H, l.pad_w, l.pad_c, end_y);
    }
    bool launch_frame() override { return visit_program().desk.frame(g.game.now()); }
    void recreate_dcs() override {}
    void seg18_7b2() override { visit_todo("seg18:0x7b2 after the visit", "seg16:0x1c3b"); }
    void to_screen(std::int16_t x, std::int16_t y, std::int16_t& sx, std::int16_t& sy) override {
        (void)x, (void)y;
        sx = sy = -1000;  // seg8:0x29ea: the next frame's view places the ship [OPEN]
    }
    void watch_windows(int m) override { ::is::hud::watch_windows(m); }  // seg13:0x65f2(m)
    void cursor_home() override { g.doors.input->move_pointer(g.start_cursor.x, g.area.h); }
    void music_back() override { is::sound::music(1, 1); }  // [OPEN: DGROUP:0x9220 = 2 gives 2]
    void message(int ship, int code) override { post_message(ship, 7, 0, code); }
    void repaint_wave() override { g.game.repaint(); }
    void set_state(int s) override { g.game.set(s); }
    void demon_end() override { visit_todo("the Inner Demon ending (M6)", "seg16:0x7210"); }
    void demon_click() override { visit_todo("the Inner Demon subgame (M6)", "seg16:0x638a"); }
    // The original hands over DGROUP:0x9532, which is 0 while no dialog of the visit is open: a box without
    // an owner, whose end activates the main window again all the same. The port's stands on that window
    // [BYTES seg16:0x6419-0x6423 seg16:0x140a seg16:0x5d98] [DESIGN].
    void limited_edition_box() override { app::message_box_ids(g.main, 2322, -1); }
    int rand() override { return g.rng.rand(); }
    void todo(const std::string& what, const char* address) override { visit_todo(what, address); }
};

world::VisitCtx visit_ctx() {
    world::World& w = world::current();
    world::VisitCtx c(w, world::shop(w), world::visit_state(w), *visit_program().host, *visit_program().screen,
                      purchase_host(), world::missile_state(w).words);
    c.player_game = w.player_game != 0;
    c.restored = w.restored;
    c.plus = static_cast<std::int16_t>(g.edition.plus);
    return c;
}

// DialogBox(0xc2): the Options dialog through the slot src/dialogs fills.
void ProgramVisitHost::options_dialog() {
    auto& run = visit_program().options_dialog;
    if (!run) {
        visit_todo("the Ambulance Options dialog (the dialogs library's slot is empty)", "seg16:0x133f");
        return;
    }
    world::World& w = world::current();
    dialogs::ShopEnv e(w, world::shop(w), purchase_host(), world::missile_state(w).words);
    e.player_game = w.player_game != 0;
    e.edition = static_cast<std::int16_t>(g.edition.edition);
    e.plus = static_cast<std::int16_t>(g.edition.plus);
    e.served = w.served_ship;
    e.lang = lang_text;
    e.body_chooser = [] { visit_todo("the New Ship Body chooser (M8; the Limited edition keeps TRANSFORMER)", "seg10:0x82a2"); };
    e.write_main_ship = [](const std::string& name) {
        if (!g.ini) return;
        g.ini->set(settings::kGameSection, "MainShip", name);
        app::save_ini();
    };
    // A loop on the milliseconds since boot without a pause between the readings [DESIGN].
    e.busy_wait = [](int ms) {
        Clock& c = *g.doors.clock;
        const std::uint32_t start = c.since_boot();
        const std::uint32_t length = static_cast<std::uint32_t>(ms);
        for (std::uint32_t t = c.since_boot(); t - start < length; t = c.since_boot())
            c.rest(Rest::kSpin, length - (t - start));
    };
    dialogs::AmbulanceEnv a;
    a.env.instance = g.instance;
    a.env.owner = g.main;  // DGROUP:0x16
    a.env.store = g.store.get();
    a.env.lang = lang_text;
    a.env.sound = [](int id) { is::sound::play(id); };
    a.env.todo = visit_todo;
    a.env.caught = app::caught_exception;
    a.env.dialogs = g.doors.dialogs;
    a.env.screen_cx = GetSystemMetrics(SM_CXSCREEN);
    a.env.screen_cy = GetSystemMetrics(SM_CYSCREEN);
    a.shop = &e;
    a.font = g.font.get();  // DGROUP:0x90fe
    app::present_frame();
    run(a);
}

}  // namespace

std::unique_ptr<world::VisitHost> make_visit_host() { return std::make_unique<ProgramVisitHost>(); }
std::unique_ptr<desk::Host> make_visit_desk_host() { return std::make_unique<VisitDeskHost>(); }

desk::GdiDesk make_visit_desk_canvas() {
    return desk::GdiDesk([] { return g.gfx.get(); }, visit_todo, [](const std::string& n) { return g.desk->ships ? g.desk->ships(n) : std::optional<desk::ShipArt>{}; });
}

// State 6's hooks: the frame (seg7:0x18f's seg16:0xcfe(0), one per scheduler frame at every
// phase), the repaint (seg11:0xafe case 6: seg16:0xcfe(1)), the input
// (seg11:0x785e: WM_KEYUP VK_ESCAPE with DGROUP:0x93a6 = 0 reaches seg16:0x638a(0, 0, 0, 1), and
// any message with DGROUP:0x952c set seg16:0x614c) and the slots of world/visit.h [BYTES
// seg7:0x18f seg11:0x16b6 seg11:0x787c seg11:0x788b seg11:0x789a-0x78a9].
void install_visit(app::App& app) {
    VisitProgram& visit = visit_program();
    visit.purchase_host = std::make_unique<ProgramPurchaseHost>();
    visit.screen = std::make_unique<VisitGdi>([] { return g.gfx.get(); }, [] { return hud_screen().canvas.get(); },
                                              visit_status, [] {
                                                  const world::World& w = world::current();
                                                  return world::slot_image(w, world::kShipImageSlotBase + w.player); });
    visit.screen->lang = lang_text;
    visit.screen->limited = [] { return g.edition.edition == 0; };
    // seg10:0x9526 for the landing scene (ISPACE.DLL ordinal 32, src/desk/scene_gdi.h).
    visit.screen->scene = [](int id, int W, int H) -> desk::Render {
        try {
            if (g.store) return desk::render_scene(*g.store, id, W, H, g.screen_cx, g.screen_cy, lang_text);
        } catch (const std::exception& x) {
            app::log_caught("visit: #6600 " + std::to_string(id) + " (ISPACE.DLL seg8:0x5b76): " + x.what());
        }
        desk::Render r;
        r.proj.W = W;
        r.proj.H = H;
        return r;
    };
    visit.screen->todo = visit_todo;
    // seg15:0x20ca's player ship, seg15:0x2a08's INI MainShip for a new body (20 bytes [BYTES
    // seg15:0x2a39-0x2a50]) and the play height DGROUP:0x90ec of seg15:0x482e.
    visit.screen->ship_look = visit_ship_look;
    // The Hall of Justice's jet is seg15:0x20ca's player ship too (hall/hooks.h).
    g.hall->ship_look = visit_ship_look;
    visit.screen->main_ship_art = []() -> std::optional<gfx::LaunchShipArt> {
        const std::string n = app::ini_main_ship();
        return g.desk->ships ? g.desk->ships(n) : std::optional<gfx::LaunchShipArt>{};
    };
    visit.screen->play_height = [] { return g.area.play_h; };
    // DGROUP:0x953f != 0 with DGROUP:0x9563 = 0: seg15:0x2a08 branch B's common part at the launch
    // [BYTES seg15:0x2ca3-0x2cbe].
    visit.screen->wing_repair = [] {
        const world::Shop& s = world::shop(world::current());
        return s.wing != 0 && s.new_body == 0;
    };
    // The pictures of the visit that the launch's desk canvas reads.
    visit.desk_canvas.set_visit_pictures([] {
        return visit_program().screen ? visit_program().screen->launch_pictures() : desk::LaunchPictures{};
    });
    auto& h = app.game.hooks();
    h.frame[shell::kAmbulance] = [](shell::GameState&) {
        world::VisitCtx c = visit_ctx();
        world::visit(c, 0);
    };
    h.repaint[shell::kAmbulance] = [](shell::GameState&) {
        world::VisitCtx c = visit_ctx();
        world::visit(c, 1);
    };
    auto prev_route = h.route_input;
    h.route_input = [prev_route](shell::GameState& s, const shell::Input& in) {
        if (s.state() == shell::kAmbulance) {
            if (in.msg == shell::kWmKeyUp && in.wparam == shell::kVkEscape && world::visit_state(world::current()).demon == 0) {
                world::VisitCtx c = visit_ctx();
                world::visit_click(c, 0, 0, 1);
            }
            // seg16:0x614c(msg, wParam, lParam) while DGROUP:0x952c != 0: it acts only with
            // DGROUP:0x9530 = 1 (the Inner Demon subgame: the message into the record DGROUP:0x6da4
            // +0x22 ... +0x29, DGROUP:0x9530 = 5, seg16:0x64fa) (verified claim 5, CORRECTED)
            // [BYTES seg11:0x789a-0x78a9 seg16:0x6156-0x6193] [OPEN M6].
            const world::VisitState& vs = world::visit_state(world::current());
            if (vs.left_on != 0 && vs.left_mode == 1) visit_todo("the Inner Demon subgame's input (M6)", "seg16:0x614c");
            return;
        }
        if (prev_route) prev_route(s, in);
    };
    world::VisitLinks& l = world::visit_links(world::current());
    l.enter = [] {  // seg7:0x5fa-0x608
        // DGROUP:0x9e5b / 0x9e5d live in the Shop, which AmbulanceState refers to (world/ambulance.h).
        g.game.set(shell::kAmbulance);
        world::VisitCtx c = visit_ctx();
        world::visit_begin(c);
    };
    l.wave_setup = [](int ship) {  // seg14:0xd32
        world::World& w = world::current();
        world::wave_setup_purchases(w, purchase_host(), world::missile_state(w).words, ship, w.player_game != 0,
                                    w.restored, static_cast<std::int16_t>(g.edition.plus));
    };
    // seg14:0xd32's seg16:0x3784(i, 1) for the placement (roster.h purchase_pass), the one port
    // of seg16:0x3784 (world/purchases.h).
    world::set_purchase_pass(world::current(), [](world::World& w, int ship, int mode) {
        if (mode == 1 && world::visit_links(w).wave_setup) return world::visit_links(w).wave_setup(ship);
        world::PurchaseCtx p{w, world::shop(w), world::missile_state(w).words, purchase_host(), w.player_game != 0,
                             w.restored, static_cast<std::int16_t>(g.edition.plus)};
        world::apply_purchases(p, ship, mode);
    });
    // The ambulance's calls out (world/ambulance.h AmbulanceLinks) that the HUD answers: the
    // purchases of seg16:0x872 (seg16:0x3784(DGROUP:0x952e, 0)), seg3:0x6ec, seg11:0x2f8c, the
    // sounds and the sprite.
    world::AmbulanceLinks& al = world::ambulance_links(world::current());
    al.purchases = [](int ship, int mode) {
        world::World& w = world::current();
        world::PurchaseCtx p{w, world::shop(w), world::missile_state(w).words, purchase_host(), w.player_game != 0,
                             w.restored, static_cast<std::int16_t>(g.edition.plus)};
        world::apply_purchases(p, ship, mode);
    };
    al.message = [](int recipient, int pool, int rec, int code) { post_message(recipient, pool, rec, code); };
    al.weapon_picture = [] { weapon_picture_refresh(); };
    al.sound = [](int id, int pool, int rec, int arg) { is::sound::play_at(id, pool, rec, arg); };
    al.play = [](int id) { is::sound::play(id); };
    al.draw_sprite = [](std::int16_t pr, int kind, int slot, int masked) {
        if (world::wave_links().draw_sprite) world::wave_links().draw_sprite(pr, kind, slot, masked);
    };
    al.todo = [](const std::string& what, const char* address) { visit_todo(what, address); };
    l.click = [](int x, int y) {
        if (g.game.state() != shell::kAmbulance) return;
        world::VisitCtx c = visit_ctx();
        world::visit_click(c, x, y, 0);
    };
}

}  // namespace is::hud
#endif
