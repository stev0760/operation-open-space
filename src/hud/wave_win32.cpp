// The wave's integration (M3 s2 fixer, the review's H2): the calls of the wave pass and frame
// (src/world/update.h through flight_hooks.h WaveLinks) reach the drawing of src/world
// (draw.h, sprite.h, visibility.h, rock_images.h), the radar (hud/radar.h), the status tick
// (hud/status.h) and the HUD (hud/program.h); the HUD's slots (links()) reach the radar and the
// player's sprite; the wave start runs seg11:0x3cc2. One GdiBlitter draws on the surface, the
// window DC DGROUP:0x13dc (ADR 0013 decision 1). Win32 only.
#ifdef _WIN32
#include <windows.h>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>

#include "app/app.h"
#include "app/game_ini.h"
#include "app/store_string.h"
#include "app/todo_once.h"
#include "assets/asset_store.h"
#include "app/sound.h"
#include "formats/ships.h"
#include "gfx/gfx_win32.h"
#include "gfx/palette.h"
#include "gfx/ship_flame.h"
#include "gfx/ship_quick.h"
#include "gfx/ship_sheet.h"
#include "hud/gdi_canvas.h"
#include "hud/icon_images.h"
#include "hud/icon_column_win32.h"
#include "hud/program.h"
#include "hud/radar.h"
#include "hud/status.h"
#include "hud/watch.h"
#include "hud/wave_win32.h"
#include "hud/weapons.h"
#include "shell/rng.h"
#include "world/ambulance.h"
#include "world/callin.h"
#include "world/draw.h"
#include "world/effects.h"
#include "gfx/def_sheet.h"
#include "settings/settings.h"
#include "world/damage.h"
#include "world/design_words.h"
#include "world/entry_effect.h"
#include "world/flight_hooks.h"
#include "world/hazard_blocks.h"
#include "world/hooks.h"
#include "world/icon_mover.h"
#include "world/input.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/pilot.h"
#include "world/pods.h"
#include "world/player_sheet.h"
#include "world/purchases.h"
#include "world/rescale.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/rock_images.h"
#include "world/setup.h"
#include "world/shift.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/smoke.h"
#include "world/sprite_win32.h"
#include "world/tank.h"
#include "world/target_shown.h"
#include "world/tether.h"
#include "world/viruses.h"
#include "world/visibility.h"
#include "world/weapon_load.h"
#include "world/wildcard.h"
#include "world/world.h"

