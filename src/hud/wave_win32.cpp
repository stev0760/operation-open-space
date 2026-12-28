// The wave's integration (M3 s2 fixer, the review's H2): the calls of the wave pass and frame
// (src/world/update.h through flight_hooks.h WaveLinks) reach the drawing of src/world
// (draw.h, sprite.h, visibility.h, rock_images.h), the radar (hud/radar.h), the status tick
// (hud/status.h) and the HUD (hud/program.h); the HUD's slots (links()) reach the radar and the
// player's sprite; the wave start runs seg11:0x3cc2. One GdiBlitter draws on the surface, the
// window DC DGROUP:0x13dc (ADR 0013 decision 1). What it keeps is in wave_drawing_win32.h; the sheets
// and pictures it draws from (ship_sheets_win32.cpp), the roster's host (roster_host_win32.cpp) and
// the Size change's host (rescale_host_win32.cpp) stand beside it. Win32 only.
#ifdef _WIN32
#include "hud/wave_win32.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "app/app.h"
#include "app/sound.h"
#include "app/store_string.h"
#include "app/todo_once.h"
#include "gfx/gfx.h"
#include "gfx/surface.h"
#include "hud/icon_images.h"
#include "hud/program_win32.h"
#include "hud/radar.h"
#include "hud/status.h"
#include "hud/watch.h"
#include "hud/wave_drawing_win32.h"
#include "hud/weapons.h"
#include "settings/settings.h"
#include "shell/game_state.h"
#include "world/ambulance.h"
#include "world/callin.h"
#include "world/collide.h"
#include "world/draw.h"
#include "world/effects.h"
#include "world/entry_effect.h"
#include "world/flight_hooks.h"
#include "world/hazard_blocks.h"
#include "world/hazard_images.h"
#include "world/hooks.h"
#include "world/icon_mover.h"
#include "world/input.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/player_sheet.h"
#include "world/rescale.h"
#include "world/rock_images.h"
#include "world/shift.h"
#include "world/sprite_win32.h"
#include "world/target_shown.h"
#include "world/update.h"
#include "world/view.h"
#include "world/visibility.h"
#include "world/weapon_load.h"
#include "world/wildcard.h"
#include "world/world.h"

