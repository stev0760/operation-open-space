// The wave's images on the program's image table DGROUP:0x39e8 (wave_drawing_win32.h WaveDrawing):
// the ships' sheets, the weapons' and hazards' pictures, the logo strip, the DEF sheet and the virus
// cells, and the load of them all (load_wave_resources). Win32 only: the host build compiles this
// file empty.
#ifdef _WIN32
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/app.h"
#include "assets/asset_store.h"
#include "formats/ships.h"
#include "gfx/def_sheet.h"
#include "gfx/gfx.h"
#include "gfx/gfx_win32.h"
#include "gfx/palette.h"
#include "gfx/ship_flame.h"
#include "gfx/ship_quick.h"
#include "gfx/ship_sheet.h"
#include "gfx/surface.h"
#include "hud/wave_drawing_win32.h"
#include "hud/wave_win32.h"
#include "hud/weapons.h"
#include "world/effects.h"
#include "world/hazard_images.h"
#include "world/hooks.h"
#include "world/missile.h"
#include "world/player_sheet.h"
#include "world/pods.h"
#include "world/purchases.h"
#include "world/rescale.h"
#include "world/rock_images.h"
#include "world/roster.h"
#include "world/sprite_win32.h"
#include "world/tank.h"
#include "world/tether.h"
#include "world/viruses.h"
#include "world/world.h"