namespace is::hud {

namespace {

using app::g;

std::unique_ptr<world::GdiBlitter> g_blit;
world::ImageSlotTable g_images{};  // DGROUP:0x39e8
Radar g_radar;
world::DrawGlobals g_draw;
world::VisibilityGlobals g_vis;
StatusState g_status;
gfx::ImagePtr g_strip;  // the strip image bound as g_draw.strip_dc
app::TodoOncePerText todo_once;
world::EntryTable g_entries;  // DGROUP:0x221c, the entry effects (world/entry_effect.h)
// The player's last sheet build (seg16:0x3468 keeps the sheet of a later wave, build_player_sheet)
// and the ship sheet of the rescale's ship block (ProgramRescaleHost::ship_sheet) [DESIGN].
world::SheetBuild g_last_build;
// Design word +0x04 (DGROUP:0x96d6 + 0xad·n) for designs 0 ... 7: seg14:0x0's store
// (build_player_sheet) and the rescale's tail (world/rescale.h RescaleHost::flame_radius_of); the
// flame anchors seg10:0x16ba read it [BYTES seg14:0xc42-0xc68 seg10:0xa015-0xa035] (M4 s8 integrate).
std::array<std::int16_t, world::kShipCount> g_flame_radius{};
// DGROUP:0x8fe8, INI `Enhance` (default 1) as seg6:0xb3e reads it (formats.md) [DESIGN: read at
// each use, as the port reads the other INI keys at the wave's entries].
std::int16_t enhance_word() {
    return static_cast<std::int16_t>(g.ini ? g.ini->get_int(settings::kGameSection, "Enhance", 1) : 1);
}

// seg8:0x0b76's DGROUP words from the World and the flight globals.
world::SpriteGlobals sprite_globals() {
    const world::WaveGlobals& fg = world::flight_globals();
    world::SpriteGlobals s;
    s.window_dc = world::kDcWindow;
    s.ship_pool = world::current().roles.ships;
    s.player = world::current().player;
    s.play_w = world::current().W;
    s.play_h = world::current().H;
    s.autopilot = fg.autopilot;
    s.shake_vx = fg.shake_vx;
    s.shake_vy = fg.shake_vy;
    s.served_ship = world::current().served_ship;
    s.amb_state = world::current().amb_state;
    // DGROUP:0x9e47, the ambulance's lift (seg8:0xd04's state-6 alternate source with the lift at
    // 15) (world/ambulance.h) (M4 s3 fixer, review M7).
    s.lift = world::ambulance_state(world::current()).lift;
    s.dg_913a = world::current().w913a;
    s.dg_913c = world::current().w913c;
    // DGROUP:0x5ea8, the start-up's sparse-dot pattern brush (rock_images.h WaveGraphics::mask)
    // [BYTES seg10:0xe4 seg10:0xf2] (M3 s4 fixer, draw request 2).
    s.player_mask_brush = world::wave_graphics(world::current()).mask;
    return s;
}

// The icon strip DGROUP:0x3a02 the briefing entry built, as a DC id; DGROUP:0x3a02 is slot 13 of
// the table DGROUP:0x39e8 (icon_mover.h kIconStripSlot), which the icon mover draws from
// [BYTES seg7:0x3282] (M4 s2 fixer). The per-icon slots 14 + i (DGROUP:0x3a04 + 2i) are
// hud/icon_images.h's.
world::DcId strip_dc() {
    gfx::ImagePtr s = world::icon_strip();
    if (s != g_strip) {
        g_strip = s;
        // The Blitter's hold on the last strip (or its rescaled copy) goes with it [DESIGN].
        if (g_draw.strip_dc != world::kDcNone) g_blit->delete_image(g_draw.strip_dc);
        g_draw.strip_dc = s ? g_blit->bind(s) : world::kDcNone;
    }
    g_images[world::kIconStripSlot] = g_draw.strip_dc;
    return g_draw.strip_dc;
}

// The frame's drawing state: DGROUP:0x3a38 is image slot 0x28 of the table DGROUP:0x39e8, the
// player's ship image (0x39e8 + 2·0x28) [BYTES seg7:0x1208] (M3 s2 fixer reading).
// The dissolve's calls into the HUD (world/draw.h DissolveHooks) (M4 s2 DISPLAY): seg7:0x65aa(0,
// i) at the last step redraws the icon's column row and the target display's picture
// [BYTES seg7:0x3b93] (core.md "The icon after capture"); seg7:0x2080(0, -1) changes nothing for
// pool 0 [BYTES seg7:0x208d seg7:0x20c9]; seg13:0x59e8(0, i) is world/target_shown.h's (M5 s5).
class HudDissolveHooks final : public world::DissolveHooks {
public:
    void refresh_object(int pool, int rec) override { ::is::hud::refresh_object(pool, rec); }
    bool target_shown(int pool, int rec) override { return world::target_shown(world::current(), pool, rec); }
};
HudDissolveHooks g_dissolve_hooks;

world::DrawContext draw_context() {
    g_draw.sprite = sprite_globals();
    g_draw.state = static_cast<std::int16_t>(g.game.state());
    g_draw.inner_demon = world::current().inner_demon;
    g_draw.ship0_dc = static_cast<std::int16_t>(g_images[world::kShipImageSlotBase]);
    g_draw.last_effect = world::current().last_effect;
    g_draw.detail = world::current().detail;
    // The byte DGROUP:0x8ffe the dissolve subtracts: the World's word (capture.h
    // dissolve_step_for at the set-up) [BYTES seg7:0x3a63] (M4 s2 fixer).
    g_draw.dissolve_step = static_cast<std::uint8_t>(world::current().dissolve_step);
    strip_dc();
    world::World& wd = world::current();
    return world::DrawContext{wd.pools, wd.ships, wd.effects, g_images, g_draw, *g_blit,
                              world::flight_to_point16, &g_dissolve_hooks};
}

void after_draw(const world::SpriteGlobals& s) {
    world::flight_globals().shake_vy = s.shake_vy;  // seg8:0xb76 clears it [BYTES seg8:0xc75]
}

RadarInputs radar_inputs() {
    const world::WaveGlobals& fg = world::flight_globals();
    const world::ViewState& v = world::flight_view();
    RadarInputs in{world::current().pools, world::current().ships};
    in.window_dc = world::kDcHudWindow;  // the HUD's blit, outside the pass's clip [DESIGN ADR 0013]
    in.hud_gate = hud() != nullptr && hud()->gate();
    in.radar_first = world::current().roles.radar_first;
    in.ship_pool = world::current().roles.ships;
    in.player = world::current().player;
    in.last_ship = world::current().last_ship;
    in.race = world::current().handover.race;
    in.autopilot = fg.autopilot;
    in.alt_centre_x = v.cam_x;
    in.alt_centre_y = v.cam_y;
    in.view_x = v.x0;
    in.view_y = v.y0;
    in.play_w = world::current().W;
    in.play_h = world::current().H;
    in.shift = world::current().shift;
    in.view_rects = v.active_count;
    in.hud_top = static_cast<std::int16_t>(g.area.hud_top);
    in.detail = world::current().detail;
    return in;
}

bool ready() { return g_blit && g.gfx && !g.gfx->surface().empty(); }

// ---- the wave frame's calls (world::WaveLinks)

void draw_sprite(std::int16_t pr, int kind, int slot, int masked) {
    if (!ready()) return;
    world::SpriteGlobals s = sprite_globals();
    if (slot == world::kIconStripSlot) strip_dc();
    const world::DcId src =
        slot >= 0 && slot < world::kImageSlots ? g_images[static_cast<std::size_t>(slot)] : world::kDcNone;
    world::draw_sprite(world::current().pools, pr, static_cast<std::int16_t>(kind), src,
                       static_cast<std::int16_t>(masked), s, world::flight_to_point16, *g_blit);
    after_draw(s);
}

void player_sprite() {
    if (!ready()) return;
    world::DrawContext c = draw_context();
    // seg7:0x1208 clears DGROUP:0x58a on its drawing path only [BYTES seg7:0x13a2]: the frame's
    // copy (flight_hooks.h FrameGlobals::player_redraw, which seg7:0x5e04 sets) with it (M4 s5 EFFECTS).
    const bool drawn = world::player_sprite_drawn(c);
    world::draw_player_sprite(c);
    if (drawn) world::frame_globals().player_redraw = 0;
    // DGROUP:0x1e5c is one word set: the drawing's copy is the stars' exclusion box
    // [BYTES seg7:0x12e4 seg8:0x17a0] (M3 s4 fixer, draw request 3; inert until the player's
    // sprite draws, M5).
    world::current().player_cell = g_draw.player_rect;
    after_draw(g_draw.sprite);
}

void dissolve(int i) {
    if (!ready()) {
        // Without the surface the step still counts, so the icon ends: byte +0x51 -= DGROUP:0x8ffe,
        // floor 0 [BYTES seg7:0x3a63-0x3a79] [DESIGN: the blits need the surface].
        if (i < 0 || i >= world::current().pools.records(world::kPoolIcons)) return;
        world::ObjectRecord& o = world::current().pools.rec(world::kPoolIcons, i);
        o.race_status = static_cast<std::uint8_t>(o.race_status - static_cast<std::uint8_t>(world::current().dissolve_step));
        if (static_cast<std::int8_t>(o.race_status) < 0) o.race_status = 0;
        return;
    }
    world::DrawContext c = draw_context();
    world::dissolve_icon(c, i);
}

void visibility() {
    g_vis.inner_demon = world::current().inner_demon;
    g_vis.amb_state = world::current().amb_state;
    g_vis.served_ship = world::current().served_ship;
    g_vis.radar_first = world::current().roles.radar_first;
    g_vis.ship_pool = world::current().roles.ships;
    g_vis.count = world::frame_globals().visible_count;  // the frame set DGROUP:0x9146 = 0 before the call
    world::VisibilityHost vh;
    vh.hazard_class_id = [](int rec) -> std::int16_t {
        return rec >= 0 && rec < world::kPool8Max ? world::current().pool8[static_cast<std::size_t>(rec)].at(world::HazardEntryLayout::kClass)
                                                 : std::int16_t{0};
    };
    // The discharge seg11:0x9fdc (world/lightning.h) [BYTES seg8:0x5049-0x505d] (M4 s7 RING).
    vh.lightning = [](int pool, int rec) {
        world::lightning_search_on(world::current(), world::flight_globals().now, pool, rec);
    };
    world::visibility(world::current().pools, world::flight_view(), g_vis, shell::game_rng(), vh);
    world::frame_globals().visible_count = g_vis.count;
}

void radar_refresh() {
    if (!ready() || !g_radar.created()) return;
    g_radar.refresh(radar_inputs(), *g_blit);
}

// ---- the cloak and the shield (world/input.h) (M4 s3 FUEL)

world::EntryContext entry_context();

// The toggles' calls: the vanish through the entry effect (world/entry_effect.h), the flame
// seg11:0xb09c outside the frame (world.h briefing_flame), M7's sounds, the ENG_LANG strings and
// the pilot name DGROUP:0x380c (INI ThePlayer, 12 bytes, as the state-1 set-up reads it) [BYTES
// seg10:0x8c].
class HudSystemsHost final : public world::SystemsHost {
public:
    void vanish_buffer(int pool, int ship) override {
        if (!ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer(c, pool, ship);  // seg12:0x2556
    }
    void vanish_start(int mode, int pool, int ship) override {
        if (!ready()) return;
        world::EntryContext c = entry_context();
        world::entry_start(c, static_cast<std::uint8_t>(mode), pool, ship);  // seg7:0x13b2
    }
    // seg10:0x7328, ordinal 17 into column 16 of the sheet (world/player_sheet.h) (M4 s5 SHEET).
    void shield_render(int i) override {
        if (ready()) world::shield_render_program(world::current(), i);
    }
    void flame(int on, int ship) override { world::briefing_flame(world::current(), on, ship); }
    void sound(int id, int pool, int rec, int mode) override { is::sound::play_at(id, pool, rec, mode); }
    std::string lang(int id) override { return app::store_string_unlogged(id); }
    std::string pilot() override {
        return g.ini ? g.ini->get_string(settings::kGameSection, "ThePlayer", "", 12) : std::string();
    }
    void strategy_line(const std::string& text) override {
        // seg7:0x1f38 draws "Cmd Mode: " + DGROUP:0x8630 only in Strategy mode [BYTES seg7:0x1f45]
        if (world::current().play_mode == 1) todo_once("the strategy command line", "seg7:0x1f38");
        app::log("wave: seg3:0x332e " + text);
    }
};
HudSystemsHost g_systems;

world::SystemsCtx systems_ctx() {
    const world::WaveGlobals& fg = world::flight_globals();
    return world::SystemsCtx{world::current(), fg.now, fg.game_frames, g_systems};
}

// WM_KEYUP VK_CAPITAL (seg11:0x6dd6) ahead of the flight role's router (world/input.h
// capslock_action) [BYTES seg11:0x6d19 seg11:0x6dd6-0x6e0a]. The remap seg11:0xb306 leaves
// 0x14 as it is (its table holds letters) [DESIGN].
bool caps_key(const shell::GameState& s, const shell::Input& in) {
    if (s.state() != shell::kWave || in.msg != shell::kWmKeyUp || in.wparam != world::kVkCapital) return false;
    if (world::flight_globals().inner_demon != 0) return false;  // seg18:0xd4e, as route_wave [OPEN]
    world::World& wd = world::current();
    const int p = wd.player;
    if (p < 0 || p >= world::kShipCount || wd.pools.records(wd.roles.ships) <= p) return false;
    const world::ShipRecord& r = wd.ship(p);
    const bool gated = r.lockout.get() > s.now() || wd.ship_object(p).state != 0;
    world::WaveGlobals& fg = world::flight_globals();
    fg.now = s.now();
    world::SystemsCtx sc = systems_ctx();
    switch (world::capslock_action(gated, wd.player_game, wd.play_mode, r.has_shield, r.has_cloak)) {
    case world::CapsAction::kShield: world::shield_toggle(sc, p); break;  // seg11:0x4b00(player)
    case world::CapsAction::kCloak: world::cloak_toggle(sc, p); break;    // seg11:0x4c72(player)
    case world::CapsAction::kNone: break;
    }
    return true;
}

void fuel_mass() {
    StatusHooks h;
    h.update = [](int arg) {
        if (Hud* x = hud()) x->panels().update(arg, x->gate());
    };
    h.score_shown = [] { return hud() ? hud()->panels().state().score_shown : 0u; };
    h.score = [] { return links().score ? links().score() : world::current().score; };  // DGROUP:0x1e58 (M4 s2 DISPLAY)
    h.design_mass = [](int d) { return world::design_mass(d); };
    // The cloak's auto-off below 120 litres and its notice (world/input.h cloak_toggle,
    // strategy_notice), the result ignored [BYTES seg11:0x1c8f-0x1c9e] (M4 s3 FUEL).
    h.cloak_toggle = [](int i) {
        world::SystemsCtx sc = systems_ctx();
        world::cloak_toggle(sc, i);
    };
    h.strategy_notice = [](std::uint32_t ids) {
        world::SystemsCtx sc = systems_ctx();
        world::strategy_notice(sc, ids);
    };
    h.set_radar_brushes = [] { todo_once("radar brushes", "seg13:0x2dcc"); };
    h.auto_repair = [] { world::repair_tick(); };  // the auto-repair (world/damage.h auto_repair) (M4 s1 fixer)
    status_tick(world::current(), world::flight_globals().now, g_status, h);
}

// ---- the player's sheet (world/player_sheet.h) and the entry effect (world/entry_effect.h),
// M5 s1 SPRITE

// The renderer seg14:0x11a8 reaches through ordinal 2: ISPACE.DLL seg6:0x11c as the render
// track ports it (src/gfx/ship_sheet.h ship_sheet_for) on the game palette DGROUP:0x920e, its
// logical-palette indices taken as the port's index pixels (ADR 0007 decision 2) and the
// BLACKNESS-only pixels as index 0. When it gives no sheet, the stand-in fills every heading with
// the unrotated frame (world::unrotated_sheet) [DESIGN]: the body graphic recoloured as the New
// Game preview does (PaletteManager::recolour_graphic with SHP +0x07 and +0x08,
// src/dialogs/preview.cpp ship_bitmap), then seg5:0x2080's mapping (Gfx::image_from_dib). A body
// from a .DIB file (+0x21 = 0xffff) is [OPEN].
bool render_sheet(const world::SheetRequest& req, world::SheetPixels& px) {
    if (!g.store || !g.gfx) return false;
    if (req.graphic_id == fmt::kBodyBitmapFromFile) {
        todo_once("ship sheet from a .DIB file " + req.file, "seg14:0x11a8");
        return false;
    }
    try {
        fmt::Dib dib = g.store->sprite(static_cast<std::uint16_t>(req.graphic_id));
        const gfx::ShipSheet sh =
            req.sel == 0 ? gfx::ship_sheet_for(dib, req.graphic_id, g.gfx->palettes(), g.gfx->palette(),
                                               world::sheet_args(req))
                         : gfx::ShipSheet{};
        if (req.sel != 0) todo_once("the quick sheet renderer", "ISPACE.DLL seg6:0x78ba");
        if (world::sheet_pixels_from(sh, px)) return true;
        std::vector<std::uint32_t> table = dib.palette;
        const std::size_t n = table.size();
        gfx::PaletteManager pm;
        pm.recolour_graphic(0, req.graphic_id, table, 0, req.colour_a, req.colour_b, 0, false);
        table.resize(std::max(n, table.size()));
        dib.palette = table;
        const gfx::ImagePtr im = g.gfx->image_from_dib(dib);
        if (!im || im->empty()) return false;
        std::vector<std::uint8_t> src(static_cast<std::size_t>(im->width()) * im->height());
        for (int y = 0; y < im->height(); ++y)
            for (int x = 0; x < im->width(); ++x)
                src[static_cast<std::size_t>(y) * im->width() + x] = im->at(x, y);
        px = world::unrotated_sheet(src, im->width(), im->height(), req);
        todo_once("ship sheet: no render, the stand-in draws the unrotated frame", "ISPACE.DLL seg6:0x11c");
        return px.w > 0;
    } catch (const std::exception& x) {
        app::log(std::string("hud: ship sheet: ") + x.what());
        return false;
    }
}

// seg10:0x7328's ordinal 17 (gfx/ship_quick.h quick_cells_for) on the game palette DGROUP:0x920e,
// for world/player_sheet.h shield_render (M4 s5 SHEET). A body from a .DIB file is [OPEN].
bool render_quick(const world::QuickRequest& q, gfx::QuickCells& cells) {
    if (!g.store || !g.gfx) return false;
    if (q.graphic_id == fmt::kBodyBitmapFromFile) {
        todo_once("the shield's quick cells from a .DIB file " + q.file, "seg10:0x7328");
        return false;
    }
    try {
        const fmt::Dib dib = g.store->sprite(static_cast<std::uint16_t>(q.graphic_id));
        cells = gfx::quick_cells_for(dib, q.graphic_id, g.gfx->palettes(), g.gfx->palette(), q.colour_a,
                                     q.colour_b, q.heading, q.gap_word);
        return cells.ok();
    } catch (const std::exception& x) {
        app::log(std::string("hud: quick cells: ") + x.what());
        return false;
    }
}

// The weapon words DGROUP:0x2f54 the wave reads and writes (world/missile.h MissileState::words):
// seg10:0x1fb2's table for the edition DGROUP:0x920c (hud/weapons.h fill_weapon_words), copied
// in whole when the edition changes, so seg10:0x533a's run-time W(w)-4 stays between the sheet
// builds [DESIGN: one mutable copy, M4 s2 fixer]. The cache starts empty: the registered
// edition is -1 (M4 s5, triage S3-10).
std::optional<int> g_words_edition;
void fill_weapon_words(const world::World& wd) {
    if (!hud::fill_weapon_words(wd.edition, world::missile_state(world::current()).words, g_words_edition)) return;
    app::log("hud: seg10:0x1fb2 weapon words for edition " + std::to_string(wd.edition));
}

// seg10:0x4412(k, pool, id, n), the animation-4 sheet of a weapon whose W(w)+0x06 = 4 (weapons
// 10, 16, 17; hud/weapons.h anim4_sheet_plan, render_anim4_sheet) [BYTES seg10:0x4412-0x4648]:
// the graphic through seg10:0x6c02(id, 3, -1) [BYTES seg10:0x4421-0x4429], its bmHeight
// (GetObject, seg10:0x443a), the gap into the pool's record 0 +0x24, the sheet into
// DGROUP:0x39e8[k], then DeleteDC / DeleteObject of the graphic [BYTES seg10:0x45fd-0x4626]; the
// palette restore at seg10:0x4602, which tests [bp-0xa] also with DGROUP:0x920e = 0, restores
// nothing [DESIGN ADR 0016 decision 1]. The
// original overwrites DGROUP:0x39e8[k]; the port frees the image it held [DESIGN].
// seg10:0x6308(k, -1, -1, -1) [BYTES seg10:0x463a] runs in player_sheet.cpp load_weapon_sheet
// after this renderer (M4 s8 SIZE-SITES). player_sheet.h load_weapon_sheet calls it as its
// Anim4Renderer (M4 s5 WEAPONS).
world::DcId anim4_sheet(int k, int pool, int id, int n) {
    if (!ready() || k < 0 || k >= world::kImageSlots) return world::kDcNone;
    const world::DcId graphic = g_blit->load_graphic(id, 3, -1);
    int h = 0;
    if (graphic != world::kDcNone)
        if (const std::shared_ptr<gfx::Surface> im = g_blit->image(graphic)) h = im->height();
    const Anim4Sheet plan = anim4_sheet_plan(h, n);
    anim4_gap_record(world::current().pools, pool, plan.gap);
    world::DcId& slot = g_images[static_cast<std::size_t>(k)];
    if (slot != world::kDcNone) g_blit->delete_image(slot);
    slot = render_anim4_sheet(*g_blit, graphic, plan);
    if (graphic != world::kDcNone) g_blit->delete_image(graphic);
    app::log("hud: seg10:0x4412 sheet " + std::to_string(k) + " of graphic " + std::to_string(id) + ": h " +
             std::to_string(h) + ", n " + std::to_string(n) + ", " + std::to_string(plan.width) + " x " +
             std::to_string(plan.height) + ", gap " + std::to_string(plan.gap));
    return slot;
}

// seg10:0x533a(w) for seg12:0x6d64 (world/weapon_load.h): player_sheet.h load_weapon_sheet, the
// sheet build's one-weapon load, on the program's image table [BYTES seg12:0x6ddc
// seg10:0x533a-0x5464].
void weapon_image(int wpn) {
    if (!ready()) return;
    const int quick = world::quick_word(world::current());  // DGROUP:0x931e (world/rescale.h) (M4 s8 integrate)
    const bool loaded = world::load_weapon_sheet(world::current(), *g_blit, g_images, world::current().pools,
                                                 world::missile_state(world::current()).words, wpn,
                                                 world::weapon_sheet_sel(quick, g.game.state(), world::current().frames),
                                                 world::current().size, render_sheet, anim4_sheet);
    app::log("hud: seg10:0x533a for weapon " + std::to_string(wpn) + ": " + (loaded ? "loaded" : "no new sheet") +
             ", W-4 = " + std::to_string(world::missile_state(world::current()).words.word(wpn, world::ww::kSlot)));
}

// seg10:0x18b0 on the program's image table (world/hazard_images.h). The selector is S3's test,
// the same as seg10:0x533a's (player_sheet.h weapon_sheet_sel): INI `Quick` = 2 at the placement
// (state 3), 0 in the rescale, which clears `Quick` for its pass [BYTES seg10:0x1997-0x19c8
// seg10:0x9a50-0x9a56] (M5 s6 IMAGES).
// With no drawing side yet nothing is built and the placement keeps the entry's word, as with no
// hook [DESIGN] (review L1).
std::optional<std::int16_t> hazard_image(world::World& wd, const world::HazardImageRequest& r) {
    if (!ready()) return std::nullopt;
    const std::int16_t sel = world::weapon_sheet_sel(world::quick_word(wd), g.game.state(), wd.frames);
    world::HazardImageContext c{*g_blit, g_images, wd.hazard_keys, wd.classes, render_sheet, sel, wd.size};
    const std::int16_t slot = world::build_hazard_image(c, r);
    app::log("hud: seg10:0x18b0 class " + std::to_string(r.cls) + " (A " + std::to_string(r.graphic_a) + ", B " +
             std::to_string(r.graphic_b) + ", key " + std::to_string(r.image_key) + (r.fan ? ", FAN" : "") +
             "): slot " + std::to_string(slot));
    return slot;
}

// seg16:0x3468(player, 3)'s sheet: seg14:0x11a8 into slot 0x28 + player, object +0x3a, and
// seg14:0x0's ship byte +0x5b from the sheet's height [BYTES seg16:0x3621 seg16:0x362b
// seg16:0x3645 seg14:0xd59 seg14:0xc3e]. It runs in the placement seg9:0x6624 (seg14:0x0(-1))
// at the briefing entry (world::on_briefing_placement, install_wave) [BYTES seg9:0x688a
// seg14:0xd32], from the records the HUD reads (player_design_records) [DESIGN: the player's
// sheet only; the port places no other ship at the briefing]. After the sheet seg14:0x0 builds
// the flame strip (seg10:0x5c42, seg10:0x5d3c(i)) [BYTES seg14:0xc7e]: seg10:0x5c42 calls
// seg10:0x7032 on every call (s2-claims-verify.md sprite 27), so the flame's headings are made
// again each time on the palette in force. The object's size, gap and extent are
// the ship set-up's (src/world/hooks.cpp ship_setup_player, setup.h ship_cell_sizes); a raw
// side that disagrees with them is logged.
void build_player_sheet(world::World& wd) {
    if (!ready()) return;
    fmt::ShipRecord shp;
    fmt::BodyRecord body;
    if (!player_design_records(shp, body)) {
        app::log("hud: the player's sheet: no design records");
        return;
    }
    const int i = wd.player;
    if (i < 0 || i >= world::kShipCount || wd.pools.records(wd.roles.ships) <= i) return;
    world::ShipRecord& s = wd.ship(i);
    world::ObjectRecord& o = wd.ship_object(i);
    world::SheetRequest req;
    req.slot = world::kShipImageSlotBase + i;
    req.graphic_id = body.bitmap_id;
    req.file = body.bitmap_file;
    req.colour_a = shp.byte_07;  // design byte +0x18 [BYTES seg14:0x129c-0x12d0] [OPEN: = SHP +0x07]
    req.colour_b = shp.byte_08;  // design byte +0x1a
    // Ship byte +0xe9 (the body's Shield bit) comes from the ship set-up's apply_flight_design
    // [BYTES seg14:0x21f2 seg14:0x21f6].
    req.mode = world::sheet_mode(s.has_flame, s.has_shield);
    const int quick = world::quick_word(wd);  // DGROUP:0x931e (world/rescale.h) (M4 s8 integrate)
    req.sel = world::sheet_sel(quick, g.game.state(), wd.frames, i, wd.player);
    req.scale = world::sheet_scale_flag(wd.size, 0, req.sel);
    req.size_level = wd.size;
    // seg16:0x3468(i, 3) builds the sheet only under seg14:0xd1a's test and its own early return
    // (world.md Ship sheets, Path; C067) (M4 s4 fixer): a later wave without seg14:0x0's local
    // flag keeps the old sheet in the slot, and seg14:0x0's +0x5b and flame strip then read that
    // sheet, here the pixels of its last build [DESIGN].
    world::SheetBuild& last = g_last_build;
    const bool has_dc = g_images[static_cast<std::size_t>(req.slot)] != world::kDcNone;
    const std::int16_t special =
        s.design_index >= 0 && s.design_index < world::kShipCount
            ? wd.design_ratings[static_cast<std::size_t>(s.design_index)].special
            : std::int16_t{-1};
    world::SheetBuild b;
    if (world::placement_rebuilds_sheet(wd.sheet_due, world::shop(wd).new_body, special, has_dc)) {
        b = world::rebuild_ship_sheet(wd, *g_blit, g_images, s, o, i, req, render_sheet);
        last = b;
    } else {
        b = last;
        // The sheet as drawn, its flame pastes and wing cuts included (world/player_sheet.h
        // sheet_copy), for seg14:0x0's flame strip (M4 s5 SHEET) [DESIGN].
        if (const world::SheetPixels* c = world::sheet_copy(wd, i)) b.pixels = *c;
        o.src_dc = static_cast<std::int16_t>(g_images[static_cast<std::size_t>(req.slot)]);  // the slot's DC
        app::log("hud: seg16:0x3468 keeps ship " + std::to_string(i) + "'s sheet (wave " + std::to_string(wd.wave) + ")");
    }
    // seg14:0x11a8's tail after every build path: the launched weapons' images seg10:0x533a
    // into slots 0x30 ... 0x38 and W(w)-4 [BYTES seg14:0x13f3-0x1425] (M4 s2 fixer). The port
    // runs it at every placement, also when the sheet is kept, so a later wave has the images
    // of the roster's weapons [DESIGN] [OPEN: which path builds them in the original then].

    fill_weapon_words(wd);
    const int wsheets = world::build_weapon_sheets(wd, *g_blit, g_images, wd.pools, world::missile_state(wd).words, s,
                                                   world::weapon_sheet_sel(quick, g.game.state(), wd.frames),
                                                   wd.size, render_sheet, anim4_sheet);
    app::log("hud: seg10:0x533a weapon sheets: " + std::to_string(wsheets) + ", W(8)-4 = " +
             std::to_string(world::missile_state(wd).words.word(world::kWeaponRadarMissiles, world::ww::kSlot)));
    if (b.rendered) {
        s.anim_last = world::sheet_last_row(b.bm_height, o.size, o.gap);  // ship byte +0x5b
        // seg10:0x5c42 + seg10:0x5d3c(i) [BYTES seg14:0xc7e seg10:0x5c80 seg10:0x7041-0x7051].
        // Design word +0x04 (DGROUP:0x96d6 + 0xad·n), seg14:0x0's store from BOD +0x19 and the raw
        // side [bp - 0x24], one more at Size 0 for an odd side [BYTES seg14:0xbb5-0xbc2
        // seg14:0xc42-0xc68], which the rescale's tail rewrites (rescale.h flame_radius_of) (M4 s8
        // integrate).
        {
            const std::int16_t side24 = (wd.size == 0 && (b.side & 1) != 0) ? static_cast<std::int16_t>(b.side + 1)
                                                                            : static_cast<std::int16_t>(b.side);
            if (s.design_index >= 0 && s.design_index < world::kShipCount)
                g_flame_radius[static_cast<std::size_t>(s.design_index)] = world::flame_radius_word(body.byte_19, side24);
        }
        try {
            const int f = gfx::flame_cell(wd.size);
            const gfx::FlameHeadings fh = gfx::flame_headings(
                gfx::rescaled_flame_bitmap(
                    gfx::flame_bitmap_for(g.store->sprite(gfx::kFlameGraphic), g.gfx->palettes(), g.gfx->palette()),
                    wd.size),
                f);
            world::ship_flame_after_sheet(wd, *g_blit, fh, i, b, o, s,
                                          world::flame_design(shp.flags, body.flags, body.byte_19), wd.size);
            app::log("hud: seg10:0x5d3c flame strip for ship " + std::to_string(i) + ", f " + std::to_string(f) +
                     ", +0xe4 " + std::to_string(s.has_flame));
        } catch (const std::exception& x) {
            app::log(std::string("hud: flame strip: ") + x.what());
        }
        // The sheet's cell against seg14:0x0's size step of the object's words [BYTES
        // seg14:0xbb5-0xbc5] (M4 s8 SIZE-SITES).
        const bool odd0 = wd.size == 0 && (b.side & 1) != 0;
        const int cell = world::size_scaled(static_cast<std::int16_t>(b.side + (odd0 ? 1 : 0)), wd.size);
        const int cell_gap = world::size_scaled(static_cast<std::int16_t>(b.gap - (odd0 ? 1 : 0)), wd.size);
        if (cell != o.size || cell_gap != o.gap)
            todo_once("ship sheet cell " + std::to_string(cell) + " gap " + std::to_string(cell_gap) +
                          " against the object's size " + std::to_string(o.size) + " gap " +
                          std::to_string(o.gap) + " at Size " + std::to_string(wd.size),
                      "seg10:0x6308");
    }
    app::log("hud: seg14:0x11a8 player sheet slot " + std::to_string(req.slot) + " body " +
             std::to_string(req.graphic_id) + " mode " + std::to_string(req.mode) + ": " +
             (b.rendered ? "rendered, side " + std::to_string(b.side) + " gap " + std::to_string(b.gap) +
                               ", +0x5b " + std::to_string(s.anim_last)
                         : std::string("none")));
}

// ---- seg14:0x0's program side (world/roster_build.h RosterHost), M5 s3 integrate
//
// The wave's ships are built by build_wave_roster (seg14:0x0) on this host: MASTER.SHP and
// MASTER.BOD from the ship path (seg14:0x3eda), rand(), the INI keys, the image slots 0x28 + j
// through world/player_sheet.h ShipSlotCache, the design fill (roster_build.h
// design_fill_portable and the sheet source of ship_entry.h), seg16:0x3784(i, 1) with its
// seg16:0x3468(i, 3) sheet (ship_entry.h ship_sheet_build), and the per-ship tail (ship_tail_sizes,
// ship_sheet_flame, player_sheet.h placement_tail). The player's own sheet goes the same way.

// Inside seg14:0x0's per-ship loop: the purchase host's seg14:0x11a8 (hud/hooks.cpp
// ProgramPurchaseHost::on_build_sheet) is ship_entry.h ship_sheet_build, which the host's
// purchases() runs right after the pass, so the pass builds nothing itself [DESIGN].
bool g_roster_building = false;

// seg10:0x546e(k) [BYTES seg10:0x546e-0x5583] (read for the integration; no verifier has checked
// it): the image slot s = W(k)-4 of weapon k is freed unless a live ship j <= DGROUP:0x9316
// (+0xec != 0) holds in one of its slots 0 ... sbyte(+0xcb) - 1 a weapon whose W-4 is s
// [BYTES seg10:0x547c-0x54d1], or a pool-8 record r <= DGROUP:0x9416 (the pool-8 in-use count,
// `jg`, so one past) with word +0x1c = 2 holds in +0x0a such a weapon [BYTES seg10:0x54d1-0x5501],
// or k is 0x16, or s < 0, or the slot's DC is 0 [BYTES seg10:0x5503-0x5521]. The free:
// SelectPalette back when the palette word is set, the old bitmap back, DeleteDC, the DC word 0,
// W(k)-4 = 0 (not -1), DeleteObject of the bitmap word and that word 0 [BYTES seg10:0x5523-0x557c].
// The port's one image id stands for the DC and its bitmap [DESIGN ADR 0013].
void free_weapon_image(world::World& wd, int k) {
    world::WeaponWords& words = world::missile_state(wd).words;
    const std::int16_t s = words.word(k, world::ww::kSlot);
    for (int j = 0; j <= wd.last_ship && j < world::kShipCount; ++j) {
        const world::ShipRecord& S = wd.ship(j);
        if (S.alive == 0) continue;
        const int n = s8(S.slots);
        for (int m = 0; m < n && m < 10; ++m)
            if (words.word(world::ship_sb(S, world::pw::kWeapon0 + m), world::ww::kSlot) == s) return;
    }
    for (int r = 0; r <= wd.pools.in_use(world::kPoolGatePosts) && r < world::kPool8Max; ++r) {
        const world::Pool8Entry& p = wd.pool8[static_cast<std::size_t>(r)];
        if (p.at(world::HazardEntryLayout::kKind) == 2 && words.word(p.at(world::HazardEntryLayout::kWeapon), world::ww::kSlot) == s) return;
    }
    if (k == 0x16 || s < 0 || s >= world::kImageSlots) return;
    world::DcId& dc = g_images[static_cast<std::size_t>(s)];
    if (dc == world::kDcNone) return;
    if (g_blit) g_blit->delete_image(dc);
    dc = world::kDcNone;
    words.set_word(k, world::ww::kSlot, 0);
}

class ProgramRosterHost final : public world::RosterHost {
public:
    explicit ProgramRosterHost(const assets::Ships& s) : s_(s) {}
    const fmt::MasterShp& ships() override { return s_.ships; }
    const fmt::MasterBod& bodies() override { return s_.bodies; }
    shell::Rng& rng() override { return shell::game_rng(); }  // seg5:0xdc
    // GetPrivateProfileString("Inner Space", "MainShip", "EAGLE", buf, 20) [BYTES seg14:0x23a8].
    std::string main_ship() override {
        return g.ini ? g.ini->get_string(settings::kGameSection, "MainShip", "EAGLE", 20) : std::string("EAGLE");
    }
    // seg14:0x2300's `MainShip=TRANSFORMER` [BYTES seg14:0x240a seg14:0x2420].
    void main_ship_rewritten() override {
        if (!g.ini) return;
        g.ini->set(settings::kGameSection, "MainShip", "TRANSFORMER");
        app::save_ini();
    }
    // DGROUP:0x380c: INI ThePlayer, 12 bytes [BYTES seg10:0x8c].
    std::string pilot() override {
        return g.ini ? g.ini->get_string(settings::kGameSection, "ThePlayer", "", 12) : std::string();
    }
    // seg13:0x218a(team, buf): GetPrivateProfileString("Teams", "Team<team + 1>", "", buf, 20)
    // [BYTES seg13:0x2197-0x21fa] [BYTES ENG_LANG.DLL STRING 11] id 175.
    std::string team_name(int team) override {
        return app::ini_team_name(team);
    }
    void beep() override { MessageBeep(0); }  // [BYTES seg14:0xe69-0xe76]
    // DGROUP:0x95a8 (effects.h EffectState::demo_death) [BYTES seg14:0x10-0x4c].
    std::int16_t demo_death() override { return world::effect_state(world::current()).demo_death; }
    void clear_demo_death() override { world::effect_state(world::current()).demo_death = 0; }
    world::SlotWords slot_words(int j) override {
        return world::SlotWords{world::ship_slot_cache(world::current()).words(world::current(), g_images, j), 0, 0, 0};
    }
    void set_slot_words(int j, const world::SlotWords& v) override {
        world::ship_slot_cache(world::current()).set_words(world::current(), g_images, j, v.dc);
    }
    void slot_free(int j) override {  // seg10:0x1eb6(j, ...) [BYTES seg10:0x1eb6-0x1f2e]
        if (g_blit) world::ship_slot_cache(world::current()).free(world::current(), *g_blit, g_images, j);
    }
    // seg14:0x1b84(i, n, R, s): the design words, the object's and the flight words
    // (design_fill_portable), and the words the sheet build and the flame read (design +0x36,
    // +0x84, bytes +0x18 / +0x1a, the flame words, BOD +0x19), registered per design for
    // ship_entry.h [BYTES seg14:0x129c-0x12d0 seg14:0x1c7f-0x1c88 seg14:0x1d55-0x1d69
    // seg14:0x1ed6-0x1f09].
    void design_fill(world::World& w, int i, int s) override {
        if (s < 0 || s >= static_cast<int>(s_.ships.records.size())) {
            todo_once("seg14:0x1b84 for an SHP index outside MASTER.SHP", "seg14:0x1b84");
            return;
        }
        const fmt::ShipRecord& shp = s_.ships.records[static_cast<std::size_t>(s)];
        world::design_fill_portable(w, i, shp, s_.bodies, static_cast<std::uint32_t>(app::now_tick()), this);
        // Design +0x70 = SHP +0x0a, the ship's name [BYTES seg14:0x208f-0x209e].
        if (i >= 0 && i < world::kShipCount && w.ship(i).design_index >= 0 && w.ship(i).design_index < world::kShipCount)
            w.design_names[static_cast<std::size_t>(w.ship(i).design_index)] = shp.name;
        world::DesignSheetSource src;
        src.colour_a = shp.byte_07;  // design byte +0x18
        src.colour_b = shp.byte_08;  // design byte +0x1a
        if (const fmt::BodyRecord* body = s_.body(shp)) {
            src.graphic_id = body->bitmap_id;  // design +0x36 = BOD +0x21
            src.file = body->bitmap_file;      // design +0x84 = BOD +0x23
            src.flame = world::flame_design(shp.flags, body->flags, body->byte_19);
            src.body_flame_radius = body->byte_19;
        }
        if (i >= 0 && i < world::kShipCount) world::set_design_sheet_source(w, w.ship(i).design_index, src);
    }
    // seg16:0x3784(i, 1) [BYTES seg14:0xd32] and its seg16:0x3468(i, 3) sheet (ship_entry.h).
    void purchases(world::World& w, int i) override {
        world::purchase_pass(w, i, 1);
        if (!ready()) {
            todo_once("seg14:0x11a8 for a ship without the surface", "seg14:0x11a8");
            return;
        }
        world::PlaceSheetCtx c = ctx(w);
        const world::PlacedSheet p = world::ship_sheet_build(c, i, true);
        app::log("hud: seg16:0x3468 ship " + std::to_string(i) + ": " +
                 (p.rebuilt ? (p.build.rendered ? "sheet rendered, side " + std::to_string(p.build.side) + " gap " +
                                                      std::to_string(p.build.gap)
                                                : std::string("no sheet"))
                            : std::string("sheet kept")) +
                 ", " + std::to_string(p.weapon_sheets) + " weapon sheets");
    }
    // seg14:0xb86-0xcf9 for ship i: the sizes and +0x5b (roster_build.h ship_tail_sizes on the
    // slot's sheet height), design +0x04 and seg10:0x5c42 + seg10:0x5d3c(i) (ship_entry.h
    // ship_sheet_flame), then the restored game's wing cut and the muzzle tables
    // (player_sheet.h placement_tail) [BYTES seg14:0xc42-0xcf6].
    void ship_tail(world::World& w, int i) override {
        if (i < 0 || i >= world::kShipCount || w.pools.records(w.roles.ships) <= i) return;
        const world::ShipRecord& S = w.ship(i);
        const std::int16_t raw = w.ship_object(i).size;  // object +0x22 before the size step [BYTES seg14:0xb97]
        world::ship_tail_sizes(w, i, world::ship_sheet_height(w, i));
        if (ready()) {
            world::PlaceSheetCtx c = ctx(w);
            const world::PlacedSheet p = world::ship_sheet_flame(c, i);
            if (p.has_flame_radius && S.design_index >= 0 && S.design_index < world::kShipCount)
                g_flame_radius[static_cast<std::size_t>(S.design_index)] = p.flame_radius;
        }
        world::placement_tail(w, i, raw, world::shot_state(w));
    }
    // seg10:0x546e(k), k = 0 ... 0x1b [BYTES seg14:0xda0-0xdb4].
    void weapon_images() override {
        for (int k = 0; k <= 0x1b; ++k) free_weapon_image(world::current(), k);
    }
    void preload_sound(int id) override { is::sound::play_at(id, 0, 0, 5); }  // seg10:0x754a(id, 0, 0, 5)
    void todo(const std::string& what, const char* address) override { todo_once(what, address); }

private:
    world::PlaceSheetCtx ctx(world::World& w) {
        world::PlaceSheetCtx c{*g_blit, g_images, w, world::missile_state(w).words, render_sheet, anim4_sheet};
        c.flame = flame_ok_ ? &flame_ : nullptr;
        c.quick = world::quick_word(w);  // DGROUP:0x931e
        c.state = g.game.state();        // DGROUP:0x90f4
        c.new_body = world::shop(w).new_body;
        return c;
    }
    const assets::Ships& s_;

public:
    // seg10:0x7032's 16 headings on the palette in force, made once per seg14:0x0 call (each
    // seg10:0x5c42 makes the same) [BYTES seg10:0x5c80 seg10:0x7041-0x7051] [DESIGN].
    void make_flame(int size_level) {
        flame_ok_ = false;
        try {
            const int f = gfx::flame_cell(size_level);
            flame_ = gfx::flame_headings(
                gfx::rescaled_flame_bitmap(
                    gfx::flame_bitmap_for(g.store->sprite(gfx::kFlameGraphic), g.gfx->palettes(), g.gfx->palette()),
                    size_level),
                f);
            flame_ok_ = flame_.ok();
        } catch (const std::exception& x) {
            app::log(std::string("hud: the ships' flame headings: ") + x.what());
        }
    }

private:
    gfx::FlameHeadings flame_;
    bool flame_ok_ = false;
};

// seg14:0x3eda, seg14:0x0(mode), seg14:0x4074 on the program's World (world/hooks.h
// on_roster_build): the placement's mode -1 [BYTES seg9:0x6883-0x6890] and a call-in's kind or
// team [BYTES seg13:0xb3fa seg13:0xb45c seg13:0xb467].
void roster_build(world::World& wd, int mode) {
    if (!g.store) return;
    try {
        const assets::Ships ships = g.store->ships(world::program_ship_dir());  // seg14:0x3eda
        ProgramRosterHost rh(ships);
        if (ready()) rh.make_flame(wd.size);
        fill_weapon_words(wd);
        g_roster_building = true;
        const world::RosterBuild b = world::build_wave_roster(wd, rh, mode);
        g_roster_building = false;
        // World::sheet_due stands for the player's slot flag [bp-0x54] (C067) [DESIGN].
        if (wd.player >= 0 && wd.player < 8) wd.sheet_due = b.fresh[static_cast<std::size_t>(wd.player)] != 0 || wd.wave == 1;
        std::string line = "hud: seg14:0x0(" + std::to_string(mode) + ") wave " + std::to_string(wd.wave) + ": " +
                           std::to_string(b.count) + " ships";
        for (int i = 0; i <= wd.last_ship && i < world::kShipCount; ++i) {
            const world::ShipRecord& S = wd.ship(i);
            const int shp = S.roster_index >= 0 && static_cast<std::size_t>(S.roster_index) < wd.roster.size()
                                ? wd.roster[static_cast<std::size_t>(S.roster_index)].shp
                                : world::roster_words(wd).enforcer_shp[static_cast<std::size_t>(world::ship_sb(S, world::pw::kClass) & 3)];
            const std::string design =
                shp >= 0 && shp < static_cast<int>(ships.ships.records.size()) ? ships.ships.records[static_cast<std::size_t>(shp)].name
                                                                             : std::string("?");
            line += "; " + std::to_string(i) + ": " + design + " roster " + std::to_string(S.roster_index) + " design " +
                    std::to_string(S.design_index) + " team " + std::to_string(world::design_team(wd, S.design_index)) +
                    (b.fresh[static_cast<std::size_t>(i)] != 0 ? " fresh" : " kept");
        }
        app::log(line);
    } catch (const std::exception& x) {
        g_roster_building = false;
        app::log(std::string("hud: seg14:0x0: ") + x.what());
    }
}

// The effect's calls outside the drawing (world/entry_effect.h): the sounds through M7's
// seg10:0x754a, the vanish's end (world/gate_exit.h vanish_end) (M4 s1 fixer) and seg2:0x170e,
// the menu refresh (hud/defender_menu.h) (M5 s5).
class WaveEntryHooks final : public world::EntryHooks {
public:
    void sound(int id, int pool, int rec, int arg) override { is::sound::play_at(id, pool, rec, arg); }
    void menu_refresh() override {  // seg2:0x170e (hud/defender_menu.h) [BYTES seg7:0x1ae1] (M5 s5)
        if (world::wave_links().menu_refresh) world::wave_links().menu_refresh();
    }
    void vanished(int pool, int rec) override {
        world::run_vanish_end(pool, rec, world::flight_globals().now);  // [BYTES seg7:0x181e-0x19ff]
    }
};
WaveEntryHooks g_entry_hooks;

world::EntryContext entry_context() {
    world::EntryContext c{world::current().pools, world::current().ships, g_entries, *g_blit, shell::game_rng(),
                          world::frame_globals().entry_effects_running};
    c.size_level = world::current().size;
    c.ship_pool = world::current().roles.ships;
    c.player = world::current().player;
    c.window_dc = world::kDcWindow;
    c.hooks = &g_entry_hooks;
    return c;
}

// ---- the icon's crack and fragments (world/collide.h CrackPlan, FragmentPlan) (M4 s2 fixer)

std::array<world::DcId, 64> g_fragment_dc{};  // DGROUP:0x4e94 + 2r, pool-1 record r's picture
world::DcId g_cracks = world::kDcNone;        // "CRACKS" (DGROUP:0xb8b)
world::DcId g_piece = world::kDcNone;         // "piece" (DGROUP:0xb92)

// seg7:0x233c's two BitBlts onto the strip DC [BYTES seg7:0x23cf-0x24a1]. seg10:0x6d38 loads
// the graphic on each call; the port loads it once [DESIGN], and the amount != 0 path's
// seg10:0x6308(-1, -1, bitmap, -1) rescales a fresh load [BYTES seg7:0x23ea-0x23ff] (M4 s8 SIZE-SITES).
void icon_crack(const world::CrackPlan& p) {
    if (!ready()) return;
    if (g_cracks == world::kDcNone) g_cracks = g_blit->load_bitmap("CRACKS");
    world::DcId src = g_cracks;
    if (p.scaled && world::current().size != 1)
        src = world::rescale_bitmap(*g_blit, g_blit->load_bitmap("CRACKS"), world::current().size);
    const world::DcId strip = strip_dc();
    g_blit->bit_blt(strip, p.dest_x, p.dest_y, p.side, p.side, src, p.src_merge_x, 0, world::kRopMergePaint);
    g_blit->bit_blt(strip, p.dest_x, p.dest_y, p.side, p.side, src, p.src_and_x, 0, world::kRopSrcAnd);
    if (src != g_cracks) g_blit->delete_image(src);
}

// seg7:0x2768's CreateCompatibleBitmap(DGROUP:0x13dc, side, side) at DGROUP:0x4e94 + 2r [BYTES
// seg7:0x29ce-0x2a20]; the port drops the record's previous picture [DESIGN].
void fragment_bitmap(int r, std::int16_t side) {
    if (!ready() || r < 0 || r >= static_cast<int>(g_fragment_dc.size())) return;
    world::DcId& d = g_fragment_dc[static_cast<std::size_t>(r)];
    if (d != world::kDcNone) g_blit->delete_image(d);
    d = g_blit->create_image(side, side);
}

// seg7:0x2768's pictures [BYTES seg7:0x2a20-0x2c82]; "piece" goes through seg10:0x6308(-1, -1,
// piece, -1) [BYTES seg7:0x29d0-0x29e9] (M4 s8 SIZE-SITES).
void fragment_pictures(const world::FragmentPlan& p) {
    if (!ready()) return;
    if (g_piece == world::kDcNone) g_piece = g_blit->load_bitmap("piece");
    const world::DcId piece =
        world::current().size != 1 ? world::rescale_bitmap(*g_blit, g_blit->load_bitmap("piece"), world::current().size)
                                  : g_piece;
    const world::DcId strip = strip_dc();
    for (int q = 0; q < 4; ++q) {
        const int r = p.rec[static_cast<std::size_t>(q)];
        if (r < 0 || r >= static_cast<int>(g_fragment_dc.size())) continue;
        const world::DcId d = g_fragment_dc[static_cast<std::size_t>(r)];
        if (d == world::kDcNone) continue;
        g_blit->pat_blt(d, 0, 0, p.side, p.side, world::kBlackness);
        g_blit->bit_blt(d, p.piece_at, p.piece_at, p.piece, p.piece, piece, 0, 0, world::kRopSrcCopy);
        g_blit->bit_blt(d, p.quad_at, p.quad_at, p.quad, p.quad, strip, p.src_x[static_cast<std::size_t>(q)],
                        p.src_y[static_cast<std::size_t>(q)], world::kRopSrcCopy);
    }
    if (piece != g_piece) g_blit->delete_image(piece);
}

}  // namespace

std::vector<std::pair<int, int>> wave_visible() {
    std::vector<std::pair<int, int>> v;
    const int n = g_vis.count < 0 ? 0 : (g_vis.count > world::kVisibleMax ? world::kVisibleMax : g_vis.count);
    for (int k = 0; k < n; ++k)  // cbw of each byte [BYTES seg13:0x2271-0x2283]
        v.emplace_back(static_cast<std::int8_t>(g_vis.pool[static_cast<std::size_t>(k)]),
                       static_cast<std::int8_t>(g_vis.rec[static_cast<std::size_t>(k)]));
    return v;
}

std::int16_t g_tank_made_for = -1;  // DGROUP:0x17c0, the DGROUP:0x9214 of slot 4's image

bool roster_building() { return g_roster_building; }

namespace {

// seg10:0x39a8(1), image slot 5 (DGROUP:0x39f2): the logo strip the ambulance and the target
// picture draw their cells from (ambulance.cpp seg16:0xa2's head, hud/target.cpp). An empty slot
// gets the renderer's strip (ordinal 2 into a CreateCompatibleDC) and then seg10:0x6308(5, -1, -1,
// -1) at DGROUP:0x9156; a slot that holds an image returns at once, rescale included [BYTES
// seg10:0x39b2-0x39b7 seg10:0x39dc-0x3a12 seg10:0x3a15-0x3a24] (shell.md "Strip") (M4 s3 fixer,
// review M7; M4 s8 fixer, review H2).
void make_logo_strip() {
    if (!ready() || g_images[5] != world::kDcNone) return;
    gfx::ImagePtr logo = gfx::logo_strip(*g.gfx);
    if (!logo) return;
    g_images[5] = g_blit->bind(logo);
    world::rescale_image(*g_blit, g_images, 5, world::kDcNone, -1, world::current().size, world::current().small_rocks_aliased);
}

// seg10:0x464a, image slot 0 (DGROUP:0x39e8): BITMAP DEF built into the 16-heading sheet
// (gfx/def_sheet.h), then seg10:0x6308(0, -1, -1, -1) at DGROUP:0x9156 [BYTES seg10:0x464a-0x49d3]
// (M5 s5). Both callers find the slot empty (the load tests it, the rescale frees it).
void make_def_image() {
    if (!ready() || !g.store || g_images[0] != world::kDcNone) return;
    fmt::Dib def;
    try {
        def = g.store->bitmap("DEF", assets::kGraphicsDll);
    } catch (const std::exception& x) {
        todo_once(std::string("BITMAP DEF: ") + x.what(), "seg10:0x464a");
        return;
    }
    const gfx::DefSheetPixels px = gfx::def_sheet_pixels(def, gfx::kDefGap);
    if (px.w <= 0) return;
    g_images[0] = g_blit->create_image_from(px.w, px.h, px.px);
    std::int16_t small_rocks_aliased = 0;  // slot 0 never sets it
    world::rescale_image(*g_blit, g_images, 0, world::kDcNone, -1, world::current().size, small_rocks_aliased);
}

// seg10:0x58ce(1), image slot 0x16 (DGROUP:0x3a14): the nine virus cells (world/viruses.h
// build_virus_cells) [BYTES seg10:0x58ce-0x5b2f] (M5 s5).
void make_virus_cells() {
    if (ready()) world::build_virus_cells(*g_blit, g_images, enhance_word(), world::current().size);
}

}  // namespace

void load_wave_resources() {
    if (!ready()) return;
    // seg9:0x26f6's seg10:0x565a (the fuel tank, slot 4) and seg9:0x2733's seg10:0x42ee (the
    // pods, slot 0x1d) [BYTES seg9:0x26f6 seg9:0x2733] (M4 s3 FUEL).
    world::build_tank_image(*g_blit, g_images, world::current().meal, g_tank_made_for, world::current().size);
    world::build_pod_image(*g_blit, g_images, world::current().size);
    // seg9:0x2665's seg10:0x39a8(1), only while slot 12 (DGROUP:0x3a00) is empty, before the
    // smoke strip fills it [BYTES seg9:0x265c-0x266a].
    if (g_images[12] == world::kDcNone) make_logo_strip();
    // seg9:0x22b4's graphics chain: the rock images seg10:0x3a2e, the gate images seg10:0x3ea2
    // (seg9:0x26e5) and the wave's brushes [BYTES seg9:0x22b4 seg9:0x26e5] (M3 s4 fixer, review
    // H1).
    world::build_wave_images(world::current(), *g_blit, g_images, world::current().small_rocks_aliased, enhance_word(), world::current().size);
    // seg9:0x26a7-0x26b5: seg10:0x464a when DGROUP:0x932e != 0 and slot 0 is empty; seg9:0x2707-
    // 0x2710: seg10:0x58ce(1) when DGROUP:0x9418 != 0 (M5 s5). Each load runs them as well
    // (load_graphics below, world/hooks.h on_load_graphics); this call covers seg10:0x0's load
    // when it ran before the HUD's images were ready, and builds nothing twice (the slot-0 test,
    // seg10:0x58ce's own DGROUP:0x3a14 test with DGROUP:0x9130 = 0).
    if (world::current().pool2_units != 0 && g_images[0] == world::kDcNone) make_def_image();
    if (world::current().pools.in_use(world::kPool9) != 0) make_virus_cells();
    // seg10:0x4b2e's tail, the rope pens DGROUP:0x3b44 ... 0x3b4a, and seg9:0x2722's
    // seg10:0x561a, the hook sheet IGRAPHIC 180 into image slot 3 (world/tether.h) (M4 s7 TETHER).
    world::make_rope_pens(*g_blit, world::tether_state(world::current()));
    world::load_hook_sheet(*g_blit, g_images, world::current().pools, world::current().size, render_sheet);
    // seg11:0x0's radar part: DGROUP:0x90f0 = 1 on the port's surface (ADR 0007) [BYTES seg11:0xd].
    if (!g_radar.created()) {
        const world::BrushId metal = g_blit->bind_brush(metal_brush());
        g_radar.create(*g_blit, true, metal);
        app::log("hud: seg11:0x0 radar created (86 x 71, RADSHIP, 8 brushes)");
    }
}

namespace {

// ---- the Size change's drawing side (world/rescale.h RescaleHost) (M4 s8 integrate)

// Ship i's sheet slot 0x28 + i read back into the port's copy (world/player_sheet.h sheet_copy)
// after a pass that changed the slot's image: the copy stands for the slot's DC as drawn, which
// the flame strip seg10:0x5d3c and ordinal 15's cut read [DESIGN ADR 0016 decision 3].
void resync_sheet_copy(int i) {
    const world::SheetPixels* c = world::sheet_copy(world::current(), i);
    if (c == nullptr) return;
    const world::DcId dc = g_images[static_cast<std::size_t>(world::kShipImageSlotBase + i)];
    const std::shared_ptr<gfx::Surface> im = dc == world::kDcNone ? nullptr : g_blit->image(dc);
    if (!im || im->empty()) return;
    im->flush();
    world::SheetPixels px;
    px.w = im->width();
    px.h = im->height();
    px.source_height = c->source_height;
    px.index.resize(static_cast<std::size_t>(px.w) * px.h);
    for (int y = 0; y < px.h; ++y)
        for (int x = 0; x < px.w; ++x) px.index[static_cast<std::size_t>(y) * px.w + x] = im->at(x, y);
    world::set_sheet_copy(world::current(), i, px);
}

// The "Resizing graphics" dialog DGROUP:0x934c: CreateDialog(ENG_LANG.DLL, DIALOG 101, main,
// seg9:0x90fe), whose WM_INITDIALOG with DGROUP:0x9518 = 1 puts string 2269 into control 114 and
// centres it on the screen [BYTES seg10:0x9a76-0x9a9a] [BYTES ENG_LANG.DLL DIALOG 101] [BYTES
// ENG_LANG.DLL STRING 142] id 2269. Nothing pumps messages before the pass ends, as in the
// original, so it may stay unpainted.
HWND g_resize_dialog = nullptr;

INT_PTR CALLBACK resize_dialog_proc(HWND h, UINT msg, WPARAM, LPARAM) {
    if (msg != WM_INITDIALOG) return FALSE;
    std::string text;
    try {
        if (g.store) text = g.store->find_string(2269).value_or("");
    } catch (const std::exception&) {
    }
    SetDlgItemTextA(h, 114, text.c_str());
    RECT r{};
    GetWindowRect(h, &r);
    const int x = (GetSystemMetrics(SM_CXSCREEN) - (r.right - r.left)) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - (r.bottom - r.top)) / 2;
    SetWindowPos(h, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return TRUE;
}

class ProgramRescaleHost final : public world::RescaleHost {
public:
    world::Blitter* blitter() override { return ready() ? g_blit.get() : nullptr; }
    world::ImageSlotTable* images() override { return &g_images; }
    std::int16_t screen_state() override { return static_cast<std::int16_t>(g.game.state()); }  // DGROUP:0x90f4
    std::int16_t enhance() override { return enhance_word(); }                                 // DGROUP:0x8fe8
    // DGROUP:0x103c = 1 (world/update.h FrameGlobals::size_reread).
    void set_size_reread() override { world::frame_globals().size_reread = 1; }
    void beep() override { MessageBeep(0); }  // [BYTES seg10:0x9a6c-0x9a6e]
    bool open_dialog() override {
        if (!g.store) return false;
        try {
            const std::vector<std::uint8_t> t = g.store->dialog_template(101, {}, DS_NOFAILCREATE);
            g_resize_dialog = CreateDialogIndirectParamW(g.instance, reinterpret_cast<const DLGTEMPLATE*>(t.data()),
                                                         g.main, resize_dialog_proc, 0);
        } catch (const std::exception& x) {
            app::log(std::string("hud: the Resizing graphics dialog: ") + x.what());
            g_resize_dialog = nullptr;
        }
        return g_resize_dialog != nullptr;
    }
    void close_dialog() override {  // [BYTES seg10:0xa0c6-0xa0d0]
        g.hud_dirty = false;  // DGROUP:0x8f64
        if (g_resize_dialog) DestroyWindow(g_resize_dialog);
        g_resize_dialog = nullptr;
    }
    void post_main(std::uint32_t msg) override {
        if (!app::post(static_cast<UINT>(msg))) app::log("hud: the rescale's post failed");
    }
    void write_ini(const char* key, int value) override { app::ini_set_int(key, value); }  // [BYTES seg10:0xa07b-0xa0ba]
    int ini_size() override { return g.ini ? g.ini->get_int(settings::kGameSection, "Size", 1) : 1; }  // [BYTES seg10:0x7fa0]
    void images_changed() override {
        // The strip DC DGROUP:0x3a02 is slot 13 (strip_dc keeps g_draw.strip_dc), the gate DC and
        // the exit sign follow slot 1 and Size (rock_images.h refresh_wave_graphics), and each
        // sheet copy its slot's image. DGROUP:0x3a38 is read from the table at every frame
        // (draw_context) [DESIGN ADR 0016 decision 3].
        g_draw.strip_dc = g_images[world::kIconStripSlot];
        if (!ready()) return;
        world::refresh_wave_graphics(*g_blit, g_images, world::wave_graphics(world::current()), world::current().size);
        for (int i = 0; i < world::kShipCount; ++i) resync_sheet_copy(i);
    }
    // After the load's seg10:0x522(1) (world/rescale.h load_size_reread): the strip binding goes,
    // so strip_dc() binds the briefing's new strip into slot 13, and the gate DC and the sheet
    // copies follow the empty table [DESIGN ADR 0016 decision 3] (M4 s8 fixer, review H1).
    void slots_freed() override {
        g_strip = nullptr;
        g_draw.strip_dc = world::kDcNone;
        images_changed();
    }
    void todo(const std::string& what, const char* address) override { todo_once(what, address); }
    world::DcId* fragment_word(int i) override {  // DGROUP:0x4e94 + 2i
        return i >= 0 && i < static_cast<int>(g_fragment_dc.size()) ? &g_fragment_dc[static_cast<std::size_t>(i)]
                                                                      : nullptr;
    }
    // seg10:0x5c42 after slot 0x22's free: the strip DGROUP:0x3a2c made again at f =
    // gfx::flame_cell(Size) [BYTES seg10:0x5c4f-0x5cf2 seg10:0x9b95].
    void flame_cells() override {
        world::FlameStrip& st = world::flame_strip(world::current());
        if (st.dc != world::kDcNone && g_blit) g_blit->delete_image(st.dc);
        st.dc = world::kDcNone;
        st.w = st.h = 0;  // the free: seg10:0x5c42 makes it again
        world::flame_strip_create(st, gfx::flame_cell(world::current().size));
    }
    // seg14:0x11a8(i) into the freed slot 0x28 + i at the new Size with `Quick` 0 [BYTES
    // seg10:0x9e0d-0x9e15]: ship i's kept request (player_sheet.h sheet_request) with the new
    // `sel`, scale flag and Size, DGROUP:0x95a6 = 0 in a wave (globals.md), the object's or the
    // roster's side and gap [BYTES seg14:0x12f5-0x134d] and the weapon images [BYTES
    // seg14:0x13f3-0x1425]. The port renders the player's sheet only; another ship logs once (M5).
    void ship_sheet(int i) override {
        world::World& wd = world::current();
        const world::SheetRequest* rq = world::sheet_request(wd, i);
        if (!ready() || rq == nullptr || i < 0 || i >= world::kShipCount || wd.pools.records(wd.roles.ships) <= i) {
            todo_once("seg14:0x11a8 for a ship without a sheet request", "seg10:0x9e10");
            return;
        }
        world::SheetRequest req = *rq;
        req.sel = world::sheet_sel(world::quick_word(wd), g.game.state(), wd.frames, i, wd.player);
        req.scale = world::sheet_scale_flag(wd.size, 0, req.sel);
        req.size_level = wd.size;
        req.shp_loaded = false;
        world::ShipRecord& s = wd.ship(i);
        world::ObjectRecord& o = wd.ship_object(i);
        const world::SheetBuild b = world::build_ship_sheet(wd, *g_blit, g_images, s, i, req, render_sheet);
        if (b.rendered) {
            if (b.to_object) {
                o.size = b.side;
                o.gap = b.gap;
            } else if (s.roster_index >= 0 && static_cast<std::size_t>(s.roster_index) < wd.roster.size()) {
                world::RosterRecord& r = wd.roster[static_cast<std::size_t>(s.roster_index)];
                r.size = static_cast<std::uint8_t>(b.side);
                r.gap = static_cast<std::uint8_t>(b.gap);
            }
            if (i == wd.player) g_last_build = b;
            // The slot's last build for the next placement's kept path and the tail's height
            // and flame (ship_entry.h) [DESIGN] (M5 s3 integrate, ENTRY binding 11).
            world::set_last_build(wd, i, b);
        }
        world::build_weapon_sheets(wd, *g_blit, g_images, wd.pools, world::missile_state(wd).words, s,
                                   world::weapon_sheet_sel(world::quick_word(wd), g.game.state(), wd.frames), wd.size,
                                   render_sheet, anim4_sheet);
        app::log("hud: seg10:0x9a2a's seg14:0x11a8 for ship " + std::to_string(i) + " at Size " +
                 std::to_string(wd.size) + ": " + (b.rendered ? "rendered" : "none"));
    }
    // seg8:0x2cd8(i, wing) with DGROUP:0x92e4 = 1 (World::restored, set by the caller): the head
    // (damage.h wing_tear_head) in a wave, where DGROUP:0x95a6 = 0, so design +0x3c is
    // recomputed, no taunts, and ordinal 15 with flag 0, so no debris and no sound [BYTES
    // seg8:0x2cea-0x2d27 seg8:0x2d96 seg8:0x343d-0x3482] (O5).
    void wing_cut(int i, int wing) override {
        world::World& wd = world::current();
        if (i < 0 || i >= world::kShipCount || wd.pools.records(wd.roles.ships) <= i) return;
        world::ShipRecord& S = wd.ship(i);
        const int cut = world::wing_tear_head(wd, S, wing, world::flight_globals().now, 0, wd.size);
        const world::ObjectRecord& o = wd.ship_object(i);
        world::wing_cut_ship(wd, g_blit.get(), &g_images, i, cut != 0, o.size,
                             world::design_words(wd, S.design_index).wing_band, o.gap, o.frame, false);
    }
    void weapon_image(int wpn) override { hud::weapon_image(wpn); }  // seg10:0x533a [BYTES seg10:0x9f28]
    std::int16_t hazard_image(std::int16_t b, std::int16_t a, std::int16_t key, int fan, int cls,
                              std::int16_t keep) override {  // seg10:0x18b0 [BYTES seg10:0x9eba]
        if (!ready()) return keep;
        world::HazardImageRequest r;
        r.graphic_b = b;
        r.graphic_a = a;
        r.image_key = key;
        r.fan = fan != 0;
        r.cls = static_cast<std::int16_t>(cls);
        return hud::hazard_image(world::current(), r).value_or(keep);
    }
    // ---- seg10:0x9568's builders after their slots' free, at Size 1 [BYTES seg10:0x9572-0x9668]
    void gate_images() override {
        if (ready()) world::build_gate_images(*g_blit, g_images, world::wave_graphics(world::current()), world::current().size);
    }
    // seg10:0x58ce(1), slot 0x16, the virus cells (world/viruses.h) [BYTES seg10:0x959d]; the
    // rescale freed the slot just before (the intro keeps its logo cells in its own canvas,
    // intro/intro.h kCredits) (M5 s5).
    void logo_cells() override { make_virus_cells(); }
    // seg10:0x464a, slot 0, the DEF sheet [BYTES seg10:0x9644-0x9651] (M5 s5).
    void def_image() override { make_def_image(); }
    void tank_image() override {
        if (ready())
            world::build_tank_image(*g_blit, g_images, world::current().meal, g_tank_made_for, world::current().size);
    }
    void smoke_image() override {
        if (ready()) world::build_smoke_image(*g_blit, g_images, world::current().size);
    }
    void logo_strip() override { make_logo_strip(); }  // seg10:0x39a8(1), slot 5
    void rock_images() override {
        if (ready()) world::build_rock_images(*g_blit, g_images, world::current().small_rocks_aliased, world::current().size);
    }
    void effect_images() override {
        if (ready()) world::build_effect_images(*g_blit, g_images, enhance_word(), world::current().size);
    }
    void pod_image() override {
        if (ready()) world::build_pod_image(*g_blit, g_images, world::current().size);
    }
    void hook_sheet() override {
        if (ready())
            world::load_hook_sheet(*g_blit, g_images, world::current().pools, world::current().size, render_sheet);
    }
    // The rest of the reload path [BYTES seg10:0x9f68-0x9fd7]: seg10:0x5b30's strip unscaled, bound
    // as slot 13 (strip_dc), then seg9:0x94ba and seg7:0x233c(0, i, 0) on the program's World.
    void icon_strip() override {
        world::rebuild_icon_strip();
        if (ready()) strip_dc();
    }
    void icon_overlays() override { world::program_icon_overlays(); }
    void icon_crack(int i) override { world::program_icon_crack(i); }
    // ---- the design-word tail [BYTES seg10:0x9fd9-0xa078]
    std::int16_t* flame_radius_of(int n) override {
        return n >= 0 && n < world::kShipCount ? &g_flame_radius[static_cast<std::size_t>(n)] : nullptr;
    }
    void barrel_table(int n) override {  // seg10:0x1502(n) (shots.h fill_muzzles_twin)
        world::fill_muzzles_twin(world::shot_state(world::current()), n, world::design_words_from_world(world::current(), n));
    }
    // seg10:0x5d3c(i) from ship i's sheet as drawn, with design +0x2a and +0x04 (seg10:0x16ba)
    // [BYTES seg10:0x5d3c-0x6263 seg10:0x5e30]; the flame bitmap seg10:0x7032 at the new Size
    // [BYTES seg10:0x7071-0x708f]. The flame words of ship i's design are the design fill's
    // (ship_entry.h design_sheet_source), the player's design records without one (M5 s3
    // integrate).
    void flame_strip(int i) override {
        world::World& wd = world::current();
        if (!ready()) return;
        if (i < 0 || i >= world::kShipCount || wd.pools.records(wd.roles.ships) <= i) return;
        const world::SheetPixels* c = world::sheet_copy(wd, i);
        if (c == nullptr) return;
        const world::ShipRecord& s = wd.ship(i);
        const world::ObjectRecord& o = wd.ship_object(i);
        const int n = s.design_index;
        if (n < 0 || n >= world::kShipCount) return;
        world::FlameDesign fd;
        if (const world::DesignSheetSource* src = world::design_sheet_source(wd, n)) {
            fd = src->flame;
        } else {
            fmt::ShipRecord shp;
            fmt::BodyRecord body;
            if (i != wd.player || !player_design_records(shp, body)) return;
            fd = world::flame_design(shp.flags, body.flags, body.byte_19);
        }
        try {
            const int f = gfx::flame_cell(wd.size);
            const gfx::FlameHeadings fh = gfx::flame_headings(
                gfx::rescaled_flame_bitmap(
                    gfx::flame_bitmap_for(g.store->sprite(gfx::kFlameGraphic), g.gfx->palettes(), g.gfx->palette()),
                    wd.size),
                f);
            if (!fh.ok()) return;
            world::FlameStrip& st = world::flame_strip(wd);
            world::flame_strip_create(st, fh.f);
            const world::FlameAnchors a =
                world::flame_anchors(world::design_words(wd, n).cell_side, g_flame_radius[static_cast<std::size_t>(n)], wd.size);
            world::build_flame_strip(st, fh, i, *c, o.size, o.gap, fd, a, s.has_flame);
            world::upload_flame_strip(*g_blit, st);
        } catch (const std::exception& x) {
            app::log(std::string("hud: the rescale's flame strip: ") + x.what());
        }
    }
};
ProgramRescaleHost g_rescale;

}  // namespace

void release_wave() { g_blit.reset(); }

void install_wave(app::App& app) {
    g_blit = std::make_unique<world::GdiBlitter>(world::current(), *app.gfx);
    // seg10:0x9a2a and seg10:0x7f88's drawing side (M4 s8 integrate).
    world::set_rescale_host(&g_rescale);
    // The gate test's list DGROUP:0x507c / 0x50e0 is the program's one visibility list (M3 s4
    // fixer, review M7: a static, never a caller's local).
    world::set_last_visibility(world::current(), &g_vis);
    world::WaveLinks& l = world::wave_links();
    l.draw_sprite = draw_sprite;
    l.player_sprite = player_sprite;
    l.dissolve = dissolve;
    l.visibility = visibility;
    l.radar_refresh = radar_refresh;
    l.fuel_mass = fuel_mass;
    // seg11:0x894 at the pass's step 1: the red button of C's reading [OPEN Turn follow-up,
    // Red button].
    l.turn_followup = [] {
        if (Hud* h = hud()) h->panels().button();
    };
    // SelectClipRgn(DGROUP:0x13dc, DGROUP:0x12) [BYTES seg7:0x842-0x84a]: the play rectangle
    // of seg2:0xca4 (shell::clip_rect) for the wave's blits.
    l.select_clip = [] {
        if (!g_blit) return;
        const shell::Rect& r = g.clip.play;
        g_blit->set_window_clip(world::rect16(r.left, r.top, r.right, r.bottom));
    };
    l.direction_mark = [](int d) {
        if (Hud* h = hud()) h->info().update_mark(d);  // seg13:0x24aa(d)
    };
    // ---- M4 s1 fixer: the stage's links into the HUD
    // The image table DGROUP:0x39e8 for the effects, the burnt sheet and the debris.
    l.images = []() -> const world::ImageSlotTable* { return &g_images; };
    // seg7:0x119c(2, 0) at the speed or message display's end [BYTES seg7:0xbe3-0xbe7].
    l.info_target = [] { switch_info_mode(2); };
    // ---- M4 s3 FUEL: the small movers' drawing and the ship systems
    world::SmallMoverLinks& sm = world::small_mover_links(world::current());
    sm.images = []() -> const world::ImageSlotTable* { return &g_images; };
    sm.fragment_has_bitmap = [](int r) {  // DGROUP:0x4e94 + 2r != 0 [BYTES seg7:0x3336]
        return r >= 0 && r < static_cast<int>(g_fragment_dc.size()) &&
               g_fragment_dc[static_cast<std::size_t>(r)] != world::kDcNone;
    };
    // SelectObject(DGROUP:0x9288, DGROUP:0x4e94[r]) and seg8:0xb76(h, 3, DGROUP:0x9288, 0): the
    // port's fragment image is its own DC [DESIGN ADR 0013] [BYTES seg7:0x333d-0x3388].
    sm.draw_fragment = [](std::int16_t pr, int r) {
        if (!ready() || r < 0 || r >= static_cast<int>(g_fragment_dc.size())) return;
        world::SpriteGlobals sg = sprite_globals();
        world::draw_sprite(world::current().pools, pr, 3, g_fragment_dc[static_cast<std::size_t>(r)], 0, sg, world::flight_to_point16,
                           *g_blit);
        after_draw(sg);
    };
    world::set_systems_host(world::current(), &g_systems);
    {
        auto& gh = app.game.hooks();
        auto prev_route = gh.route_input;
        gh.route_input = [prev_route](shell::GameState& st, const shell::Input& in) {
            if (caps_key(st, in)) return;
            if (prev_route) prev_route(st, in);
        };
    }
    // seg3:0x6ec from the collisions and the damage (hud/messages.h).
    world::collide_links().message = [](int ship, int pool, int rec, int code) {
        post_message(ship, pool, rec, code);
    };
    // The gate exit's and the vanish's entry effect, and the wave end's calls into the HUD and
    // the shell (world/hooks.h WaveEndLinks).
    world::set_entry_context([] { return entry_context(); });
    world::WaveEndLinks& e = world::wave_end_links();
    e.close_hud = [] { close(); };  // seg11:0x2f0
    // seg13:0x65f2(1): seg13:0x5850, seg7:0x63f2 and seg13:0x6362, the watch window, the IS_ICON
    // column and IS_SMART [BYTES seg13:0x669b] (hud/watch.h watch_windows; M5 s4 integrate, WATCH
    // binding 7).
    e.close_watch_windows = [] { (void)watch_windows(1); };
    e.message = [](int ship, int id) { post_message(ship, 7, 0, id); };  // seg3:0x6ec(ship, 7, 0, id)
    // seg7:0x65aa(pool, rec) of the vanish (seg7:0x18c5) and the other world callers (M4 s2
    // DISPLAY).
    e.refresh_object = [](int pool, int rec) { refresh_object(pool, rec); };
    // seg16:0x68d6(main, 2328, 2329) at seg7:0x6c8 [BYTES seg7:0x6c8 seg16:0x68ed seg16:0x6904
    // seg16:0x691b].
    e.history_box = [] { app::message_box_ids(g.main, 2328, 2329); };
    // ---- M4 s2 fixer: the stage's links
    l.pictures = [] { pictures_tick(); };  // seg13:0x675e's HUD part at the ship mover's head
    world::CollideLinks& cl = world::collide_links();
    cl.icon_crack = icon_crack;
    // The icon effects' images: slots 14 + i and 32 of g_images (hud/icon_images.h) (M4 s5 ICONS).
    install_icon_images(world::current(), *g_blit, g_images, [] { return strip_dc(); }, icon_crack,
                        [] { return ready(); },
                        [](const std::string& what, const char* address) { todo_once(what, address); },
                        [](world::DcId d) {  // seg9:0x5dae's new DC (M4 s8 SIZE-SITES)
                            g_draw.strip_dc = d;
                            g_images[world::kIconStripSlot] = d;
                        });
    cl.fragment_bitmap = fragment_bitmap;
    cl.fragment_pictures = fragment_pictures;
    // DGROUP:0x4e94 + 2r for seg7:0x2e02's break-up source (world/effects.h EffectLinks) (M4 s5 EFFECTS).
    world::effect_links(world::current()).fragment_dc = [](int r) {
        return r >= 0 && r < static_cast<int>(g_fragment_dc.size()) ? g_fragment_dc[static_cast<std::size_t>(r)]
                                                                     : world::kDcNone;
    };
    set_fragment_images([](int k) -> gfx::ImagePtr {
        if (!g_blit || k < 0 || k >= static_cast<int>(g_fragment_dc.size())) return nullptr;
        const world::DcId d = g_fragment_dc[static_cast<std::size_t>(k)];
        return d == world::kDcNone ? nullptr : g_blit->image(d);
    });
    // The launcher's PostMessage(DGROUP:0xa7e, WM_PAINT) [BYTES seg11:0x7e9a-0x7ea6].
    world::missile_links(world::current()).paint_weapons = [] { weapon_panel_repaint(); };
    // seg11:0x9146-0x9347: slot 0x39's fruit, the graphic's bmHeight back to seg11:0x9078
    // (world/wildcard.h) (M4 s7 FUEL).
    world::wildcard_links(world::current()).fruit_image = [](int id) -> std::int16_t {
        if (!ready()) return 0;
        const world::DcId graphic = g_blit->load_graphic(id, 0, -1);  // seg10:0x6c02(id, 0, -1)
        int h = 0;
        if (graphic != world::kDcNone)
            if (const std::shared_ptr<gfx::Surface> im = g_blit->image(graphic)) h = im->height();
        world::render_fruit_image(*g_blit, g_images, graphic, h);
        // seg11:0x9347's seg10:0x6308(DGROUP:0x37c0 = 0x39, -1, -1, -1) (M4 s8 SIZE-SITES).
        std::int16_t small_rocks_aliased = 0;
        world::rescale_image(*g_blit, g_images, 0x39, world::kDcNone, -1, world::current().size, small_rocks_aliased);
        return static_cast<std::int16_t>(h);
    };
    // seg12:0x6d64's seg10:0x533a (world/weapon_load.h) (M4 s5 WEAPONS).
    world::set_weapon_image(world::current(), weapon_image);
    Links& k = links();
    // seg11:0xac86 on the program's World (Z / Enter, hooks.cpp weapon_keys): the flight role's
    // globals with the clock of the key's message.
    k.weapon_system = [] {
        world::WaveGlobals& fg = world::flight_globals();
        fg.now = g.game.now();
        world::fire_weapon_system(world::current(), fg, shell::game_rng());
    };
    // W(w)-4, the slot seg10:0x533a wrote (MissileState::words).
    k.weapon_sheet_slot = [](int wpn) { return int{world::missile_state(world::current()).words.word(wpn, world::ww::kSlot)}; };
    // DGROUP:0x9604 and DGROUP:0x9602, the capture's words (messages 0x55 / 0x56).
    k.capture_value = [] { return int{world::current().capture_value}; };
    k.capture_defenders = [] { return int{world::current().capture_defenders}; };
    // DGROUP:0x57c3 + 0x23·rec + i and DGROUP:0x6038 + 2k, the shatter's (World).
    k.fragment_index = [](int rec, int i) {
        return rec >= 0 && rec < world::kIconRecords && i >= 0 && i < 4
                   ? int{world::current().icons[static_cast<std::size_t>(rec)].fragment[static_cast<std::size_t>(i)]}
                   : -1;
    };
    k.fragment_parent = [](int f) {
        const auto& icons = world::current().fragment_icon;
        return f >= 0 && f < static_cast<int>(icons.size()) ? int{icons[static_cast<std::size_t>(f)]}
                                                                         : -1;
    };
    k.radar = [] {
        if (ready() && g_radar.created()) g_radar.repaint(radar_inputs(), *g_blit);  // seg11:0x33cc
    };
    k.radar_centre = [] { g_radar.set_centre(); };
    k.scroll_pos = [] { return scroll_pos_of(g_radar.zoom); };
    k.vscroll = [](int code, int pos) {
        if (ready() && g_radar.created()) g_radar.scroll(code, pos, radar_inputs(), *g_blit);
    };
    k.zoom_changed = [](std::int32_t z) {
        if (ready() && g_radar.created())
            g_radar.zoom_changed(z, radar_inputs(), *g_blit);
        else
            g_radar.zoom = z;
    };
    k.blink = [] { return g_status.blink != 0; };
    // seg7:0x11cc: the player's (+0x00, +0x02) = (W / 2, H / 2) [BYTES seg7:0x11e8 seg7:0x11fc].
    k.pin_player = [] {
        if (world::current().pools.records(world::current().roles.ships) <= world::current().player) return;
        const world::ScreenPoint p = world::pinned_player(world::flight_view());
        world::ObjectRecord& o = world::current().ship_object(world::current().player);
        o.scr_x = p.x;
        o.scr_y = p.y;
    };
    k.draw_player = player_sprite;
    // The frame host's calls into the sprite side (world/player_sheet.h SpriteLinks): the
    // entry seg7:0x1d0c's seg12:0x2556(14, i) and seg7:0x13b2(2, 14, i) [BYTES seg7:0x1e7f],
    // and the frame's seg7:0x158e [BYTES seg7:0x118a] (M5 s1 SPRITE).
    // The ambulance's buffer, materialise and pick-up composite (world/ambulance.h
    // AmbulanceLinks): seg12:0x2556, seg12:0x26a4 and seg7:0x13b2 through the entry effect as the
    // ship's entry uses them, and seg13:0x3d40 (world/draw.h pickup_composite) (M4 s3 fixer,
    // review M7).
    world::AmbulanceLinks& al = world::ambulance_links(world::current());
    al.buffer = [](int pool, int rec) {
        if (!ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer(c, pool, rec);
    };
    al.buffer_free = [](int pool, int rec) {
        if (!ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer_free(c, pool, rec);
    };
    al.effect = [](int mode, int pool, int rec) {
        if (!ready()) return;
        world::EntryContext c = entry_context();
        world::entry_start(c, static_cast<std::uint8_t>(mode), pool, rec);
    };
    al.composite = [](std::int16_t den, std::int16_t num, int o_rec, int o_pool, int s_rec, int s_pool) {
        if (!ready()) return;
        world::DrawContext c = draw_context();
        world::pickup_composite(c, den, num, o_rec, o_pool, s_rec, s_pool);
        after_draw(c.g.sprite);
    };
    world::SpriteLinks& sl = world::sprite_links(world::current());
    // The program's sheet side (world/player_sheet.h): the image table, ordinal 2, ordinal 17,
    // seg10:0x4412 and the todo log, for the rebuild after a visit, the shield's quick cells and
    // the restore re-cut (M4 s5 SHEET).
    sl.images = []() -> world::ImageSlotTable* { return &g_images; };
    sl.render = render_sheet;
    sl.quick = render_quick;
    sl.anim4 = anim4_sheet;
    sl.todo = [](const std::string& what, const char* address) { todo_once(what, address); };
    sl.ship_entered = [](int ship) {
        if (!ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer(c, world::current().roles.ships, ship);
        world::entry_start(c, 2, world::current().roles.ships, ship);
    };
    sl.entry_step = [] {
        if (!ready()) return;
        world::EntryContext c = entry_context();
        world::entry_step(c);
    };
    // seg11:0xb105 to the end of seg11:0xb09c(i, on): the flame pastes into the sheet DC
    // DGROUP:0x39e8[0x28 + i] (world/player_sheet.h ship_flame_tail); the caller's seg13:0x6716
    // redraws [BYTES seg11:0xb105-0xb302] (M5 s2 FLAME).
    sl.flame_tail = [](int on, int ship) {
        world::World& wd = world::current();
        if (!ready() || ship < 0 || ship >= world::kShipCount || wd.pools.records(wd.roles.ships) <= ship) return;
        world::ship_flame_tail(wd, *g_blit, g_images, ship, on, wd.ship(ship), wd.ship_object(ship));
    };
    g_radar.set_scroll_pos = [](int pos) { set_scroll_pos(pos); };
    world::set_zoom_source([] { return g_radar.zoom; });
    // seg9:0x60bc's tail: seg11:0x3cc2(player), whose full repaint seeds rand() [BYTES
    // seg9:0x6320 seg11:0x3e48 seg11:0xb22]. DGROUP:0x8f64 = (seg13:0x65f2(0) != 0) after it is
    // [OPEN]: the port leaves the repaint flag as it is.
    // The image table DGROUP:0x39e8 for the briefing's phase 11 (world.h slot_image): the image
    // behind slot n on the blitter, the ships' sheets 0x28 + i among them [BYTES
    // seg17:0x2109-0x211a] (M5 s2 BRIEFING).
    world::set_slot_images(world::current(), [](int slot) -> std::shared_ptr<gfx::Surface> {
        if (!g_blit || slot < 0 || slot >= world::kImageSlots) return nullptr;
        const world::DcId dc = g_images[static_cast<std::size_t>(slot)];
        return dc == world::kDcNone ? nullptr : g_blit->image(dc);
    });
    // seg9:0x6624's seg14:0x0(-1) at the briefing entry builds the sheets, under world.md Ship
    // sheets' Path tests (C067), and the flame strip (seg16:0x3784 -> seg16:0x3468 ->
    // seg14:0x11a8, seg14:0xc7e) [BYTES seg9:0x688a seg14:0xd32 seg16:0x362b] (M5 s2 BRIEFING). Nothing rebuilds them at the wave start, so phase 11's
    // flame pastes stay in the sheet [BYTES seg9:0x60bc] (s2-briefing.md, "Flame pastes").
    world::on_briefing_placement([](world::World& wd) {
        refresh_player_design();
        // seg14:0x11a8 for the player (M5 s1 SPRITE) when the placement ran the player-only
        // set-up; seg14:0x0(-1) on the RosterHost built every ship's sheet (M5 s3 integrate).
        if (!world::roster_placed()) build_player_sheet(wd);
    });
    // The load seg9:0x22b4's DEF sheet and virus cells inside each load, the briefing entry's at
    // seg9:0x5d3c included, with the generator's DGROUP:0x932e (before seg9:0x5e64's rewrite) and
    // DGROUP:0x9418: the briefing's virus page (phase 6, slot 0x16) and defenders page (phase 7,
    // slot 0) find them built [BYTES seg9:0x26a7-0x26b5 seg9:0x2707-0x2710 seg9:0x5d3c
    // seg17:0x1c98-0x1cde seg17:0x1a19] (M5 s5 fixer, review M1).
    world::on_load_graphics([](world::World& wd) {
        if (wd.pool2_units != 0 && g_images[0] == world::kDcNone) make_def_image();
        if (wd.pools.in_use(world::kPool9) != 0) make_virus_cells();
    });
    // The placement's hazard pictures: seg10:0x18b0, seg10:0x533a and seg10:0x1dd8 (world/hooks.h
    // on_hazard_images) [BYTES seg9:0x1c18-0x1c54 seg9:0x1e54] (M5 s6 IMAGES).
    world::on_hazard_images(
        [](world::World& wd, const world::HazardImageRequest& r) { return hazard_image(wd, r); },
        [](int wpn) { weapon_image(wpn); },  // seg10:0x533a [BYTES seg9:0x1c4f]
        [](world::World& wd) {
            if (ready()) world::evict_hazard_images(*g_blit, g_images, wd.hazard_keys, wd.classes, wd.hazard_class);
        });
    // seg14:0x0(mode) on the program's RosterHost (world/hooks.h on_roster_build) (M5 s3 integrate).
    world::on_roster_build([](world::World& wd, int mode) { roster_build(wd, mode); });
    // seg13:0xae68's seg14:0x3eda / seg14:0x0(kind or team) / seg14:0x4074 (world/callin.h, M5 s3
    // integrate, ENTRY binding 1).
    world::callin_links(world::current()).build_roster = [](int mode) { roster_build(world::current(), mode); };
    // seg8:0x0's pan: PatBlt BLACKNESS over the player's last cell, seg7:0x11cc and seg7:0x1208
    // (world/shift.h ShiftLinks) [BYTES seg8:0x10c-0x123 seg8:0x130 seg8:0x16b] (M5 s3 integrate,
    // ENTRY binding 1; the HUD's calls are bound in src/hud/hooks.cpp).
    world::ShiftLinks& shl = world::shift_links(world::current());
    shl.black_cell = [](int x, int y, int cw, int ch) {
        if (g_blit) g_blit->pat_blt(world::kDcWindow, x, y, cw, ch, world::kBlackness);
    };
    shl.pin_player = k.pin_player;
    shl.draw_player = player_sprite;
    world::on_wave_start([](world::World& wd) {
        refresh_player_design();  // the design words the panels read (M3 stage 4)
        clear_entries(g_entries);  // [DESIGN] (world/entry_effect.h)
        if (ready()) world::refresh_shot_brushes(wd, *g_blit);  // the shot and star brushes [DESIGN ADR 0007]
        // seg9:0x695e-0x6963: seg11:0xae94 and seg11:0x2f8c (the weapon picture), only when the
        // placement saw DGROUP:0x91f8 = 1 or DGROUP:0x92e4 != 0 (World::picture_due) [BYTES
        // seg9:0x6951-0x695c] (M3 s4 fixer, review M6); seg11:0xae94 as core.md "The ship
        // between waves", Weapon picture, reads it [BYTES seg11:0xae9e-0xaec0].
        if (wd.picture_due) {
            // seg11:0xae94: unless DGROUP:0x92e4 != 0, slot 1 when byte +0xcb > 1, else 0
            // (hud/weapons.h wave_start_slot) (M4 s2 DISPLAY).
            if (wd.player >= 0 && wd.player < world::kShipCount) {
                world::ShipRecord& r = wd.ship(wd.player);
                r.weapon_slot = static_cast<std::int16_t>(wave_start_slot(r.weapon_slot, r.slots, wd.restored));
            }
            weapon_picture_refresh();
        }
        wave_start();
        // seg11:0x3e48-0x3e5f: seg13:0x65f2(0) after the repaint, whose column part posts 0x9aa
        // when IconWnd is set and the column does not exist (the IS_ICON column, M3 stage 4),
        // and DGROUP:0x8f64 = 1 when it posted, else 0 [BYTES seg11:0x3e4d seg11:0x3e57
        // seg11:0x3e5f seg13:0x66af-0x66ca]. The column's creation reactivates main, whose erase
        // the port follows with a second repaint, so the full status display stands from the
        // first frame (icon_column_win32.cpp) [ORACLE win98-0001] [DESIGN ADR 0013 decision 3].
        // seg13:0x65f2(0) also posts 0x9b4 for SmWnd without an IS_SMART window [BYTES
        // seg13:0x66d4] (hud/watch.h watch_windows; M5 s4 integrate, WATCH binding 7).
        Hud* h = hud();
        const bool repainted = h && h->lamp_repaint(wd.player);
        if (repainted) g.hud_dirty = watch_windows(0) != 0;
        app::log(std::string("hud: seg11:0x3cc2 at the wave start: ") +
                 (h ? (repainted ? "repaint, seg13:0x65f2(0)" : "DGROUP:0x951a set") : "no HUD"));
    });
}

}  // namespace is::hud
#endif