namespace is::hud {

using app::g;

app::TodoOncePerText wave_todo_once;

// DGROUP:0x8fe8, INI `Enhance` (default 1) as seg6:0xb3e reads it (formats.md) [DESIGN: read at
// each use, as the port reads the other INI keys at the wave's entries].
std::int16_t enhance_word() {
    return static_cast<std::int16_t>(g.ini ? g.ini->get_int(settings::kGameSection, "Enhance", 1) : 1);
}

// The icon strip DGROUP:0x3a02 the briefing entry built, as a DC id; DGROUP:0x3a02 is slot 13 of
// the table DGROUP:0x39e8 (icon_mover.h kIconStripSlot), which the icon mover draws from
// [BYTES seg7:0x3282] (M4 s2 fixer). The per-icon slots 14 + i (DGROUP:0x3a04 + 2i) are
// hud/icon_images.h's.
world::DcId strip_dc() {
    WaveDrawing& wave = wave_drawing();
    gfx::ImagePtr s = world::icon_strip();
    if (s != wave.strip_image) {
        wave.strip_image = s;
        // The Blitter's hold on the last strip (or its rescaled copy) goes with it [DESIGN].
        if (wave.draw.strip_dc != world::kDcNone) wave.blit->delete_image(wave.draw.strip_dc);
        wave.draw.strip_dc = s ? wave.blit->bind(s) : world::kDcNone;
    }
    wave.images[world::kIconStripSlot] = wave.draw.strip_dc;
    return wave.draw.strip_dc;
}

bool wave_ready() { return wave_drawing().blit && g.gfx && !g.gfx->surface().empty(); }

namespace {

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

// The dissolve's calls into the HUD (world/draw.h DissolveHooks) (M4 s2 DISPLAY): seg7:0x65aa(0,
// i) at the last step redraws the icon's column row and the target display's picture
// [BYTES seg7:0x3b93] (core.md "The icon after capture"); seg7:0x2080(0, -1) changes nothing for
// pool 0 [BYTES seg7:0x208d seg7:0x20c9]; seg13:0x59e8(0, i) is world/target_shown.h's (M5 s5).
class HudDissolveHooks final : public world::DissolveHooks {
public:
    void refresh_object(int pool, int rec) override { ::is::hud::refresh_object(pool, rec); }
    bool target_shown(int pool, int rec) override { return world::target_shown(world::current(), pool, rec); }
};

// The frame's drawing state: DGROUP:0x3a38 is image slot 0x28 of the table DGROUP:0x39e8, the
// player's ship image (0x39e8 + 2·0x28) [BYTES seg7:0x1208] (M3 s2 fixer reading).
world::DrawContext draw_context() {
    WaveDrawing& wave = wave_drawing();
    wave.draw.sprite = sprite_globals();
    wave.draw.state = static_cast<std::int16_t>(g.game.state());
    wave.draw.inner_demon = world::current().inner_demon;
    wave.draw.ship0_dc = static_cast<std::int16_t>(wave.images[world::kShipImageSlotBase]);
    wave.draw.last_effect = world::current().last_effect;
    wave.draw.detail = world::current().detail;
    // The byte DGROUP:0x8ffe the dissolve subtracts: the World's word (capture.h
    // dissolve_step_for at the set-up) [BYTES seg7:0x3a63] (M4 s2 fixer).
    wave.draw.dissolve_step = static_cast<std::uint8_t>(world::current().dissolve_step);
    strip_dc();
    world::World& wd = world::current();
    return world::DrawContext{wd.pools, wd.ships, wd.effects, wave.images, wave.draw, *wave.blit,
                              world::flight_to_point16, wave.dissolve_hooks.get()};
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

// ---- the wave frame's calls (world::WaveLinks)

void draw_sprite(std::int16_t pr, int kind, int slot, int masked) {
    if (!wave_ready()) return;
    WaveDrawing& wave = wave_drawing();
    world::SpriteGlobals s = sprite_globals();
    if (slot == world::kIconStripSlot) strip_dc();
    const world::DcId src =
        slot >= 0 && slot < world::kImageSlots ? wave.images[static_cast<std::size_t>(slot)] : world::kDcNone;
    world::draw_sprite(world::current().pools, pr, static_cast<std::int16_t>(kind), src,
                       static_cast<std::int16_t>(masked), s, world::flight_to_point16, *wave.blit);
    after_draw(s);
}

void player_sprite() {
    if (!wave_ready()) return;
    WaveDrawing& wave = wave_drawing();
    world::DrawContext c = draw_context();
    // seg7:0x1208 clears DGROUP:0x58a on its drawing path only [BYTES seg7:0x13a2]: the frame's
    // copy (flight_hooks.h FrameGlobals::player_redraw, which seg7:0x5e04 sets) with it (M4 s5 EFFECTS).
    const bool drawn = world::player_sprite_drawn(c);
    world::draw_player_sprite(c);
    if (drawn) world::frame_globals().player_redraw = 0;
    // DGROUP:0x1e5c is one word set: the drawing's copy is the stars' exclusion box
    // [BYTES seg7:0x12e4 seg8:0x17a0] (M3 s4 fixer, draw request 3; inert until the player's
    // sprite draws, M5).
    world::current().player_cell = wave.draw.player_rect;
    after_draw(wave.draw.sprite);
}

void dissolve(int i) {
    if (!wave_ready()) {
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
    WaveDrawing& wave = wave_drawing();
    wave.visible.inner_demon = world::current().inner_demon;
    wave.visible.amb_state = world::current().amb_state;
    wave.visible.served_ship = world::current().served_ship;
    wave.visible.radar_first = world::current().roles.radar_first;
    wave.visible.ship_pool = world::current().roles.ships;
    wave.visible.count = world::frame_globals().visible_count;  // the frame set DGROUP:0x9146 = 0 before the call
    world::VisibilityHost vh;
    vh.hazard_class_id = [](int rec) -> std::int16_t {
        return rec >= 0 && rec < world::kPool8Max ? world::current().pool8[static_cast<std::size_t>(rec)].at(world::HazardEntryLayout::kClass)
                                                 : std::int16_t{0};
    };
    // The discharge seg11:0x9fdc (world/lightning.h) [BYTES seg8:0x5049-0x505d] (M4 s7 RING).
    vh.lightning = [](int pool, int rec) {
        world::lightning_search_on(world::current(), world::flight_globals().now, pool, rec);
    };
    world::visibility(world::current().pools, world::flight_view(), wave.visible, g.rng, vh);
    world::frame_globals().visible_count = wave.visible.count;
}

void radar_refresh() {
    WaveDrawing& wave = wave_drawing();
    if (!wave_ready() || !wave.radar.created()) return;
    wave.radar.refresh(radar_inputs(), *wave.blit);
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
        if (!wave_ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer(c, pool, ship);  // seg12:0x2556
    }
    void vanish_start(int mode, int pool, int ship) override {
        if (!wave_ready()) return;
        world::EntryContext c = entry_context();
        world::entry_start(c, static_cast<std::uint8_t>(mode), pool, ship);  // seg7:0x13b2
    }
    // seg10:0x7328, ordinal 17 into column 16 of the sheet (world/player_sheet.h) (M4 s5 SHEET).
    void shield_render(int i) override {
        if (wave_ready()) world::shield_render_program(world::current(), i);
    }
    void flame(int on, int ship) override { world::briefing_flame(world::current(), on, ship); }
    void sound(int id, int pool, int rec, int mode) override { is::sound::play_at(id, pool, rec, mode); }
    std::string lang(int id) override { return app::store_string_unlogged(id); }
    std::string pilot() override {
        return g.ini ? g.ini->get_string(settings::kGameSection, "ThePlayer", "", 12) : std::string();
    }
    void strategy_line(const std::string& text) override {
        // seg7:0x1f38 draws "Cmd Mode: " + DGROUP:0x8630 only in Strategy mode [BYTES seg7:0x1f45]
        if (world::current().play_mode == 1) wave_todo_once("the strategy command line", "seg7:0x1f38");
        app::log("wave: seg3:0x332e " + text);
    }
};

world::SystemsCtx systems_ctx() {
    const world::WaveGlobals& fg = world::flight_globals();
    return world::SystemsCtx{world::current(), fg.now, fg.game_frames, *wave_drawing().systems_host};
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
    h.set_radar_brushes = [] { wave_todo_once("radar brushes", "seg13:0x2dcc"); };
    h.auto_repair = [] { world::repair_tick(); };  // the auto-repair (world/damage.h auto_repair) (M4 s1 fixer)
    status_tick(world::current(), world::flight_globals().now, wave_drawing().status, h);
}

// ---- the entry effect (world/entry_effect.h), M5 s1 SPRITE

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

world::EntryContext entry_context() {
    WaveDrawing& wave = wave_drawing();
    world::EntryContext c{world::current().pools, world::current().ships, wave.entries, *wave.blit, g.rng,
                          world::frame_globals().entry_effects_running};
    c.size_level = world::current().size;
    c.ship_pool = world::current().roles.ships;
    c.player = world::current().player;
    c.window_dc = world::kDcWindow;
    c.hooks = wave.entry_hooks.get();
    return c;
}

// ---- the icon's crack and fragments (world/collide.h CrackPlan, FragmentPlan) (M4 s2 fixer)

// seg7:0x233c's two BitBlts onto the strip DC [BYTES seg7:0x23cf-0x24a1]. seg10:0x6d38 loads
// the graphic on each call; the port loads it once [DESIGN], and the amount != 0 path's
// seg10:0x6308(-1, -1, bitmap, -1) rescales a fresh load [BYTES seg7:0x23ea-0x23ff] (M4 s8 SIZE-SITES).
void icon_crack(const world::CrackPlan& p) {
    if (!wave_ready()) return;
    WaveDrawing& wave = wave_drawing();
    if (wave.cracks == world::kDcNone) wave.cracks = wave.blit->load_bitmap("CRACKS");
    world::DcId src = wave.cracks;
    if (p.scaled && world::current().size != 1)
        src = world::rescale_bitmap(*wave.blit, wave.blit->load_bitmap("CRACKS"), world::current().size);
    const world::DcId strip = strip_dc();
    wave.blit->bit_blt(strip, p.dest_x, p.dest_y, p.side, p.side, src, p.src_merge_x, 0, world::kRopMergePaint);
    wave.blit->bit_blt(strip, p.dest_x, p.dest_y, p.side, p.side, src, p.src_and_x, 0, world::kRopSrcAnd);
    if (src != wave.cracks) wave.blit->delete_image(src);
}

// seg7:0x2768's CreateCompatibleBitmap(DGROUP:0x13dc, side, side) at DGROUP:0x4e94 + 2r [BYTES
// seg7:0x29ce-0x2a20]; the port drops the record's previous picture [DESIGN].
void fragment_bitmap(int r, std::int16_t side) {
    WaveDrawing& wave = wave_drawing();
    if (!wave_ready() || r < 0 || r >= static_cast<int>(wave.fragment_dc.size())) return;
    world::DcId& d = wave.fragment_dc[static_cast<std::size_t>(r)];
    if (d != world::kDcNone) wave.blit->delete_image(d);
    d = wave.blit->create_image(side, side);
}

// seg7:0x2768's pictures [BYTES seg7:0x2a20-0x2c82]; "piece" goes through seg10:0x6308(-1, -1,
// piece, -1) [BYTES seg7:0x29d0-0x29e9] (M4 s8 SIZE-SITES).
void fragment_pictures(const world::FragmentPlan& p) {
    if (!wave_ready()) return;
    WaveDrawing& wave = wave_drawing();
    if (wave.piece == world::kDcNone) wave.piece = wave.blit->load_bitmap("piece");
    const world::DcId piece =
        world::current().size != 1
            ? world::rescale_bitmap(*wave.blit, wave.blit->load_bitmap("piece"), world::current().size)
            : wave.piece;
    const world::DcId strip = strip_dc();
    for (int q = 0; q < 4; ++q) {
        const int r = p.rec[static_cast<std::size_t>(q)];
        if (r < 0 || r >= static_cast<int>(wave.fragment_dc.size())) continue;
        const world::DcId d = wave.fragment_dc[static_cast<std::size_t>(r)];
        if (d == world::kDcNone) continue;
        wave.blit->pat_blt(d, 0, 0, p.side, p.side, world::kBlackness);
        wave.blit->bit_blt(d, p.piece_at, p.piece_at, p.piece, p.piece, piece, 0, 0, world::kRopSrcCopy);
        wave.blit->bit_blt(d, p.quad_at, p.quad_at, p.quad, p.quad, strip, p.src_x[static_cast<std::size_t>(q)],
                           p.src_y[static_cast<std::size_t>(q)], world::kRopSrcCopy);
    }
    if (piece != wave.piece) wave.blit->delete_image(piece);
}

}  // namespace

std::unique_ptr<world::DissolveHooks> make_dissolve_hooks() { return std::make_unique<HudDissolveHooks>(); }
std::unique_ptr<world::SystemsHost> make_systems_host() { return std::make_unique<HudSystemsHost>(); }
std::unique_ptr<world::EntryHooks> make_entry_hooks() { return std::make_unique<WaveEntryHooks>(); }

std::vector<std::pair<int, int>> wave_visible() {
    WaveDrawing& wave = wave_drawing();
    std::vector<std::pair<int, int>> v;
    const int n = wave.visible.count < 0
                      ? 0
                      : (wave.visible.count > world::kVisibleMax ? world::kVisibleMax : wave.visible.count);
    for (int k = 0; k < n; ++k)  // cbw of each byte [BYTES seg13:0x2271-0x2283]
        v.emplace_back(static_cast<std::int8_t>(wave.visible.pool[static_cast<std::size_t>(k)]),
                       static_cast<std::int8_t>(wave.visible.rec[static_cast<std::size_t>(k)]));
    return v;
}

bool roster_building() { return wave_drawing().roster_building; }

void release_wave() { wave_drawing().blit.reset(); }

namespace {

// ---- the steps of install_wave, in the order they run

// The wave pass's and the wave frame's calls (world/flight_hooks.h WaveLinks).
void bind_frame_links() {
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
        WaveDrawing& wave = wave_drawing();
        if (!wave.blit) return;
        const shell::Rect& r = g.clip.play;
        wave.blit->set_window_clip(world::rect16(r.left, r.top, r.right, r.bottom));
    };
    l.direction_mark = [](int d) {
        if (Hud* h = hud()) h->info().update_mark(d);  // seg13:0x24aa(d)
    };
    // ---- M4 s1 fixer: the stage's links into the HUD
    // The image table DGROUP:0x39e8 for the effects, the burnt sheet and the debris.
    l.images = []() -> const world::ImageSlotTable* { return &wave_drawing().images; };
    // seg7:0x119c(2, 0) at the speed or message display's end [BYTES seg7:0xbe3-0xbe7].
    l.info_target = [] { switch_info_mode(2); };
}

// The small movers' drawing (world/update.h SmallMoverLinks).
void bind_small_mover_links() {
    // ---- M4 s3 FUEL: the small movers' drawing and the ship systems
    world::SmallMoverLinks& sm = world::small_mover_links(world::current());
    sm.images = []() -> const world::ImageSlotTable* { return &wave_drawing().images; };
    sm.fragment_has_bitmap = [](int r) {  // DGROUP:0x4e94 + 2r != 0 [BYTES seg7:0x3336]
        WaveDrawing& wave = wave_drawing();
        return r >= 0 && r < static_cast<int>(wave.fragment_dc.size()) &&
               wave.fragment_dc[static_cast<std::size_t>(r)] != world::kDcNone;
    };
    // SelectObject(DGROUP:0x9288, DGROUP:0x4e94[r]) and seg8:0xb76(h, 3, DGROUP:0x9288, 0): the
    // port's fragment image is its own DC [DESIGN ADR 0013] [BYTES seg7:0x333d-0x3388].
    sm.draw_fragment = [](std::int16_t pr, int r) {
        WaveDrawing& wave = wave_drawing();
        if (!wave_ready() || r < 0 || r >= static_cast<int>(wave.fragment_dc.size())) return;
        world::SpriteGlobals sg = sprite_globals();
        world::draw_sprite(world::current().pools, pr, 3, wave.fragment_dc[static_cast<std::size_t>(r)], 0, sg,
                           world::flight_to_point16, *wave.blit);
        after_draw(sg);
    };
}

// The ship systems' host, and CAPS LOCK ahead of the route hook that was there before.
void hook_caps_key(app::App& app) {
    world::set_systems_host(world::current(), wave_drawing().systems_host.get());
    {
        auto& gh = app.game.hooks();
        auto prev_route = gh.route_input;
        gh.route_input = [prev_route](shell::GameState& st, const shell::Input& in) {
            if (caps_key(st, in)) return;
            if (prev_route) prev_route(st, in);
        };
    }
}

// The collisions' messages, the entry effect's context and the wave end's calls (world/hooks.h
// WaveEndLinks).
void bind_wave_end_links() {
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
}

// The pictures' tick, and the icons' cracks, fragments and flame images.
void bind_icon_picture_links() {
    // ---- M4 s2 fixer: the stage's links
    world::wave_links().pictures = [] { pictures_tick(); };  // seg13:0x675e's HUD part at the ship mover's head
    world::CollideLinks& cl = world::collide_links();
    cl.icon_crack = icon_crack;
    // The icon effects' images: slots 14 + i and 32 of WaveDrawing::images (hud/icon_images.h) (M4 s5
    // ICONS).
    install_icon_images(world::current(), *wave_drawing().blit, wave_drawing().images,
                        [] { return strip_dc(); }, icon_crack, [] { return wave_ready(); },
                        [](const std::string& what, const char* address) { wave_todo_once(what, address); },
                        [](world::DcId d) {  // seg9:0x5dae's new DC (M4 s8 SIZE-SITES)
                            WaveDrawing& wave = wave_drawing();
                            wave.draw.strip_dc = d;
                            wave.images[world::kIconStripSlot] = d;
                        });
    cl.fragment_bitmap = fragment_bitmap;
    cl.fragment_pictures = fragment_pictures;
    // DGROUP:0x4e94 + 2r for seg7:0x2e02's break-up source (world/effects.h EffectLinks) (M4 s5 EFFECTS).
    world::effect_links(world::current()).fragment_dc = [](int r) {
        WaveDrawing& wave = wave_drawing();
        return r >= 0 && r < static_cast<int>(wave.fragment_dc.size())
                   ? wave.fragment_dc[static_cast<std::size_t>(r)]
                   : world::kDcNone;
    };
    // seg9:0x1092 at the wave's end and in the wave teardown: the fragments' bitmaps are deleted
    // and their words zeroed [BYTES seg9:0x1092-0x10c9 seg9:0x6d21 seg10:0x31e]. The original's
    // table has 32 words; the port's holds one for each pool-1 record [DESIGN].
    world::wave_end_links().delete_fragments = [] {
        WaveDrawing& wave = wave_drawing();
        if (!wave.blit) return;
        for (world::DcId& d : wave.fragment_dc) {
            if (d != world::kDcNone) wave.blit->delete_image(d);
            d = world::kDcNone;
        }
    };
    set_fragment_images([](int k) -> gfx::ImagePtr {
        WaveDrawing& wave = wave_drawing();
        if (!wave.blit || k < 0 || k >= static_cast<int>(wave.fragment_dc.size())) return nullptr;
        const world::DcId d = wave.fragment_dc[static_cast<std::size_t>(k)];
        return d == world::kDcNone ? nullptr : wave.blit->image(d);
    });
}

// The weapon panel's repaint, WILDCARD's fruit and the launched weapons' images.
void bind_weapon_links() {
    // The launcher's PostMessage(DGROUP:0xa7e, WM_PAINT) [BYTES seg11:0x7e9a-0x7ea6].
    world::missile_links(world::current()).paint_weapons = [] { weapon_panel_repaint(); };
    // seg11:0x9146-0x9347: slot 0x39's fruit, the graphic's bmHeight back to seg11:0x9078
    // (world/wildcard.h) (M4 s7 FUEL).
    world::wildcard_links(world::current()).fruit_image = [](int id) -> std::int16_t {
        if (!wave_ready()) return 0;
        WaveDrawing& wave = wave_drawing();
        const world::DcId graphic = wave.blit->load_graphic(id, 0, -1);  // seg10:0x6c02(id, 0, -1)
        int h = 0;
        if (graphic != world::kDcNone)
            if (const std::shared_ptr<gfx::Surface> im = wave.blit->image(graphic)) h = im->height();
        world::render_fruit_image(*wave.blit, wave.images, graphic, h);
        // seg11:0x9347's seg10:0x6308(DGROUP:0x37c0 = 0x39, -1, -1, -1) (M4 s8 SIZE-SITES).
        std::int16_t small_rocks_aliased = 0;
        world::rescale_image(*wave.blit, wave.images, 0x39, world::kDcNone, -1, world::current().size,
                             small_rocks_aliased);
        return static_cast<std::int16_t>(h);
    };
    // seg12:0x6d64's seg10:0x533a (world/weapon_load.h) (M4 s5 WEAPONS).
    world::set_weapon_image(world::current(), weapon_image);
}

// What the panels and the radar's keys ask of the wave (hud/program.h Links).
void bind_hud_links() {
    Links& k = links();
    // seg11:0xac86 on the program's World (Z / Enter, weapon_panel_win32.cpp weapon_keys): the
    // flight role's globals with the clock of the key's message.
    k.weapon_system = [] {
        world::WaveGlobals& fg = world::flight_globals();
        fg.now = g.game.now();
        world::fire_weapon_system(world::current(), fg, g.rng);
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
        WaveDrawing& wave = wave_drawing();
        if (wave_ready() && wave.radar.created()) wave.radar.repaint(radar_inputs(), *wave.blit);  // seg11:0x33cc
    };
    k.radar_centre = [] { wave_drawing().radar.set_centre(); };
    k.scroll_pos = [] { return scroll_pos_of(wave_drawing().radar.zoom); };
    k.vscroll = [](int code, int pos) {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready() && wave.radar.created()) wave.radar.scroll(code, pos, radar_inputs(), *wave.blit);
    };
    k.zoom_changed = [](std::int32_t z) {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready() && wave.radar.created())
            wave.radar.zoom_changed(z, radar_inputs(), *wave.blit);
        else
            wave.radar.zoom = z;
    };
    k.blink = [] { return wave_drawing().status.blink != 0; };
    // seg7:0x11cc: the player's (+0x00, +0x02) = (W / 2, H / 2) [BYTES seg7:0x11e8 seg7:0x11fc].
    k.pin_player = [] {
        if (world::current().pools.records(world::current().roles.ships) <= world::current().player) return;
        const world::ScreenPoint p = world::pinned_player(world::flight_view());
        world::ObjectRecord& o = world::current().ship_object(world::current().player);
        o.scr_x = p.x;
        o.scr_y = p.y;
    };
    k.draw_player = player_sprite;
}

void bind_ambulance_drawing() {
    // The ambulance's buffer, materialise and pick-up composite (world/ambulance.h
    // AmbulanceLinks): seg12:0x2556, seg12:0x26a4 and seg7:0x13b2 through the entry effect as the
    // ship's entry uses them, and seg13:0x3d40 (world/draw.h pickup_composite) (M4 s3 fixer,
    // review M7).
    world::AmbulanceLinks& al = world::ambulance_links(world::current());
    al.buffer = [](int pool, int rec) {
        if (!wave_ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer(c, pool, rec);
    };
    al.buffer_free = [](int pool, int rec) {
        if (!wave_ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer_free(c, pool, rec);
    };
    al.effect = [](int mode, int pool, int rec) {
        if (!wave_ready()) return;
        world::EntryContext c = entry_context();
        world::entry_start(c, static_cast<std::uint8_t>(mode), pool, rec);
    };
    al.composite = [](std::int16_t den, std::int16_t num, int o_rec, int o_pool, int s_rec, int s_pool) {
        if (!wave_ready()) return;
        world::DrawContext c = draw_context();
        world::pickup_composite(c, den, num, o_rec, o_pool, s_rec, s_pool);
        after_draw(c.g.sprite);
    };
}

void bind_sprite_links() {
    // The frame host's calls into the sprite side (world/player_sheet.h SpriteLinks): the
    // entry seg7:0x1d0c's seg12:0x2556(14, i) and seg7:0x13b2(2, 14, i) [BYTES seg7:0x1e7f],
    // and the frame's seg7:0x158e [BYTES seg7:0x118a] (M5 s1 SPRITE).
    world::SpriteLinks& sl = world::sprite_links(world::current());
    // The program's sheet side (world/player_sheet.h): the image table, ordinal 2, ordinal 17,
    // seg10:0x4412 and the todo log, for the rebuild after a visit, the shield's quick cells and
    // the restore re-cut (M4 s5 SHEET).
    sl.images = []() -> world::ImageSlotTable* { return &wave_drawing().images; };
    sl.render = render_sheet;
    sl.quick = render_quick;
    sl.anim4 = anim4_sheet;
    sl.todo = [](const std::string& what, const char* address) { wave_todo_once(what, address); };
    sl.ship_entered = [](int ship) {
        if (!wave_ready()) return;
        world::EntryContext c = entry_context();
        world::entry_buffer(c, world::current().roles.ships, ship);
        world::entry_start(c, 2, world::current().roles.ships, ship);
    };
    sl.entry_step = [] {
        if (!wave_ready()) return;
        world::EntryContext c = entry_context();
        world::entry_step(c);
    };
    // seg11:0xb105 to the end of seg11:0xb09c(i, on): the flame pastes into the sheet DC
    // DGROUP:0x39e8[0x28 + i] (world/player_sheet.h ship_flame_tail); the caller's seg13:0x6716
    // redraws [BYTES seg11:0xb105-0xb302] (M5 s2 FLAME).
    sl.flame_tail = [](int on, int ship) {
        WaveDrawing& wave = wave_drawing();
        world::World& wd = world::current();
        if (!wave_ready() || ship < 0 || ship >= world::kShipCount || wd.pools.records(wd.roles.ships) <= ship) return;
        world::ship_flame_tail(wd, *wave.blit, wave.images, ship, on, wd.ship(ship), wd.ship_object(ship));
    };
}

// The radar's scrollbar and zoom, the image table for the briefing, and the calls of the placement
// and the load: the sheets, the DEF and virus images, the hazards' pictures, the roster.
void bind_placement() {
    wave_drawing().radar.set_scroll_pos = [](int pos) { set_scroll_pos(pos); };
    world::set_zoom_source([] { return wave_drawing().radar.zoom; });
    // The image table DGROUP:0x39e8 for the briefing's phase 11 (world.h slot_image): the image
    // behind slot n on the blitter, the ships' sheets 0x28 + i among them [BYTES
    // seg17:0x2109-0x211a] (M5 s2 BRIEFING).
    world::set_slot_images(world::current(), [](int slot) -> std::shared_ptr<gfx::Surface> {
        WaveDrawing& wave = wave_drawing();
        if (!wave.blit || slot < 0 || slot >= world::kImageSlots) return nullptr;
        const world::DcId dc = wave.images[static_cast<std::size_t>(slot)];
        return dc == world::kDcNone ? nullptr : wave.blit->image(dc);
    });
    // seg9:0x6624's seg14:0x0(-1) at the briefing entry builds the sheets, under world.md Ship
    // sheets' Path tests (C067), and the flame strip (seg16:0x3784 -> seg16:0x3468 ->
    // seg14:0x11a8, seg14:0xc7e) [BYTES seg9:0x688a seg14:0xd32 seg16:0x362b] (M5 s2 BRIEFING).
    // Nothing rebuilds them at the wave start, so phase 11's flame pastes stay in the sheet [BYTES
    // seg9:0x60bc] (s2-briefing.md, "Flame pastes").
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
        if (wd.pool2_units != 0 && wave_drawing().images[0] == world::kDcNone) make_def_image();
        if (wd.pools.in_use(world::kPool9) != 0) make_virus_cells();
    });
    // The placement's hazard pictures: seg10:0x18b0, seg10:0x533a and seg10:0x1dd8 (world/hooks.h
    // on_hazard_images) [BYTES seg9:0x1c18-0x1c54 seg9:0x1e54] (M5 s6 IMAGES).
    world::on_hazard_images(
        [](world::World& wd, const world::HazardImageRequest& r) { return hazard_image(wd, r); },
        [](int wpn) { weapon_image(wpn); },  // seg10:0x533a [BYTES seg9:0x1c4f]
        [](world::World& wd) {
            WaveDrawing& wave = wave_drawing();
            if (wave_ready()) world::evict_hazard_images(*wave.blit, wave.images, wd.hazard_keys, wd.classes, wd.hazard_class);
        });
    // seg14:0x0(mode) on the program's RosterHost (world/hooks.h on_roster_build) (M5 s3 integrate).
    world::on_roster_build([](world::World& wd, int mode) { roster_build(wd, mode); });
    // seg13:0xae68's seg14:0x3eda / seg14:0x0(kind or team) / seg14:0x4074 (world/callin.h, M5 s3
    // integrate, ENTRY binding 1).
    world::callin_links(world::current()).build_roster = [](int mode) { roster_build(world::current(), mode); };
}

void bind_shift_drawing() {
    // seg8:0x0's pan: PatBlt BLACKNESS over the player's last cell, seg7:0x11cc and seg7:0x1208
    // (world/shift.h ShiftLinks) [BYTES seg8:0x10c-0x123 seg8:0x130 seg8:0x16b] (M5 s3 integrate,
    // ENTRY binding 1; the HUD's calls are bound in src/hud/hooks.cpp).
    world::ShiftLinks& shl = world::shift_links(world::current());
    shl.black_cell = [](int x, int y, int cw, int ch) {
        WaveDrawing& wave = wave_drawing();
        if (wave.blit) wave.blit->pat_blt(world::kDcWindow, x, y, cw, ch, world::kBlackness);
    };
    shl.pin_player = links().pin_player;
    shl.draw_player = player_sprite;
}

void bind_wave_start() {
    // seg9:0x60bc's tail: seg11:0x3cc2(player), whose full repaint seeds rand() [BYTES
    // seg9:0x6320 seg11:0x3e48 seg11:0xb22]. DGROUP:0x8f64 = (seg13:0x65f2(0) != 0) after it is
    // [OPEN]: the port leaves the repaint flag as it is.
    world::on_wave_start([](world::World& wd) {
        refresh_player_design();  // the design words the panels read (M3 stage 4)
        clear_entries(wave_drawing().entries);  // [DESIGN] (world/entry_effect.h)
        // The shot and star brushes [DESIGN ADR 0007].
        if (wave_ready()) world::refresh_shot_brushes(wd, *wave_drawing().blit);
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

}  // namespace

void install_wave(app::App& app) {
    WaveDrawing& wave = wave_drawing();
    wave.blit = std::make_unique<world::GdiBlitter>(world::current(), *app.gfx);
    // seg10:0x9a2a and seg10:0x7f88's drawing side (M4 s8 integrate).
    world::set_rescale_host(wave.rescale_host.get());
    // The gate test's list DGROUP:0x507c / 0x50e0 is the program's one visibility list (M3 s4
    // fixer, review M7: WaveDrawing's, never a caller's local).
    world::set_last_visibility(world::current(), &wave.visible);
    bind_frame_links();
    bind_small_mover_links();
    hook_caps_key(app);
    bind_wave_end_links();
    bind_icon_picture_links();
    bind_weapon_links();
    bind_hud_links();
    bind_ambulance_drawing();
    bind_sprite_links();
    bind_placement();
    bind_shift_drawing();  // after bind_hud_links, whose pin_player it takes
    bind_wave_start();
}

}  // namespace is::hud
#endif