namespace is::hud {

using app::g;

// ---- the player's sheet (world/player_sheet.h), M5 s1 SPRITE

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
        wave_todo_once("ship sheet from a .DIB file " + req.file, "seg14:0x11a8");
        return false;
    }
    try {
        fmt::Dib dib = g.store->sprite(static_cast<std::uint16_t>(req.graphic_id));
        const gfx::ShipSheet sh =
            req.sel == 0 ? gfx::ship_sheet_for(dib, req.graphic_id, g.gfx->palettes(), g.gfx->palette(),
                                               world::sheet_args(req))
                         : gfx::ShipSheet{};
        if (req.sel != 0) wave_todo_once("the quick sheet renderer", "ISPACE.DLL seg6:0x78ba");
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
        wave_todo_once("ship sheet: no render, the stand-in draws the unrotated frame", "ISPACE.DLL seg6:0x11c");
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
        wave_todo_once("the shield's quick cells from a .DIB file " + q.file, "seg10:0x7328");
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
void fill_weapon_words(const world::World& wd) {
    if (!hud::fill_weapon_words(wd.edition, world::missile_state(world::current()).words,
                                wave_drawing().words_edition))
        return;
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
    if (!wave_ready() || k < 0 || k >= world::kImageSlots) return world::kDcNone;
    WaveDrawing& wave = wave_drawing();
    const world::DcId graphic = wave.blit->load_graphic(id, 3, -1);
    int h = 0;
    if (graphic != world::kDcNone)
        if (const std::shared_ptr<gfx::Surface> im = wave.blit->image(graphic)) h = im->height();
    const Anim4Sheet plan = anim4_sheet_plan(h, n);
    anim4_gap_record(world::current().pools, pool, plan.gap);
    world::DcId& slot = wave.images[static_cast<std::size_t>(k)];
    if (slot != world::kDcNone) wave.blit->delete_image(slot);
    slot = render_anim4_sheet(*wave.blit, graphic, plan);
    if (graphic != world::kDcNone) wave.blit->delete_image(graphic);
    app::log("hud: seg10:0x4412 sheet " + std::to_string(k) + " of graphic " + std::to_string(id) + ": h " +
             std::to_string(h) + ", n " + std::to_string(n) + ", " + std::to_string(plan.width) + " x " +
             std::to_string(plan.height) + ", gap " + std::to_string(plan.gap));
    return slot;
}

// seg10:0x533a(w) for seg12:0x6d64 (world/weapon_load.h): player_sheet.h load_weapon_sheet, the
// sheet build's one-weapon load, on the program's image table [BYTES seg12:0x6ddc
// seg10:0x533a-0x5464].
void weapon_image(int wpn) {
    if (!wave_ready()) return;
    WaveDrawing& wave = wave_drawing();
    const int quick = world::quick_word(world::current());  // DGROUP:0x931e (world/rescale.h) (M4 s8 integrate)
    const bool loaded = world::load_weapon_sheet(world::current(), *wave.blit, wave.images, world::current().pools,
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
    if (!wave_ready()) return std::nullopt;
    WaveDrawing& wave = wave_drawing();
    const std::int16_t sel = world::weapon_sheet_sel(world::quick_word(wd), g.game.state(), wd.frames);
    world::HazardImageContext c{*wave.blit, wave.images, wd.hazard_keys, wd.classes, render_sheet, sel, wd.size};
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
    if (!wave_ready()) return;
    WaveDrawing& wave = wave_drawing();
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
    world::SheetBuild& last = wave.last_build;
    const bool has_dc = wave.images[static_cast<std::size_t>(req.slot)] != world::kDcNone;
    const std::int16_t special =
        s.design_index >= 0 && s.design_index < world::kShipCount
            ? wd.design_ratings[static_cast<std::size_t>(s.design_index)].special
            : std::int16_t{-1};
    world::SheetBuild b;
    if (world::placement_rebuilds_sheet(wd.sheet_due, world::shop(wd).new_body, special, has_dc)) {
        b = world::rebuild_ship_sheet(wd, *wave.blit, wave.images, s, o, i, req, render_sheet);
        last = b;
    } else {
        b = last;
        // The sheet as drawn, its flame pastes and wing cuts included (world/player_sheet.h
        // sheet_copy), for seg14:0x0's flame strip (M4 s5 SHEET) [DESIGN].
        if (const world::SheetPixels* c = world::sheet_copy(wd, i)) b.pixels = *c;
        o.src_dc = static_cast<std::int16_t>(wave.images[static_cast<std::size_t>(req.slot)]);  // the slot's DC
        app::log("hud: seg16:0x3468 keeps ship " + std::to_string(i) + "'s sheet (wave " + std::to_string(wd.wave) + ")");
    }
    // seg14:0x11a8's tail after every build path: the launched weapons' images seg10:0x533a
    // into slots 0x30 ... 0x38 and W(w)-4 [BYTES seg14:0x13f3-0x1425] (M4 s2 fixer). The port
    // runs it at every placement, also when the sheet is kept, so a later wave has the images
    // of the roster's weapons [DESIGN] [OPEN: which path builds them in the original then].

    fill_weapon_words(wd);
    const int wsheets = world::build_weapon_sheets(wd, *wave.blit, wave.images, wd.pools,
                                                   world::missile_state(wd).words, s,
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
                wave.flame_radius[static_cast<std::size_t>(s.design_index)] =
                    world::flame_radius_word(body.byte_19, side24);
        }
        try {
            const int f = gfx::flame_cell(wd.size);
            const gfx::FlameHeadings fh = gfx::flame_headings(
                gfx::rescaled_flame_bitmap(
                    gfx::flame_bitmap_for(g.store->sprite(gfx::kFlameGraphic), g.gfx->palettes(), g.gfx->palette()),
                    wd.size),
                f);
            world::ship_flame_after_sheet(wd, *wave.blit, fh, i, b, o, s,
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
            wave_todo_once("ship sheet cell " + std::to_string(cell) + " gap " + std::to_string(cell_gap) +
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

// seg10:0x39a8(1), image slot 5 (DGROUP:0x39f2): the logo strip the ambulance and the target
// picture draw their cells from (ambulance.cpp seg16:0xa2's head, hud/target.cpp). An empty slot
// gets the renderer's strip (ordinal 2 into a CreateCompatibleDC) and then seg10:0x6308(5, -1, -1,
// -1) at DGROUP:0x9156; a slot that holds an image returns at once, rescale included [BYTES
// seg10:0x39b2-0x39b7 seg10:0x39dc-0x3a12 seg10:0x3a15-0x3a24] (shell.md "Strip") (M4 s3 fixer,
// review M7; M4 s8 fixer, review H2).
void make_logo_strip() {
    WaveDrawing& wave = wave_drawing();
    if (!wave_ready() || wave.images[5] != world::kDcNone) return;
    gfx::ImagePtr logo = gfx::logo_strip(*g.gfx);
    if (!logo) return;
    wave.images[5] = wave.blit->bind(logo);
    world::rescale_image(*wave.blit, wave.images, 5, world::kDcNone, -1, world::current().size,
                         world::current().small_rocks_aliased);
}

// seg10:0x464a, image slot 0 (DGROUP:0x39e8): BITMAP DEF built into the 16-heading sheet
// (gfx/def_sheet.h), then seg10:0x6308(0, -1, -1, -1) at DGROUP:0x9156 [BYTES seg10:0x464a-0x49d3]
// (M5 s5). Both callers find the slot empty (the load tests it, the rescale frees it).
void make_def_image() {
    WaveDrawing& wave = wave_drawing();
    if (!wave_ready() || !g.store || wave.images[0] != world::kDcNone) return;
    fmt::Dib def;
    try {
        def = g.store->bitmap("DEF", assets::kGraphicsDll);
    } catch (const std::exception& x) {
        wave_todo_once(std::string("BITMAP DEF: ") + x.what(), "seg10:0x464a");
        return;
    }
    const gfx::DefSheetPixels px = gfx::def_sheet_pixels(def, gfx::kDefGap);
    if (px.w <= 0) return;
    wave.images[0] = wave.blit->create_image_from(px.w, px.h, px.px);
    std::int16_t small_rocks_aliased = 0;  // slot 0 never sets it
    world::rescale_image(*wave.blit, wave.images, 0, world::kDcNone, -1, world::current().size, small_rocks_aliased);
}

// seg10:0x58ce(1), image slot 0x16 (DGROUP:0x3a14): the nine virus cells (world/viruses.h
// build_virus_cells) [BYTES seg10:0x58ce-0x5b2f] (M5 s5).
void make_virus_cells() {
    WaveDrawing& wave = wave_drawing();
    if (wave_ready()) world::build_virus_cells(*wave.blit, wave.images, enhance_word(), world::current().size);
}

void load_wave_resources() {
    if (!wave_ready()) return;
    WaveDrawing& wave = wave_drawing();
    // seg9:0x26f6's seg10:0x565a (the fuel tank, slot 4) and seg9:0x2733's seg10:0x42ee (the
    // pods, slot 0x1d) [BYTES seg9:0x26f6 seg9:0x2733] (M4 s3 FUEL).
    world::build_tank_image(*wave.blit, wave.images, world::current().meal, wave.tank_made_for, world::current().size);
    world::build_pod_image(*wave.blit, wave.images, world::current().size);
    // seg9:0x2665's seg10:0x39a8(1), only while slot 12 (DGROUP:0x3a00) is empty, before the
    // smoke strip fills it [BYTES seg9:0x265c-0x266a].
    if (wave.images[12] == world::kDcNone) make_logo_strip();
    // seg9:0x22b4's graphics chain: the rock images seg10:0x3a2e, the gate images seg10:0x3ea2
    // (seg9:0x26e5) and the wave's brushes [BYTES seg9:0x22b4 seg9:0x26e5] (M3 s4 fixer, review
    // H1).
    world::build_wave_images(world::current(), *wave.blit, wave.images, world::current().small_rocks_aliased,
                             enhance_word(), world::current().size);
    // seg9:0x26a7-0x26b5: seg10:0x464a when DGROUP:0x932e != 0 and slot 0 is empty; seg9:0x2707-
    // 0x2710: seg10:0x58ce(1) when DGROUP:0x9418 != 0 (M5 s5). Each load runs them as well
    // (wave_win32.cpp bind_placement, world/hooks.h on_load_graphics); this call covers seg10:0x0's load
    // when it ran before the HUD's images were ready, and builds nothing twice (the slot-0 test,
    // seg10:0x58ce's own DGROUP:0x3a14 test with DGROUP:0x9130 = 0).
    if (world::current().pool2_units != 0 && wave.images[0] == world::kDcNone) make_def_image();
    if (world::current().pools.in_use(world::kPool9) != 0) make_virus_cells();
    // seg10:0x4b2e's tail, the rope pens DGROUP:0x3b44 ... 0x3b4a, and seg9:0x2722's
    // seg10:0x561a, the hook sheet IGRAPHIC 180 into image slot 3 (world/tether.h) (M4 s7 TETHER).
    world::make_rope_pens(*wave.blit, world::tether_state(world::current()));
    world::load_hook_sheet(*wave.blit, wave.images, world::current().pools, world::current().size, render_sheet);
    // seg11:0x0's radar part: DGROUP:0x90f0 = 1 on the port's surface (ADR 0007) [BYTES seg11:0xd].
    if (!wave.radar.created()) {
        const world::BrushId metal = wave.blit->bind_brush(metal_brush());
        wave.radar.create(*wave.blit, true, metal);
        app::log("hud: seg11:0x0 radar created (86 x 71, RADSHIP, 8 brushes)");
    }
}

}  // namespace is::hud
#endif
