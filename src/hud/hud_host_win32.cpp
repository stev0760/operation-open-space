// hud::Host for the program: the bodies of AppHost (hud_screen_win32.h). Win32 only: the host build
// compiles this file empty.
#ifdef _WIN32
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>

#include "app/app.h"
#include "app/game_ini.h"
#include "gfx/gfx.h"
#include "gfx/gfx_win32.h"
#include "hud/defender_draw.h"
#include "hud/design.h"
#include "hud/gdi_canvas.h"
#include "hud/hud.h"
#include "hud/hud_screen_win32.h"
#include "hud/icon_column_win32.h"
#include "hud/program_win32.h"
#include "hud/target.h"
#include "hud/watch.h"
#include "hud/wave_win32.h"
#include "hud/weapons.h"
#include "settings/settings.h"
#include "shell/rng.h"
#include "world/defenders.h"
#include "world/effects.h"
#include "world/flight.h"
#include "world/flight_hooks.h"
#include "world/hazard_blocks.h"
#include "world/hooks.h"
#include "world/icon_mover.h"
#include "world/record_checks.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/world.h"

namespace is::hud {

using app::g;

int AppHost::state() const { return g.game.state(); }
shell::PlayArea AppHost::area() const { return g.area; }
bool AppHost::border() const { return g.keys.border != 0; }
std::uint32_t AppHost::now() const { return g.game.now(); }
std::string AppHost::lang(int id) { return hud::lang_text(id); }
bool AppHost::monochrome() const { return g.depth == 1; }  // DGROUP:0x90ee
void AppHost::log(const std::string& s) { app::log(s); }

// srand(GetCurrentTime()): the low word of the port's tick (ADR 0001 decision 5) [DESIGN].
void AppHost::seed_rng() {
    g.rng.srand(static_cast<std::uint16_t>(app::now_tick() & 0xffff));
}

// The World (src/world/hooks.h) holds the DGROUP words the set-up writes; a links() slot,
// when filled, takes precedence.
bool AppHost::race() const { return slot_or(links().race, w().handover.race != 0); }
bool AppHost::inner_demon() const { return slot_or(links().inner_demon, w().inner_demon != 0); }
bool AppHost::autopilot() const { return slot_or(links().autopilot, false); }
int AppHost::player() const { return slot_or(links().player, int{w().player}); }
int AppHost::ship_pool() const { return slot_or(links().ship_pool, int{w().roles.ships}); }
int AppHost::served_ship() const { return slot_or(links().served_ship, int{w().served_ship}); }
int AppHost::amb_state() const { return slot_or(links().amb_state, int{w().amb_state}); }
bool AppHost::blink() const { return slot_or(links().blink, false); }

// dword DGROUP:0x1e58: the World's score, which the kill scorer and the captures add to
// (seg11:0x1bcc's DGROUP:0x5018 test, then seg11:0x4a0(0)) [BYTES seg11:0x1bda-0x1beb] (M4 s2
// DISPLAY).
std::uint32_t AppHost::score() const { return slot_or(links().score, w().score); }

bool AppHost::score_alt() const { return slot_or(links().score_alt, false); }
bool AppHost::god_mode() const { return slot_or(links().god_mode, false); }
std::uint32_t AppHost::wave_ticks() const { return slot_or(links().wave_ticks, w().frames); }
void AppHost::set_wave_seconds(int s) { w().seconds = static_cast<std::int16_t>(s); }

// The ship record's fields, and for the player the design words the panels read
// (refresh_player_design): the tank DGROUP:0x96f0, the lamp rows DGROUP:0x96f4 ... 0x96fa,
// and the cloak and shield flags +0xe7 and +0xe9, which the world set-up copies
// (world/flight.cpp apply_flight_design) [BYTES seg14:0x1d1f seg14:0x1d3b-0x1dd6
// seg14:0x21ea-0x21f6]. Other ships keep ShipView's design defaults until links().ship fills
// them (M5) [OPEN].
ShipView AppHost::ship(int i) const {
    if (links().ship) return links().ship(i);
    ShipView v;
    if (i < 0 || i >= world::kShipCount) return v;
    world::ShipRecord& r = w().ship(i);
    for (int k = 0; k < 4; ++k) v.health[k] = r.roster_word(k);
    v.has_cloak = r.has_cloak != 0;
    v.has_shield = r.has_shield != 0;
    v.fuel = r.fuel;
    if (i == w().player && hud_screen().design.found) {
        const DesignPanels& d = hud_screen().design.panels;
        for (int k = 0; k < 4; ++k) v.lamp_row[k] = d.lamp_row[k];
        v.fuel_max = d.tank;
    }
    return v;
}

// seg11:0x2a60-0x2ad1: the player's slot word +0x18, its weapon byte +0xb8 + slot (signed)
// and count byte +0xae + slot, and the weapon table DGROUP:0x2f54 of seg10:0x1fb2 for the
// edition DGROUP:0x920c (hud/weapons.h). A slot outside the ten bytes reads no weapon
// [DESIGN].
WeaponView AppHost::weapon() const {
    if (links().weapon) return links().weapon();
    const int p = w().player;
    if (p < 0 || p >= world::kShipCount) return WeaponView{};
    const world::ShipRecord& r = w().ship(p);
    const int slot = r.weapon_slot;
    if (slot < 0 || slot >= static_cast<int>(r.weapon.size())) return WeaponView{};
    const int wpn = static_cast<std::int8_t>(r.weapon[static_cast<std::size_t>(slot)]);
    const int count = r.weapon_count[static_cast<std::size_t>(slot)];
    if (!table_ || table_edition_ != w().edition) {
        table_edition_ = w().edition;
        table_ = std::make_unique<WeaponTable>(table_edition_);
    }
    return weapon_view(*table_, wpn, count);
}

// seg3:0x6ec(ship, 7, 0, id), the lamp and fuel routines' messages (messages.h).
void AppHost::message(int ship, int id) {
    if (links().message) return links().message(ship, id);
    post_message(ship, 7, 0, id);
}

int AppHost::frame_rate_set() const {
    return links().frame_rate_set ? links().frame_rate_set() : g.scheduler.rate();
}

// DGROUP:0x59a, the frames of the last second, counted by the wave frame's seg7:0xa60 port
// (world/flight_hooks.h frame_rate_actual) [BYTES seg7:0xa60-0xaf7] (M3 s4 fixer, review M3).
int AppHost::frame_rate_actual() const {
    return links().frame_rate_actual ? links().frame_rate_actual() : world::frame_rate_actual();
}

// seg11:0x3f2e's attitude is not ported: attitude 0 [OPEN]. seg3:0x0 and seg13:0x371c run on
// the World (hud/target.h target_valid, target_kind; core.md "Target validity") (M4 s2
// DISPLAY): a captured or destroyed icon (`state` 1) fails, and the 280 ms retarget moves on.
// seg13:0x2688(a, b) on the World (relations.h) (M5 s3 integrate).
int AppHost::attitude(int a, int b) const {
    if (links().attitude) return links().attitude(a, b);
    return a >= 0 && a < world::kShipCount && b >= 0 && b < world::kShipCount ? world::relation(w(), a, b) : 0;
}

bool AppHost::target_ok(int p, int r) const {
    if (links().target_ok) return links().target_ok(p, r);
    return target_valid(validity(), p, r);
}

int AppHost::target_kind(int p, int r) const {
    return slot_or(links().target_kind, ::is::hud::target_kind(p, r), p, r);
}

TargetValidity AppHost::validity() {
    TargetValidity v;
    v.ship_pool = w().roles.ships;
    v.player = w().player;
    v.allocated = [](int p) { return p >= 0 && p < world::kPoolCount ? int{w().pools.allocated(p)} : 0; };
    // A record the port's pool does not hold reads `state` 1 [DESIGN].
    v.state = [](int p, int r) {
        return p >= 0 && p < world::kPoolCount && r >= 0 && r < w().pools.records(p)
                   ? int{w().pools.rec(p, r).state}
                   : 1;
    };
    v.held_by_ambulance = [](int r) { return r >= 0 && r < world::kShipCount ? int{w().ship(r).held_by_ambulance} : 0; };
    // The defender entry DGROUP:0x52ec + 0x24·r (world/defenders.h); past the 32 entries it
    // reads 0 [DESIGN ADR 0016 decision 2] (M5 s5).
    v.def_state = [](int r) { return int{world::defender_table(world::current()).at(r).state}; };
    v.def_pool = [](int r) { return int{world::defender_table(world::current()).at(r).owner_pool}; };
    v.def_rec = [](int r) { return int{world::defender_table(world::current()).at(r).owner_rec}; };
    v.targetable_hazard = [](int r) { return world::targetable_hazard(w(), r); };
    return v;
}

// DGROUP:0x9498 + 1 [BYTES seg11:0x24e3-0x2514 seg3:0x14d]: the World's counter.
void AppHost::bump_bad_index() {
    if (links().bump_bad_index) return links().bump_bad_index();
    w().pools.bad_index_count = world::add16(w().pools.bad_index_count, 1);
}

std::string AppHost::target_title() const { return slot_or(links().target_title, target_title_); }
std::string AppHost::target_name() const { return slot_or(links().target_name, target_name_); }
std::string AppHost::target_affiliation() const { return slot_or(links().target_affiliation, target_affiliation_); }
std::string AppHost::message_sender() const { return slot_or(links().message_sender, hud_screen().message.sender); }
std::string AppHost::message_line1() const { return slot_or(links().message_line1, hud_screen().message.line1); }
std::string AppHost::message_line2() const { return slot_or(links().message_line2, hud_screen().message.line2); }

// seg13:0x5a6a's record fields (Info::target_picture): the object record, the pool-0 icon
// record DGROUP:0x57a8 + 0x23·rec, seg13:0x371c, DGROUP:0x9324, DGROUP:0x9208 and DGROUP:0x131c,
// INI ShipAnim (default 1) [BYTES seg6:0xd0a seg13:0x5c67], read as world/pilot_host_win32.cpp's
// ship_anim reads it. The canvas's icon strip is the briefing entry's DGROUP:0x3a02.
bool AppHost::cell(int p, int r, CellInputs& out) const {
    if (links().cell) return links().cell(p, r, out);
    if (p < 0 || p >= world::kPoolCount || r < 0 || r >= w().pools.records(p)) return false;
    const world::ObjectRecord& o = w().pools.rec(p, r);
    out = CellInputs{};
    out.kind = target_kind(p, r);
    out.ship_pool = w().roles.ships;
    out.detail = w().detail;
    out.ship_anim = g.ini ? g.ini->get_int(settings::kGameSection, "ShipAnim", 1) : 1;
    out.obj.state = o.state;
    out.obj.extent = o.extent;
    out.obj.size = o.size;
    out.obj.gap = o.gap;
    out.obj.src_y = o.src_y;
    out.obj.race_status = o.race_status;
    if (p == 0 && r < world::kIconRecords) {
        const world::IconRecord& ic = w().icons[static_cast<std::size_t>(r)];
        out.icon.effect_countdown = ic.effect_countdown;
        out.icon.flame_frame = ic.flame_frame;
        out.icon.shattered = ic.shattered;
        fill_fragment_inputs(r, out);
    }
    // Pool 7: record 0's word +0x10 (seg13:0x5d2f) and the logo strip DGROUP:0x39e8[5]
    // (M4 s1 SCREENS).
    if (p == 7 && w().pools.records(7) > 0) out.pool7_src_x = w().pools.rec(7, 0).src_x;
    // The ship pool: ship words +0x50 and +0xe8, object word +0x28 (seg13:0x5c22 case 14)
    // (M5 s3 fixer).
    const bool ship = p == w().roles.ships && r < world::kShipCount;
    if (ship) {
        const world::ShipRecord& s = w().ships[static_cast<std::size_t>(r)];
        out.ship_slot = s.sprite_slot;
        out.cloaked = s.cloaked;
        out.obj_frame = o.frame;
    }
    // Pools 2 and 9: the object word +0x28, DGROUP:0xb6a and pool 2's entry state DGROUP:0x52fe
    // + 0x24·r (seg13:0x5c22 cases 2 and 9) (M5 s5).
    if (p == 2 || p == 9) {
        out.obj_frame = o.frame;
        out.colour_offset = world::effect_state(world::current()).colour_offset;
        if (p == 2) out.def_state = world::defender_table(world::current()).at(r).state;
    }
    // Pool 8: the object word +0x28 and the entry word +0x1e (DGROUP:0x3d6e + 0x34·r), the slot of
    // seg13:0x5c22's case 8 (hud/target.h plan_hazard_picture) (M5 s6 IMAGES).
    if (p == 8) {
        out.obj_frame = o.frame;
        out.hazard_slot = world::hazard_entry(w(), r).image_slot();
    }
    HudScreen& screen = hud_screen();
    if (screen.canvas) {
        screen.canvas->set_image(Img::kIconStrip, world::icon_strip());
        // DGROUP:0x39e8, DGROUP:0x3a14 and the slot of entry word +0x1e
        if (p == 2) screen.canvas->set_image(Img::kDefSheet, world::slot_image(world::current(), 0));
        if (p == 9) screen.canvas->set_image(Img::kVirusCells, world::slot_image(world::current(), 0x16));
        if (p == 8) screen.canvas->set_image(Img::kHazardSheet, world::slot_image(world::current(), out.hazard_slot));
        // Slot 14 + r, the icon's own image (hud/icon_images.h) (M4 s5 ICONS).
        if (p == 0 && r < world::kIconRecords)
            screen.canvas->set_image(Img::kIconOwn, world::slot_image(world::current(), world::kIconOwnSlot + r));
        if (ship) screen.canvas->set_image(Img::kShipSprite, world::slot_image(world::current(), out.ship_slot + 0x28));
        // The wave's slot 5 when the world holds one, else the renderer's seg10:0x39a8 strip
        // (650 x 52, 14 logo cells), as the briefing's canvas takes it [DESIGN].
        if (p == 7) {
            gfx::ImagePtr strip = world::slot_image(world::current(), 5);
            if (!strip && g.gfx) strip = gfx::logo_strip(*g.gfx);
            screen.canvas->set_image(Img::kLogoStrip, strip);
        }
    }
    return true;
}

// seg13:0x5e05: seg10:0x6c02(500, 0, -1); the original loads and deletes it at each call
// [BYTES seg13:0x5e05 seg13:0x5e8a], the port keeps the one image [DESIGN] (M4 s4 fixer B).
bool AppHost::gate_picture() {
    HudScreen& screen = hud_screen();
    if (!screen.canvas || !g.gfx) return false;
    if (!gate_image_ && !gate_failed_) {
        try {
            gate_image_ = g.gfx->load_graphic(CellPlan::kGateGraphic, 0, -1);
        } catch (const std::exception& x) {
            if (!gate_failed_) app::log(std::string("hud: graphic 500 (seg13:0x5e05): ") + x.what());
            gate_failed_ = true;
            return false;
        }
    }
    screen.canvas->set_image(Img::kGatePicture, gate_image_);
    return gate_image_ != nullptr;
}

bool AppHost::fragment(int k) {
    HudScreen& screen = hud_screen();
    if (!screen.canvas) return false;
    gfx::ImagePtr im = fragment_image(k);
    screen.canvas->set_image(Img::kFragment, im);
    return im != nullptr;
}

void AppHost::cell_drawn() {
    HudScreen& screen = hud_screen();
    if (!screen.canvas) return;
    for (const Img lent : kLentImages) screen.canvas->set_image(lent, nullptr);
}

int AppHost::game_mode() const { return slot_or(links().game_mode, int{w().kind}); }

void AppHost::draw_race(Canvas& c) {
    if (links().draw_race) links().draw_race(c);
}

int AppHost::player_target_pool() const {
    return slot_or(links().player_target_pool, int{w().ship(w().player).target_pool});
}

int AppHost::player_target_rec() const {
    return slot_or(links().player_target_rec, int{w().ship(w().player).target_rec});
}

// seg13:0x2206 (hud/target.h next_target) on the World: the visible list of the last
// visibility pass, the player's heading +0x28, DGROUP:0x1e50. The last contact DGROUP:0x943e
// / 0x9440 / 0x52d8 has no writer in the port (seg8:0x4817, seg8:0x6286, seg8:0x761c are
// M4): 0, 0, 0 as in the file [OPEN].
int AppHost::next_target() {
    if (links().next_target) return links().next_target();
    world::World& wd = w();
    NextTargetInputs in;
    in.ship_pool = wd.roles.ships;
    in.player = wd.player;
    if (in.ship_pool < 0 || in.ship_pool >= world::kPoolCount ||
        in.player >= wd.pools.records(in.ship_pool))
        return -1;
    in.heading = wd.ship_object(wd.player).frame;
    in.now = g.game.now();
    in.visible = wave_visible();
    NextTargetHost nh;
    nh.point = [](int p, int r) {
        if (p < 0 || p >= world::kPoolCount || r < 0 || r >= w().pools.records(p)) return Point{};
        const world::ObjectRecord& o = w().pools.rec(p, r);
        return Point{o.scr_x, o.scr_y};
    };
    nh.direction16 = [](int num, int den) {
        return int{world::direction16(static_cast<std::int16_t>(num), static_cast<std::int16_t>(den))};
    };
    nh.accept = [this](int p, int r) { return target_ok(p, r); };
    nh.distance = [this, &in](int p, int r) { return distance(p, r, in.ship_pool, in.player); };
    nh.in_use = [this](int p) { return in_use(p); };
    return ::is::hud::next_target(in, nh);
}

// seg3:0xf4(ship, pool, rec) as far as the HUD knows it, until links().set_target holds the
// whole routine: the ship's target words, the target display's object and texts, and the
// repaint [BYTES seg3:0x102-0x1ae seg3:0x259-0x26c seg3:0x41f-0x440]. The texts that
// seg3:0x1542, seg13:0x218a and seg17:0x8e60 make, and seg7:0x65aa, are [OPEN].
void AppHost::set_target(int s, int p, int r) {
    if (links().set_target) return links().set_target(s, p, r);
    if (s < 0 || s >= world::kShipCount) return;
    world::ShipRecord& ship = w().ship(s);
    ship.target_pool = static_cast<std::int16_t>(p);  // seg3:0x10a: +0x3e
    ship.target_rec = static_cast<std::int16_t>(r);   // seg3:0x111: +0x40
    if (s != w().player) return;                       // seg3:0x115-0x11b
    Hud* h = hud();
    if (!h) return;
    h->info().mark(0).pool = p;  // seg3:0x122: DGROUP:0x6e54
    h->info().mark(0).rec = r;   // seg3:0x128: DGROUP:0x6e52
    if (!target_ok(p, r) && target_kind(p, r) == 0) {  // seg3:0x12c-0x14d
        bump_bad_index();
        return;
    }
    target_affiliation_.clear();  // seg3:0x150-0x165: DGROUP:0x13be, DGROUP:0x13bf
    target_title_.clear();
    target_name_.clear();
    if (p == -1) {  // seg3:0x16a-0x1ae: strings 2205 and 2206, dead in the original: a pool of
                    // -1 fails both target checks above (structs.md target_pool; C081)
        target_title_ = lang(0x89d);
        target_name_ = lang(0x89e);
    } else if (p == world::kPoolShips && r >= 0 && r < world::kShipCount) {
        // seg3:0x1cb-0x256 (the literal 14): the design name seg3:0x1542(0, 14, r, buf, 0)
        // into DGROUP:0x8718 at the tail [BYTES seg3:0x1d3-0x1e4 seg3:0x41f-0x428]; DGROUP:0x960a
        // = string 2207 in Demon's Gate, 322 for a ship of the player's design team, else
        // seg13:0x218a(its team) [BYTES seg3:0x1e7-0x244]; DGROUP:0x9628 = seg17:0x8e60(r)
        // [BYTES seg3:0x247-0x253] (M5 s3 integrate; read for the integration, no verifier
        // has checked it).
        target_name_ = ship_design_name(r);
        const int tr = world::design_team(w(), w().ship(r).design_index);
        if (w().handover.demons_gate != 0)
            target_affiliation_ = lang(0x89f);
        else if (tr == world::design_team(w(), w().ship(w().player).design_index))
            target_affiliation_ = lang(0x142);
        else
            target_affiliation_ = app::ini_team_name(tr);
        target_title_ = ship_pilot_name(r);
    } else if (p == 0 && r >= 0 && r < world::kIconRecords) {
        // seg3:0x259-0x2c6: the icon's file name (DGROUP:0x57b4 + 0x23·rec), then
        // seg3:0x1542(0, 0, rec, buf, 0) "Icon N" and string 2208 or 2209 by byte +0x53
        // appended by lstrcat (hud/target.h) [BYTES seg3:0x27f seg3:0x28d seg3:0x2b1 seg3:0x2bd
        // seg3:0x428].
        target_title_ = w().icons[static_cast<std::size_t>(r)].name;
        target_name_ = icon_label(lang(0x98), r);
        if (r < w().pools.records(0))
            if (const int id = icon_suffix_id(w().pools.rec(0, r).capturable)) target_name_ += lang(id);
    } else if (p == 1 && r >= 0 && r < static_cast<int>(w().fragment_icon.size())) {
        // The icon fragment: its icon's file name and string 892 (hud/target.h
        // fragment_target_texts) [BYTES seg3:0x2cf-0x2ed seg3:0x40b-0x428] (M4 s3 fixer, FUEL
        // request 3). An icon index outside the table names nothing [DESIGN].
        const int icon = w().fragment_icon[static_cast<std::size_t>(r)];
        const std::string name =
            icon >= 0 && icon < world::kIconRecords ? w().icons[static_cast<std::size_t>(icon)].name : std::string();
        const FragmentTexts t = fragment_target_texts(name, lang(kStringIconFragment));
        target_title_ = t.target_title;
        target_name_ = t.target_name;
    } else if (p == 7) {
        // seg3:0x3aa-0x3d0: string 2211 "INNER SPACE" into the buffer (after a discarded
        // seg3:0x1542) and string 2212 "COMMAND" into DGROUP:0x960a [BYTES seg3:0x3b4
        // seg3:0x3c7].
        target_name_ = lang(0x8a3);
        target_affiliation_ = lang(0x8a4);
    } else if (p == 2) {
        // seg3:0x2f0-0x393: "Defender" + string 2210 (none in ENG_LANG.DLL: empty), and "Icon N"
        // or the owner ship's design name (hud/defender_draw.h defender_target_lines) (M5 s5).
        const world::Defender& e = world::defender_table(world::current()).at(r);
        const TargetLines t = defender_target_lines(lang(0x9a), lang(0x8a2), e.owner_pool, e.owner_rec,
                                                    lang(0x98), ship_design_name(e.owner_rec));
        target_name_ = t.target_name;
        target_affiliation_ = t.target_affiliation;
    } else if (p == 9) {
        target_name_ = virus_target_lines(lang(0xaa)).target_name;  // seg3:0x3d7-0x3db, seg3:0x40b-0x428 (M5 s5)
    } else if (p == 8) {
        // seg3:0x3e3-0x3f9 -> seg3:0x40b: seg3:0x1542(0, 8, rec, buf, 0) into DGROUP:0x8718; seg3:0x0
        // has let through only a kind-2 record with a weapon above 0, and DGROUP:0x960a and
        // DGROUP:0x9628 stay empty [BYTES seg3:0x3e3-0x3f9 seg3:0x40b-0x428] (M5 s6 IMAGES).
        target_name_ = hud_screen().message_host->name(8, r);
    } else if (target_kind(p, r) != 0) {
        // seg3:0x3fb-0x419: an exit gate (seg13:0x371c != 0), string 585 "Exit Gate"
        // (hud/target.h gate_label) (M4 s4 fixer B).
        target_name_ = gate_label(lang(kStringExitGate));
    } else {
        log_once("the target texts of pool " + std::to_string(p) + " (seg3:0x1542)");
    }
    h->info().invalidate(kInfoTarget);  // seg3:0x42d-0x440
    refresh_object(p, r);               // seg3:0x449: seg7:0x65aa(pool, rec)
}

// seg7:0x65aa(pool, rec) [BYTES seg7:0x65aa-0x6621]: the icon column's row, the watch
// window (M5), and the left display's picture when its mark (DGROUP:0xa76 - 2) holds the
// object.
void AppHost::refresh_object(int p, int r) {
    if (p == 0) icon_column_row(r);  // seg7:0x64ac(0, 1, rec)
    else if (p == w().roles.ships && r != w().player)
        smart_row(r, 1);  // seg13:0x6450(0, 1, r) [BYTES seg7:0x65cb-0x65e2] (M5 s4 integrate, WATCH binding 5)
    Hud* h = hud();
    if (!h) return;
    const int m = info_mode();
    if (m != kModeTarget && m != kModeMessage) return;
    const Mark& k = h->info().mark(m - 2);
    if (k.pool == p && k.rec == r) h->info().target_picture_now();  // seg13:0x58dc(0, 1)
}

// seg13:0x2577-0x25aa: (+0x00, +0x02) when word +0x1a != 0, else seg8:0x29ea of the world
// position dword +0x04 (world::flight_to_screen).
Point AppHost::screen_point(int p, int r) const {
    if (links().screen_point) return links().screen_point(p, r);
    if (p < 0 || p >= world::kPoolCount || r < 0 || r >= w().pools.records(p)) return Point{};
    const world::ObjectRecord& o = w().pools.rec(p, r);
    if (o.on_screen != 0) return Point{o.scr_x, o.scr_y};
    const world::ScreenPoint s = world::flight_to_screen(o.x, o.y);
    return Point{s.x, s.y};
}

Point AppHost::player_point() const {
    if (links().player_point) return links().player_point();
    // A player outside the ship pool's records reads (0, 0) [DESIGN ADR 0016 decision 2].
    if (!world::rec_ok(w().pools, w().roles.ships, w().player)) return Point{};
    const world::ObjectRecord& p = w().pools.rec(w().roles.ships, w().player);
    return Point{p.scr_x, p.scr_y};  // +0x00, +0x02 [BYTES seg13:0x25b0-0x25cb]
}

// seg8:0x19b0 is Pascal with num at [bp+6]: seg13:0x25c6 pushes dx first and dy last, so
// num = dy and den = dx [BYTES seg13:0x25c6 seg13:0x25d2 seg13:0x25d3].
int AppHost::direction16(int dx, int dy) const {
    if (links().direction16) return links().direction16(dx, dy);
    return world::direction16(static_cast<std::int16_t>(dy), static_cast<std::int16_t>(dx));
}

int AppHost::in_use(int p) const {
    if (links().in_use) return links().in_use(p);
    return p >= 0 && p < world::kPoolCount ? w().pools.in_use(p) : 0;
}

// seg8:0x285a on the two records' world positions (world::distance_cells).
int AppHost::distance(int pa, int ra, int pb, int rb) const {
    if (links().distance) return links().distance(pa, ra, pb, rb);
    const world::ObjectRecord& a = w().pools.rec(pa, ra);
    const world::ObjectRecord& b = w().pools.rec(pb, rb);
    std::int16_t dx = 0, dy = 0;
    return world::distance_cells(a.x, a.y, b.x, b.y, dx, dy);
}

// seg3:0x65e code 3 on the World's pool-8 side table (M3 s3 fixer) [BYTES seg3:0x6a2-0x6b8].
bool AppHost::targetable_hazard(int r) const {
    return slot_or(links().targetable_hazard, world::targetable_hazard(w(), r), r);
}

int AppHost::ships_in_use() const { return slot_or(links().ships_in_use, 0); }
bool AppHost::watch_window() const { return slot_or(links().watch_window, false); }

void AppHost::draw_mark2() {
    if (links().draw_mark2) links().draw_mark2();
}

void AppHost::demo_mark() { run(links().demo_mark); }
void AppHost::pin_player() { run(links().pin_player); }
void AppHost::draw_player() { run(links().draw_player); }
void AppHost::command_line_changed() { run(links().command_line_changed); }
void AppHost::draw_command_line() { run(links().draw_command_line); }
void AppHost::radar() { run(links().radar); }
void AppHost::radar_centre() { run(links().radar_centre); }

// DGROUP:0xa76 is the World's info_mode, which the flight role shares.
int AppHost::info_mode() const { return w().info_mode; }
void AppHost::set_info_mode(int m) { w().info_mode = static_cast<std::int16_t>(m); }

world::World& AppHost::w() { return world::current(); }

void AppHost::log_once(const std::string& what) {
    if (logged_.insert(what).second) app::log_todo(what, "seg3:0xf4");
}

void AppHost::run(const std::function<void()>& f) {
    if (f) f();
}

void refresh_object(int pool, int rec) { hud_screen().host.refresh_object(pool, rec); }

}  // namespace is::hud
#endif
