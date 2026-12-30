// seg14:0x0's program side (world/roster_build.h RosterHost): the host the wave's ships are built on,
// and the build itself (roster_build). Win32 only: the host build compiles this file empty.
#ifdef _WIN32
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

#include "app/app.h"
#include "app/game_ini.h"
#include "app/sound.h"
#include "assets/asset_store.h"
#include "base/arith16.h"
#include "formats/ships.h"
#include "gfx/ship_flame.h"
#include "gfx/ship_quick.h"
#include "hud/wave_drawing_win32.h"
#include "settings/settings.h"
#include "shell/rng.h"
#include "world/effects.h"
#include "world/hazard_blocks.h"
#include "world/hooks.h"
#include "world/missile.h"
#include "world/pilot.h"
#include "world/player_sheet.h"
#include "world/purchases.h"
#include "world/rescale.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/world.h"

namespace is::hud {

using app::g;

namespace {

// ---- seg14:0x0's program side (world/roster_build.h RosterHost)
//
// The wave's ships are built by build_wave_roster (seg14:0x0) on this host: MASTER.SHP and
// MASTER.BOD from the ship path (seg14:0x3eda), rand(), the INI keys, the image slots 0x28 + j
// through world/player_sheet.h ShipSlotCache, the design fill (roster_build.h
// design_fill_portable and the sheet source of ship_entry.h), seg16:0x3784(i, 1) with its
// seg16:0x3468(i, 3) sheet (ship_entry.h ship_sheet_build), and the per-ship tail (ship_tail_sizes,
// ship_sheet_flame, player_sheet.h placement_tail). The player's own sheet goes the same way.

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
    WaveDrawing& wave = wave_drawing();
    world::DcId& dc = wave.images[static_cast<std::size_t>(s)];
    if (dc == world::kDcNone) return;
    if (wave.blit) wave.blit->delete_image(dc);
    dc = world::kDcNone;
    words.set_word(k, world::ww::kSlot, 0);
}

class ProgramRosterHost final : public world::RosterHost {
public:
    explicit ProgramRosterHost(const assets::Ships& s) : s_(s) {}
    const fmt::MasterShp& ships() override { return s_.ships; }
    const fmt::MasterBod& bodies() override { return s_.bodies; }
    shell::Rng& rng() override { return g.rng; }  // seg5:0xdc
    std::string main_ship() override { return app::ini_main_ship(); }
    // seg14:0x2300's `MainShip=TRANSFORMER` [BYTES seg14:0x240a seg14:0x2420].
    void main_ship_rewritten() override {
        if (!g.ini) return;
        g.ini->set(settings::kGameSection, "MainShip", "TRANSFORMER");
        app::save_ini();
    }
    std::string pilot() override { return app::ini_pilot(); }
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
        return world::SlotWords{
            world::ship_slot_cache(world::current()).words(world::current(), wave_drawing().images, j), 0, 0, 0};
    }
    void set_slot_words(int j, const world::SlotWords& v) override {
        world::ship_slot_cache(world::current()).set_words(world::current(), wave_drawing().images, j, v.dc);
    }
    void slot_free(int j) override {  // seg10:0x1eb6(j, ...) [BYTES seg10:0x1eb6-0x1f2e]
        WaveDrawing& wave = wave_drawing();
        if (wave.blit) world::ship_slot_cache(world::current()).free(world::current(), *wave.blit, wave.images, j);
    }
    // seg14:0x1b84(i, n, R, s): the design words, the object's and the flight words
    // (design_fill_portable), and the words the sheet build and the flame read (design +0x36,
    // +0x84, bytes +0x18 / +0x1a, the flame words, BOD +0x19), registered per design for
    // ship_entry.h [BYTES seg14:0x129c-0x12d0 seg14:0x1c7f-0x1c88 seg14:0x1d55-0x1d69
    // seg14:0x1ed6-0x1f09].
    void design_fill(world::World& w, int i, int s) override {
        if (s < 0 || s >= static_cast<int>(s_.ships.records.size())) {
            wave_todo_once("seg14:0x1b84 for an SHP index outside MASTER.SHP", "seg14:0x1b84");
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
        if (i < 0 || i >= world::kShipCount) return;  // [DESIGN ADR 0016 decision 2] (purchase_pass logs it)
        if (!wave_ready()) {
            wave_todo_once("seg14:0x11a8 for a ship without the surface", "seg14:0x11a8");
            return;
        }
        world::PlaceSheetCtx c = ctx(w);
        // The sheet's build makes the wings whole, and the pass has already done with them: a restored
        // game's come back from it [BYTES seg16:0x3649-0x365a].
        const world::ShipRecord& after_pass = w.ship(i);
        const std::uint8_t wing0 = after_pass.wing0, wing1 = after_pass.wing1;
        const world::PlacedSheet p = world::ship_sheet_build(c, i, true);
        w.ship(i).wing0 = wing0;
        w.ship(i).wing1 = wing1;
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
        if (wave_ready()) {
            world::PlaceSheetCtx c = ctx(w);
            const world::PlacedSheet p = world::ship_sheet_flame(c, i);
            if (p.has_flame_radius && S.design_index >= 0 && S.design_index < world::kShipCount)
                wave_drawing().flame_radius[static_cast<std::size_t>(S.design_index)] = p.flame_radius;
        }
        world::placement_tail(w, i, raw, world::shot_state(w));
    }
    // seg10:0x546e(k), k = 0 ... 0x1b [BYTES seg14:0xda0-0xdb4].
    void weapon_images() override {
        for (int k = 0; k <= 0x1b; ++k) free_weapon_image(world::current(), k);
    }
    void preload_sound(int id) override { is::sound::play_at(id, 0, 0, 5); }  // seg10:0x754a(id, 0, 0, 5)
    void todo(const std::string& what, const char* address) override { wave_todo_once(what, address); }

private:
    world::PlaceSheetCtx ctx(world::World& w) {
        WaveDrawing& wave = wave_drawing();
        world::PlaceSheetCtx c{*wave.blit, wave.images, w, world::missile_state(w).words, render_sheet, anim4_sheet};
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
            app::log_caught(std::string("hud: the ships' flame headings: ") + x.what());
        }
    }

private:
    gfx::FlameHeadings flame_;
    bool flame_ok_ = false;
};

}  // namespace

// seg14:0x3eda, seg14:0x0(mode), seg14:0x4074 on the program's World (world/hooks.h
// on_roster_build): the placement's mode -1 [BYTES seg9:0x6883-0x6890] and a call-in's kind or
// team [BYTES seg13:0xb3fa seg13:0xb45c seg13:0xb467].
void roster_build(world::World& wd, int mode) {
    if (!g.store) return;
    WaveDrawing& wave = wave_drawing();
    try {
        const assets::Ships ships = g.store->ships(world::program_ship_dir());  // seg14:0x3eda
        ProgramRosterHost rh(ships);
        if (wave_ready()) rh.make_flame(wd.size);
        wave.roster_building = true;
        const world::RosterBuild b = world::build_wave_roster(wd, rh, mode);
        wave.roster_building = false;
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
        wave.roster_building = false;
        app::log_caught(std::string("hud: seg14:0x0: ") + x.what());
    }
}

}  // namespace is::hud
#endif
