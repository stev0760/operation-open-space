// The wave set-up's hooks (hooks.h): the state-1 load, the briefing entry's world part and the wave
// start, wired around the briefing's own state-1 and state-3 hooks (src/briefing/hooks.cpp). Win32
// only: the host build compiles this file empty.
#ifdef _WIN32
#include "world/hooks.h"
#include "world/design_words.h"
#include "world/player_sheet.h"
#include "world/race_post.h"
#include "world/shots.h"

#include <windows.h>

#include "platform/handles_win32.h"

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/debug_run.h"
#include "app/game_ini.h"
#include "app/ship_dir.h"
#include "app/store_string.h"
#include "app/todo_once.h"
#include "audio/audio.h"
#include "base/ascii.h"
#include "base/dialog_door.h"
#include "briefing/hooks.h"
#include "app/sound.h"
#include "assets/asset_store.h"
#include "formats/icon_source.h"
#include "formats/ships.h"
#include "gfx/gfx_win32.h"
#include "nav/parts_win32.h"
#include "nav/fs.h"
#include "nav/fs_win32.h"
#include "nav/nav_win32.h"
#include "nav/nav_draw.h"
#include "shell/geometry.h"
#include "shell/rng.h"
#include "world/draw.h"
#include "world/effects.h"
#include "world/flight_hooks.h"
#include "world/fuel_balls.h"
#include "world/gate_exit.h"
#include "world/icon_effects.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/module_win32.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/tether.h"
#include "world/setup.h"
#include "world/setup_state_win32.h"
#include "world/update.h"
#include "world/visit.h"

namespace is::world {

namespace {

using app::g;
using app::log;
using app::log_caught;

SetupState& setup_state() { return *g.world_module->setup; }

}  // namespace

World& current() { return *g.world_module->world; }
void on_wave_start(std::function<void(World&)> f) { setup_state().on_wave_start = std::move(f); }
void on_briefing_placement(std::function<void(World&)> f) { setup_state().on_placement = std::move(f); }
void on_load_graphics(std::function<void(World&)> f) { setup_state().on_load_graphics = std::move(f); }
void on_hazard_images(std::function<std::optional<std::int16_t>(World&, const HazardImageRequest&)> build,
                      std::function<void(int)> weapon, std::function<void(World&)> evict) {
    setup_state().on_hazard_image = std::move(build);
    setup_state().on_hazard_weapon = std::move(weapon);
    setup_state().on_hazard_evict = std::move(evict);
}
void on_roster_build(std::function<void(World&, int)> f) { setup_state().roster_build = std::move(f); }
bool run_roster_build(World& w, int mode) {
    if (!setup_state().roster_build) return false;
    setup_state().roster_build(w, mode);
    return true;
}
// DGROUP:0x9704 + 0xad·n, design word +0x32 [BYTES seg14:0x1e35-0x1e8f] (roster_build.h
// design_fill_portable).
std::int16_t design_mass(int design) {
    return design >= 0 && design < kShipCount ? current().design_ratings[static_cast<std::size_t>(design)].mass
                                              : std::int16_t{0};
}
WaveEndLinks& wave_end_links() { return *g.world_module->wave_end_links; }

namespace {

// The player's ship of seg14's set-up seg14:0x0(-1) at the placement seg9:0x6624
// (src/world/roster.h for the order): the set-up's player alone (ship_setup_minimal), the roster
// choice (the fresh record of wave 1 with seg14:0x2300's MainShip pick, or DGROUP:0x931c's
// record), the design seg14:0x1b84 (flight.h flight_design, apply_flight_design with roster byte
// +0x33, rating.h) from the SHP record that roster +0x00 names and its MASTER.BOD body, the
// roster -> ship fill seg14:0x1430 (roster.h ship_from_roster: systems, weapons, ammo, fuel,
// credit and resources carried from the last wave end, no refill), the cell sizes, and
// seg16:0x3784(i, 1) only for a fresh ship, wave 1 or a restored first wave (roster.h
// purchase_due / purchase_pass) [BYTES seg14:0x232-0x47e seg14:0x1430-0x1b82 seg14:0xd1a-0xd32].
// The ship sheet (seg14:0x11a8 through ISPACE.DLL ordinal 2) belongs to the placement's
// seg14:0x0(-1) at the briefing entry: the drawing side builds it in its on_briefing_placement
// hook (briefing_entry) [BYTES seg9:0x688a seg14:0xd32]. seg11:0xae94's weapon slot +0x18 runs
// at the wave start (src/hud/wave_win32.cpp, World::picture_due) [BYTES seg9:0x6951].
void ship_setup_player_only(World& w);

// seg14:0x3eda, seg14:0x0(-1), seg14:0x4074 at seg9:0x6624 [BYTES seg9:0x6883 seg9:0x688a
// seg9:0x6890]: the whole roster through the program's RosterHost (src/hud roster_host_win32.cpp,
// roster_build.h build_wave_roster). Without the drawing side
// or the game files, the player alone as before (ship_setup_player_only).
void ship_setup_player(World& w) {
    setup_state().roster_placed = false;
    if (g.store && run_roster_build(w, -1)) {
        setup_state().roster_placed = true;
        return;
    }
    ship_setup_player_only(w);
}

void ship_setup_player_only(World& w) {
    ship_setup_minimal(w);
    ShipRecord& s = w.ship(w.player);
    ObjectRecord& o = w.ship_object(w.player);
    // seg14 gives a ship record radar_draw seg11:0x37a0 and the radar brush of design word
    // DGROUP:0x96fe + 0xad·n, which seg14:0x1e08 sets to 7 on every path (the player's own
    // marker takes WHITE_BRUSH) [BYTES seg14:0x2141 seg14:0x20d7 seg14:0x1e08]
    // (the radar's player marker), its on_damage seg8:0x45e0 and its
    // on_destroy seg16:0x8e4 [BYTES seg14:0x2158 seg14:0x212a].
    o.radar_draw.set(kRadarShip);
    o.radar_brush = 7;
    o.on_damage.set(kDamageShip);
    o.on_destroy.set(kDestroyShip);
    s.sprite_slot = w.player;  // seg14:0xd0a: ship word +0x50 = i, the image slot 0x28 + i [BYTES seg14:0xd03-0xd0a]
    if (!g.store) return;
    try {
        std::string name = "EAGLE";
        if (g.ini) name = g.ini->get_string(settings::kGameSection, "MainShip", "EAGLE", 20);
        const assets::Ships ships = g.store->ships(app::wave_ship_dir());
        // DGROUP:0x380c: INI ThePlayer, 12 bytes (shell.md "Player name") [BYTES seg10:0x8c].
        const std::string pilot = app::ini_pilot();
        const RosterPlacement rp = roster_placement(w, ships.ships, ships.bodies, name, g.rng, pilot);
        if (rp.pick.rewrite && g.ini) {
            // seg14:0x2300's `MainShip=TRANSFORMER` [BYTES seg14:0x240a seg14:0x2420].
            g.ini->set(settings::kGameSection, "MainShip", "TRANSFORMER");
            app::save_ini();
        }
        if (rp.fresh_roster)
            log("world: ship set-up: fresh roster, MainShip \"" + rp.pick.name + "\" -> SHP index " +
                std::to_string(rp.pick.index) + " (DGROUP:0x95b4 = " + std::to_string(w.new_ship_score) + ")");
        if (rp.shp_index < 0) {
            log("world: ship set-up: MASTER.SHP holds no record [OPEN]");
            return;
        }
        const fmt::ShipRecord* shp = &ships.ships.records[static_cast<std::size_t>(rp.shp_index)];
        const fmt::BodyRecord* body = ships.body(*shp);
        if (!body) {
            log("world: ship set-up: no MASTER.BOD body for " + shp->name + " [OPEN]");
            return;
        }
        const RosterRecord* r = roster_at(w, s.roster_index);
        // seg14:0x1b84 inside seg14:0x1430 [BYTES seg14:0x14e5]; the turn takes roster +0x33
        // for a ship with a record [BYTES seg14:0x2274-0x22a7].
        const FlightDesign d = flight_design(shp->thruster, shp->armor, body->strength_base,
                                             body->byte_1c, body->byte_1d, body->flags, shp->flags);
        apply_flight_design(s, o, d, w.player_game != 0, static_cast<std::uint32_t>(app::now_tick()),
                            r ? std::int16_t{r->powerup[1]} : std::int16_t{0});
        // seg14:0x1b84 stores SHP word +0x1f, the ship's hit sound, in the design word +0x2e
        // (DGROUP:0x9700 + 0xad n) and in object word +0x42. seg8:0x45e0 plays the design word
        // through seg10:0x7944 on every hit, since DGROUP:0xb0a stays 0, and does not read +0x42
        // there (0x07 for TRANSFORMER) (structs.md Callbacks of the ship pool, The ship's hit
        // sound; C085) [BYTES seg14:0x1e18 seg14:0x1e2d seg14:0x20c0 seg14:0x20d3 seg8:0x49bc]
        // [BYTES MASTER.SHP] [ORACLE core-0001] [ORACLE probe-0001].
        o.hit_sound = static_cast<std::int16_t>(shp->hit_sound);
        // The design words of seg13:0x33d6 (rating.h).
        const int dn = s.design_index >= 0 && s.design_index < kShipCount ? s.design_index : 0;
        w.design_ratings[static_cast<std::size_t>(dn)] = design_rating(*shp, *body);
        w.design_ratings[static_cast<std::size_t>(dn)].mass = d.mass;  // +0x32 [BYTES seg14:0x1e8f]
        w.design_names[static_cast<std::size_t>(dn)] = shp->name;     // +0x70 [BYTES seg14:0x209e]
        // seg14:0x1b84's D, design +0x3c, from BOD +0x1a [BYTES seg14:0x2055-0x208b], and the body
        // bytes seg14:0x11a8's design tail and seg8:0x2cd8's recompute read (design_words.h).
        set_design_body(w, dn, body->byte_1a, static_cast<std::int8_t>(body->byte_1e),
                        static_cast<std::int8_t>(body->byte_1f));
        {
            DesignWordSet dw = design_words(w, dn);
            dw.wing_band = design_band(body->byte_1a, w.size);
            set_design_words(w, dn, dw);
        }
        // seg14:0x1430's roster -> ship fill (roster.h) [BYTES seg14:0x1430-0x1b82].
        ship_from_roster(w, w.player, *shp);
        // seg14:0x0's three muzzle-table calls run after the sheet build and the +0x2a store of
        // the same iteration: briefing_entry, after the placement hook
        // (s5-weapons-verify.md claim 46).
        // seg14:0xd1a-0xd32: seg16:0x3784(i, 1) for a fresh ship, wave 1 or the restored first
        // wave; it repairs to 100, sets the gun flags +0x24 / +0xe0 / +0xe1 from +0x0a and the
        // wings, and fills the tank (the oracle's wave 1: systems 100, +0x24 = 1, +0xe0 = +0xe1 =
        // 1, fuel 0x528 for TRANSFORMER; structs.md Ship records, Probe values, C035) [BYTES
        // seg14:0xd32 seg16:0x3468 seg16:0x3e80] [ORACLE probe-0001]. In later waves every value
        // above comes from the roster (core-0001's
        // 39, 9, 39, 1) [ORACLE core-0001].
        // It runs before the cell sizes: seg14:0x0's iteration calls seg16:0x3784 at seg14:0xd32
        // and reaches the size step seg14:0xbcb-0xc04 only after it (seg14:0xd75 -> seg14:0xb86
        // without a roster record, seg14:0xd79-0xd9d -> seg14:0xbb1 with one),
        // so seg16:0x35ec's ship word +0x20 = object `size` - 2 reads the record before any size
        // is written: -2, with +0x22 = 1, as core-0001, core-0005 and core-0006 read through the
        // wave (structs.md Ship records +0x20) [BYTES seg14:0xd32 seg14:0xd75 seg14:0xbe5
        // seg16:0x35ec-0x35fb] [ORACLE core-0005].
        w.sheet_due = purchase_due(w, rp.fresh_ship);  // the sheet's path (C067)
        if (w.sheet_due) purchase_pass(w, w.player, 1);
        // The cell sizes +0x20, +0x22, +0x24 (seg14:0x11a8's raw side and gap, seg14:0x0's
        // scaling; setup.h ship_cell_raw, ship_cell_sizes). The raw side is the body DIB's
        // height; TRANSFORMER's #4000 60 is 132 x 33, so Size 1 gives extent 264 and size 33,
        // which the oracle's entry origin (2796, 11188 - 30 (F - 1)) and its cell box
        // DGROUP:0x1e5c = (514, 343, 543, 372) need [ORACLE probe-0001]. A body
        // from a .DIB file (+0x21 = 0xffff, read from +0x23) is [OPEN] here.
        if (body->bitmap_id != fmt::kBodyBitmapFromFile) {
            const fmt::Dib dib = g.store->sprite(body->bitmap_id);
            const ShipCellRaw raw = ship_cell_raw(static_cast<std::int16_t>(dib.height));
            setup_state().raw_side = raw.side;  // object +0x22 before seg14:0x0's size step [BYTES seg14:0xb97]
            ship_cell_sizes(o, raw, w.size);
            // With a roster record seg14:0x11a8 writes the raw side and gap to roster bytes
            // +0x7a / +0x7b (s1-sprite.md claim 14), the class size of the briefing's ship page
            // [BYTES seg14:0x131c seg14:0x1337 seg17:0x22b9-0x22e3].
            if (RosterRecord* rr = roster_at(w, s.roster_index)) {
                rr->size = static_cast<std::uint8_t>(raw.side);
                rr->gap = static_cast<std::uint8_t>(raw.gap);
            }
            o.src_y = o.gap;  // seg9:0x6624's +0x12 = +0x24 follows (setup_place.cpp place)
        } else {
            log("world: ship set-up: body " + body->name + " reads a .DIB file [OPEN]; no cell size");
        }
        log("world: ship set-up: the player flies " + shp->name + " (wave " + std::to_string(w.wave) +
            (rp.fresh_roster ? ", fresh roster" : "") + ", thrust " + std::to_string(s.thrust) + ", drag " +
            std::to_string(s.drag) + ", turn " + std::to_string(s.turn) + ", mass " + std::to_string(o.mass) +
            ", fuel " + std::to_string(s.fuel) + ", systems " + std::to_string(s.engine_health) + "/" + std::to_string(s.gun_health) +
            "/" + std::to_string(s.thruster_health) + "/" + std::to_string(s.special_health) + ")");
    } catch (const std::exception& x) {
        log_caught(std::string("world: ship set-up: ") + x.what());
    }
}

std::unique_ptr<SetupHost> make_host() {
    auto h = std::make_unique<SetupHost>(g.rng, *setup_state().walker, *setup_state().icons);
    h->now = [] { return static_cast<std::uint32_t>(app::now_tick()); };
    h->log = [](const std::string& s) { log(s); };
    h->recentre = [](World& w) { recentre_view(w); };  // seg8:0x0 (flight role)
    h->ship_setup = [](World& w) { ship_setup_player(w); };  // seg14
    // The design team word DGROUP:0x970a + 0xad·n (roster_build.h design_team).
    h->design_type = [](int design) { return design_team(current(), design); };
    // The load's DEF sheet and virus cells (hooks.h on_load_graphics).
    h->load_graphics = [](World& w) {
        if (setup_state().on_load_graphics) setup_state().on_load_graphics(w);
    };
    // The placement's hazard pictures (hooks.h on_hazard_images).
    h->hazard_image = setup_state().on_hazard_image;
    h->hazard_weapon_image = setup_state().on_hazard_weapon;
    h->evict_hazard_images = setup_state().on_hazard_evict;
    h->music = [](int track, int flag) { g.sound->music(track, flag); };        // seg10:0x7480
    h->preload_sound = [](int id) { is::sound::play_at(id, 0, 0, 5); };         // seg10:0x754a, mode 5
    h->race_map = [](World& w) {
        if (wave_links().race_map) wave_links().race_map(w, false);
    };
    return h;
}

// What Enter hands over (nav.md "Values handed to the wave set-up"), into the World.
void take_handover(World& w, const nav::Handover& v) {
    w.handover.directory = v.directory;
    w.handover.demons_gate = static_cast<std::int16_t>(v.demons_gate);
    w.handover.race = static_cast<std::int16_t>(v.race);
    w.handover.duel = static_cast<std::int16_t>(v.duel);
    w.race.difficulty = static_cast<std::int16_t>(v.difficulty);
    w.race.opponent = static_cast<std::int16_t>(v.opponent);
    w.race.laps = static_cast<std::int16_t>(v.laps);
}

// The laps, DGROUP:0x9ea0, are one word of the original, and a race that the generator draws writes it as Enter does:
// Navigation's copy follows, because an Enter without a choice of laps leaves the word as it stands [BYTES
// seg9:0x3ae5-0x3afd seg6:0x3426].
void hand_laps_back(const World& w) { g.nav_parts->state().handover.laps = w.race.laps; }

// The values the set-up reads from the program: the play area, the INI keys and Enter's
// hand-over.
void read_inputs(World& w, bool new_entry) {
    w.W = static_cast<std::int16_t>(g.area.w);
    w.H = static_cast<std::int16_t>(g.area.play_h);
    if (g.ini) {
        const auto& k = settings::kGameSection;
        // DGROUP:0x9156 is not read here: its INI reads are the start-up's (seg6:0xaf8,
        // dialogs/hooks.cpp) and the load's DGROUP:0x92e2 reread (state1, rescale.h
        // load_size_reread) [BYTES seg6:0xaf8-0xb07 seg9:0x23e4-0x2418].
        w.detail = static_cast<std::int16_t>(g.ini->get_int(k, "Detail", 3));   // DGROUP:0x9208
        w.complex = static_cast<std::int16_t>(g.ini->get_int(k, "Complex", 0)); // DGROUP:0x8ff8
        std::string path = g.ini->get_string(k, "Path", "", 100);               // DGROUP:0x8f7a
        if (!path.empty() && path.back() != '\\') path += '\\';
        w.program_path = path;
        const std::string drive = g.ini->get_string(k, "Drive", "C", 10);
        char c = drive.empty() ? 'C' : drive[0];
        c = ascii_upper(c);
        w.drive_offset = static_cast<std::int16_t>(c - 'C');  // DGROUP:0x94ac
    }
    if (g.ini) {
        // DGROUP:0x8ff2 `Bright` and the star count DGROUP:0x9154 of seg6:0xe36; the copy into
        // DGROUP:0x9152 (seg6:0xb0d) at the state-1 load [DESIGN: the port reads the INI at the
        // wave's entries] [BYTES seg6:0xe36 seg6:0xe88 seg6:0xea3].
        w.bright = static_cast<std::int16_t>(g.ini->get_int(settings::kGameSection, "Bright", 0));
    }
    // seg6:0xe36 runs once per INI read in the original; the port reads at every entry, so it
    // starts each time from the count before its first run (a Detail outside 0 ... 3 keeps it,
    // and Bright must not take one more each entry) [DESIGN].
    if (!w.star_base_set) {
        w.star_base = w.star_wanted;
        w.star_base_set = true;
    }
    w.star_wanted = star_count_for(w.detail, g.ini ? w.bright : std::int16_t{0}, w.star_base);
    if (new_entry) w.star_count = w.star_wanted;
    // DGROUP:0x8ffe, the dissolve step of the same routine seg6:0xdaa (capture.h dissolve_step_for)
    // [BYTES seg6:0xe41 seg6:0xe4f seg6:0xe5d seg6:0xe6b-0xe78].
    w.dissolve_step = dissolve_step_for(w.detail, w.dissolve_step);
    w.edition = static_cast<std::int16_t>(g.edition.edition);  // DGROUP:0x920c (shell.md "Editions")
    w.plus = static_cast<std::int16_t>(g.edition.plus);      // DGROUP:0x11aa (shell/edition.h)
    w.player_game = 1;  // DGROUP:0x95bc: the port has no demo yet
    // DGROUP:0x94a6, the icon count of Navigation's last selection (seg6:0x4368's sum), which
    // the generator and the debriefing read [BYTES seg6:0x589b seg9:0x70e7].
    w.directory_icons = static_cast<std::int16_t>(g.nav->selection().pane.icons);
    nav::Handover v = g.nav_parts->state().handover;
    if (v.directory.empty()) {
        // No Enter yet: the IS_TEST_BRIEFING directory of the briefing's test hook, else the INI
        // Drive root, as the briefing takes them [DESIGN].
        const char* t = std::getenv("IS_TEST_BRIEFING");
        if (t && *t && std::string(t) != "1")
            v.directory = t;
        else
            v.directory = std::string(1, static_cast<char>('C' + w.drive_offset)) + ":\\";
        if (!v.directory.empty() && v.directory.back() != '\\') v.directory += '\\';
    }
    // Enter's words are written once per accepted Enter and kept through both generator runs, the
    // state-1 load's and the briefing entry's, and through the next waves of the directory: a race
    // that the first run draws (DGROUP:0x94e, 0x94a8, 0x94aa and 0x9ea0) is a race for the second,
    // and the directory record DGROUP:0x94a2 and its DGROUP:0x94b0 stay [BYTES seg6:0x36b6
    // seg9:0x3214 seg9:0x10d4 seg9:0x3b12 seg9:0x3db6].
    const nav::Accepted& acc = g.nav->last_accepted();
    if (acc.serial != 0) {
        if (acc.serial != setup_state().enter_serial) {
            setup_state().enter_serial = acc.serial;
            take_handover(w, v);
            w.added = acc.added ? 1 : 0;
            w.record = static_cast<std::int16_t>(acc.record < 0 ? 0 : acc.record);
        }
    } else if (new_entry) {
        // No Enter (IS_TEST_BRIEFING): the port finds the record by the path, once per state-1
        // load; a path not seen in this run is new [DESIGN] (nav.md: NAV-19's records are not
        // saved yet).
        int index = -1;
        for (std::size_t i = 0; i < setup_state().paths.size(); ++i)
            if (setup_state().paths[i] == v.directory) index = static_cast<int>(i);
        w.added = index < 0 ? 1 : 0;
        if (index < 0) {
            setup_state().paths.push_back(v.directory);
            index = static_cast<int>(setup_state().paths.size()) - 1;
        }
        w.record = static_cast<std::int16_t>(index);
        take_handover(w, v);
    }
    w.dir();
}

// ---- the strip DGROUP:0x3a02 (seg10:0x5b30, seg9:0x1d2, seg9:0x352)

void run_ops(HDC dc, const std::vector<nav::Op>& ops) {
    for (const nav::Op& o : ops) {
        switch (o.kind) {
        // Each case's owner and guards end with its block: the old object back into the DC, then
        // the created one deleted.
        case nav::Op::Kind::kLine: {
            const platform::UniquePen pen(CreatePen(PS_SOLID, 1, static_cast<COLORREF>(o.colour)));
            const platform::SelectGuard pen_selected(dc, pen.get());
            MoveToEx(dc, o.x0, o.y0, nullptr);
            LineTo(dc, o.x1, o.y1);
            break;
        }
        case nav::Op::Kind::kRect: {
            const platform::UniquePen pen(CreatePen(PS_SOLID, 1, static_cast<COLORREF>(o.colour)));
            const platform::SelectGuard pen_selected(dc, pen.get());
            const platform::SelectGuard brush_selected(  // a stock brush, borrowed
                dc, GetStockObject(o.filled ? LTGRAY_BRUSH : NULL_BRUSH));
            Rectangle(dc, o.x0, o.y0, o.x1, o.y1);
            break;
        }
        case nav::Op::Kind::kPixel:
            SetPixel(dc, o.x0, o.y0, static_cast<COLORREF>(o.colour));
            break;
        case nav::Op::Kind::kFill:
            if ((o.colour & 0xFFFFFFu) == 0) {
                PatBlt(dc, o.x0, o.y0, o.x1, o.y1, BLACKNESS);
            } else {
                const platform::UniqueBrush b(CreateSolidBrush(static_cast<COLORREF>(o.colour)));
                const platform::SelectGuard brush_selected(dc, b.get());
                PatBlt(dc, o.x0, o.y0, o.x1, o.y1, PATCOPY);
            }
            break;
        case nav::Op::Kind::kText: {
            const platform::UniqueFont f(
                CreateFontA(o.height, o.width, 0, 0, o.weight, 0, 0, 0, 0, 0, 0, 2, 0x22, o.face.c_str()));
            const platform::SelectGuard font_selected(dc, f.get());
            const UINT align = SetTextAlign(dc, o.align);
            const COLORREF tc = SetTextColor(dc, static_cast<COLORREF>(o.colour));
            const COLORREF bk = SetBkColor(dc, static_cast<COLORREF>(o.bk));
            const int mode = SetBkMode(dc, o.opaque ? OPAQUE : TRANSPARENT);
            TextOutA(dc, o.x0, o.y0, o.text.c_str(), static_cast<int>(o.text.size()));
            SetBkMode(dc, mode);
            SetBkColor(dc, bk);
            SetTextColor(dc, tc);
            SetTextAlign(dc, align);
            break;  // the font out of the DC, then deleted
        }
        }
    }
}

void build_strip(const World& w) {
    setup_state().strip.reset();
    if (!g.gfx || w.strip_slots <= 0) return;
    try {
        setup_state().strip = g.gfx->create_image(strip_x(w.strip_slots), 44);  // seg10:0x5b30
    } catch (const std::exception& x) {
        log_caught(std::string("world: icon strip: ") + x.what());
        return;
    }
    HDC dc = gfx::surface_dc(*setup_state().strip);
    PatBlt(dc, 0, 0, strip_x(w.strip_slots), 44, BLACKNESS);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = fmt::kIconCell;
    bi.bmiHeader.biHeight = -fmt::kIconCell;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    for (int s = 0; s < w.strip_slots && s < kIconRecords; ++s) {
        const IconSlot& c = w.strip[static_cast<std::size_t>(s)];
        if (c.kind == IconSlot::Kind::kIcon)
            StretchDIBits(dc, strip_x(s), 6, 32, 32, 0, 0, 32, 32, c.cell.bgra.data(), &bi,
                          DIB_RGB_COLORS, SRCCOPY);
        else if (c.kind == IconSlot::Kind::kPlaceholder)
            run_ops(dc, nav::placeholder(strip_x(s), c.flag, 32, 6, c.name, w.drive_offset));
    }
    GdiFlush();
}

// ---- the entries

// seg10:0x0's load (seg9:0x22b4(0)) after the briefing's state-1 set-up (the greeting).
void state1(shell::GameState&) {
    World& w = current();
    bolt_state(w).pending = 0;  // DGROUP:0x1016 = 0, not DGROUP:0x1036 (lightning.h, O13) [BYTES seg10:0x31]
    read_inputs(w, true);
    program_reset_game_images();  // seg10:0x522(0) and seg10:0x1fb2 [BYTES seg10:0x44-0x51]
    // seg9:0x22b4(0)'s LOADING branch: the DGROUP:0x92e2 reread of INI `Size`, which frees the
    // image table so the load's builders make every image at the new Size; without the flag the
    // wave loads at the Size in force, and a pending DGROUP:0x103c rescales it in the first frame
    // [BYTES seg9:0x22e9 seg9:0x23e4-0x2418].
    program_load_size_reread(g.ini ? g.ini->get_int(settings::kGameSection, "Size", 1) : 1);
    w.wave = static_cast<std::int16_t>(briefing::wave());
    auto h = make_host();
    state1_load(w, *h);
    hand_laps_back(w);
    setup_state().loaded = true;
}

// seg2:0x1b96 -> seg9:0xc06 -> seg9:0x5cca, or seg9:0x5cca from the debriefing timer.
void briefing_entry() {
    World& w = current();
    read_inputs(w, false);
    w.wave = static_cast<std::int16_t>(briefing::wave());
    if (setup_state().loaded) {
        new_game(w);  // seg9:0xc06 runs only on the state-change path
        // seg9:0xc06's tail: the logo strip made again at a Size other than 1 (slot 5, which the
        // ambulance and the target picture read with Size-scaled words) [BYTES seg9:0xd38-0xd5c].
        program_new_game_logo();
    }
    setup_state().loaded = false;
    if (setup_state().icons) setup_state().icons->clear();
    const std::int16_t restored = w.restored;  // the placement clears it when it is done
    auto h = make_host();
    enter_briefing(w, *h);
    hand_laps_back(w);
    bolt_state(w).pending = 0;  // DGROUP:0x1016 = 0, not DGROUP:0x1036 (lightning.h, O13) [BYTES seg9:0x5ddc]
    // No object is in the visible list yet, and no entry or vanish effect of the wave before runs on:
    // their table is emptied at the wave's start.
    frame_globals().visible_count = 0;          // [BYTES seg9:0x5ddf]
    frame_globals().entry_effects_running = 0;  // [BYTES seg9:0x5de2]
    // seg9:0x6624's seg14:0x0(-1) builds the sheets (seg16:0x3784 -> seg16:0x3468 ->
    // seg14:0x11a8, only under World::sheet_due and roster.h placement_rebuilds_sheet's tests)
    // and the flame strips (seg10:0x5d3c) inside the briefing entry, before the text [BYTES
    // seg9:0x5e5d seg9:0x688a seg14:0xc7e seg14:0xd32 seg16:0x362b]: the drawing side registers
    // that work here.
    if (setup_state().on_placement) setup_state().on_placement(w);
    // seg14:0x0's per-ship tail for the player (player_sheet.h placement_tail) [BYTES seg14:0xd86-0xd94
    // seg14:0xb97-0xba9 seg14:0xc42-0xc54 seg14:0xc84 seg14:0xcdc]; the RosterHost's ship_tail ran
    // it for every ship inside seg14:0x0(-1). It belongs to the placement, so it reads DGROUP:0x92e4 as that saw it.
    if (!setup_state().roster_placed) {
        w.restored = restored;
        placement_tail(w, w.player, setup_state().raw_side, shot_state(w));
        w.restored = 0;
    }
    // The game-start session has a copy of the word, which goes with it [BYTES seg9:0x698f].
    if (wave_end_links().clear_restored) wave_end_links().clear_restored();
    build_strip(w);
    flush_icon_plans(w);  // seg10:0x506c, seg7:0x233c(0, k, 0) and seg9:0x94ba on the new strip (world/icon_effects.h)
    bind_flight_world(&w);
    setup_state().briefed = true;
}

// seg9:0x60bc after the briefing's own part.
void wave_start() {
    World& w = current();
    auto h = make_host();
    start_wave(w, *h);
    setup_state().briefed = false;
    wave_started();  // the latch's taps from the briefing are gone
    // seg11:0x3cc2(player) and the rest of seg9:0x60bc's tail (src/hud) [BYTES seg9:0x64ba].
    if (setup_state().on_wave_start) setup_state().on_wave_start(w);
}

// ---- The hosts of the gate exit and the wave end

app::TodoOncePerSite todo_once;

// seg10:0x754a(id, pool, rec, mode) through the one sound wrapper (app/sound.h); the
// mode-1 point is the flight role's audio source (flight_hooks.cpp sound_source).
void play_object(int id, int pool, int rec, int mode) { is::sound::play_at(id, pool, rec, mode); }

class ProgramGateHost final : public GateExitHost {
public:
    void sound(int id, int pool, int rec, int arg) override { play_object(id, pool, rec, arg); }
    void destroy(int pool, int rec) override { destroy_object(pool, rec); }  // seg12:0x274a
    // seg12:0x22cf-0x22d6 (fuel_balls.h pool5_gate).
    void pool5_slot(int rec) override { pool5_gate(collide_globals(), rec); }
    void removed(int pool, int rec) override {
        if (pool == 0 || pool == 14) return;  // a no-op for pools 0 and 14 (s1-end.md 1c.6)
        // seg7:0x2080 on the program's World (missile.h recount_in_use): the in-use count drops
        // past the record, so the ambulance's pool 7 reads 0 after its vanish and the next H is
        // not refused as busy [BYTES seg7:0x2080].
        (void)rec;
        recount_in_use(current().pools, pool);
    }
    // seg7:0x5ae8 on the program's World (capture.h icon_counted) unless a link replaces it.
    void icon_counted(int rec, int arg) override {
        if (wave_end_links().icon_counted) return wave_end_links().icon_counted(rec, arg);
        World& w = current();
        ::is::world::icon_counted(w, rec, arg, w.roles.ships);
    }
    void refresh_object(int pool, int rec) override {
        if (wave_end_links().refresh_object) return wave_end_links().refresh_object(pool, rec);
        todo_once("icon column row", "seg7:0x65aa");
    }
    void message(int ship, int id) override {
        if (wave_end_links().message) return wave_end_links().message(ship, id);
        todo_once("message " + std::to_string(id), "seg3:0x6ec");
    }
    // The vanish's seg7:0x19d6 -> seg12:0x3778 (draw.h draw_lines with tether.h's hooks).
    void lines() override { draw_lines(current(), current().roles.ships, kDcWindow, program_link_hooks(current())); }
    void menu_refresh() override {  // seg2:0x170e (hud/defender_menu.h) [BYTES seg7:0x19fa]
        run_menu_refresh();
    }
    // W(weapon)+0x1e from the World's weapon words (collide.h weapon_word) [BYTES seg7:0x1988].
    std::int16_t weapon_lifetime(int weapon) override { return weapon_word(current(), weapon, ww::kLifetime); }
    std::string lang(int id) override { return app::store_string_unlogged(id); }
};

class ProgramWaveEndHost final : public WaveEndHost {
public:
    void music(int code, int arg) override {
        g.sound->music(code, arg);
        log("music seg10:0x7480(" + std::to_string(code) + ", " + std::to_string(arg) + ") at the wave end");
    }
    void reset_sounds() override {
        g.sound->reset_slots();
        log("sound reset: ISPACE ordinal 7 command 2 (seg10:0x7db8) at the wave end");
    }
    void close_watch_windows() override {
        if (wave_end_links().close_watch_windows) return wave_end_links().close_watch_windows();
        todo_once("watch windows", "seg13:0x65f2");
    }
    void clear_restored() override {
        if (wave_end_links().clear_restored) return wave_end_links().clear_restored();
        todo_once("DGROUP:0x92e4 in the session", "seg9:0x6ceb");
    }
    void delete_wave_objects() override {
        if (wave_end_links().delete_fragments) return wave_end_links().delete_fragments();
        todo_once("the 32 objects DGROUP:0x4e94", "seg9:0x1092");
    }
    void free_buffer(int pool, int rec) override {
        if (!setup_state().entry_context) return;
        EntryContext c = setup_state().entry_context();
        entry_buffer_free(c, pool, rec);  // seg12:0x26a4
    }
    void close_hud() override {
        if (wave_end_links().close_hud) return wave_end_links().close_hud();
        todo_once("the HUD windows", "seg11:0x2f0");
    }
    void release_wave_dcs() override { release_icon_images(current()); }  // seg7:0x49b6 (world/icon_effects.h)
    void black_client() override {
        if (g.gfx && !g.gfx->surface().empty())
            PatBlt(gfx::surface_dc(*g.gfx), 0, 0, g.area.w, g.area.h, BLACKNESS);  // [BYTES seg9:0x6d7a]
    }
    void free_blocks() override {}  // seg6:0x7266: the port holds no such blocks [DESIGN]
    void flame_off(int ship) override { briefing_flame(current(), 0, ship); }  // seg11:0xb09c(0, i)
    void meal_check() override { todo_once("the meal re-check", "seg10:0x9672"); }
    // seg6:0x885c(0, 0) [BYTES seg9:0x31f0 seg7:0x687] [DESIGN ADR 0014].
    void save_lastgame() override {
        if (wave_end_links().save_lastgame) return wave_end_links().save_lastgame();
        todo_once("LASTGAME (ADR 0014)", "seg6:0x885c");
    }
    void debriefing_started() override {
        if (setup_state().on_debriefing) setup_state().on_debriefing(current());
    }
    void history_box() override {
        if (wave_end_links().history_box) return wave_end_links().history_box();
        // seg16:0x68d6(main, 2328, 2329): string 2328 + 2329, caption "Inner Space"
        // (DGROUP:0x9690), MB_ICONEXCLAMATION [BYTES seg16:0x68ed seg16:0x6904 seg16:0x691b].
        ProgramGateHost h;
        const std::string text = h.lang(2328) + h.lang(2329);
        log("history MessageBox seg16:0x68d6: " + text);
        g.doors.dialogs->box({"history", g.main, platform::widen(text), L"Inner Space", MB_ICONEXCLAMATION});
    }
    // State 8: WaveEndHost's default calls hall_entry_slot(), which src/hall/hooks.cpp fills.
    void post_race_records() override { post_race_at_wave_end(current(), program_race_records()); }  // race_post.h
    // seg7:0x5fa-0x608: state 6, DGROUP:0x914a = 0, seg16:0xcfe(1) (visit.h visit_links().enter,
    // bound by src/hud).
    void ambulance_enter() override {
        if (visit_links(current()).enter) return visit_links(current()).enter();
        todo_once("the ambulance's state 6", "seg7:0x5fa");
    }
    void delete_demo_game() override { todo_once("the demo's seg6:0x92b8", "seg7:0x64d"); }
    // seg9:0x2e97-0x2f74 on the program's World with MASTER.SHP (roster.h roster_ratings)
    // [BYTES seg9:0x2e97].
    void roster_ratings() override {
        try {
            if (!g.store) return todo_once("the roster rating loop without the asset store", "seg9:0x2e97");
            const assets::Ships ships = g.store->ships(app::wave_ship_dir());
            ::is::world::roster_ratings(current(), ships.ships);
        } catch (const std::exception& x) {
            log_caught(std::string("world: roster ratings: ") + x.what());
        }
    }
};

// seg10:0x3864 for the program: the World's roster and directory records (roster.h
// free_game_blocks) and Navigation's copy of the directory records, which stands for the same
// block DGROUP:0x94ae with its count DGROUP:0x94a4 and its index DGROUP:0x94a2.
void free_game_records() {
    // A wave that is given up reaches this twice, from the game-over entry and from the state
    // teardown, as the original calls seg10:0x22e at both; the second call finds nothing.
    const bool held = !current().roster.empty() || !current().records.empty() || (g.nav && !g.nav->records().list.empty());
    free_game_blocks(current());
    if (g.nav) {
        g.nav->records().list.clear();
        g.nav->records().current = 0;
    }
    if (held) log("world: seg10:0x3864 the roster and the directory records freed");
}

}  // namespace

std::unique_ptr<GateExitHost> make_gate_host() { return std::make_unique<ProgramGateHost>(); }
std::unique_ptr<WaveEndHost> make_wave_end_host() { return std::make_unique<ProgramWaveEndHost>(); }

void set_entry_context(std::function<EntryContext()> f) { setup_state().entry_context = std::move(f); }
void on_debriefing(std::function<void(World&)> f) { setup_state().on_debriefing = std::move(f); }

void run_gate_exit(int pool, int rec, std::uint32_t now) {
    if (setup_state().entry_context) {
        EntryContext e = setup_state().entry_context();
        GateExitCtx c{current(), now, *g.world_module->gate_host, &e};
        gate_exit(c, pool, rec);
    } else {
        GateExitCtx c{current(), now, *g.world_module->gate_host, nullptr};
        gate_exit(c, pool, rec);
    }
}

void run_vanish_end(int pool, int rec, std::uint32_t now) {
    if (setup_state().entry_context) {
        EntryContext e = setup_state().entry_context();
        GateExitCtx c{current(), now, *g.world_module->gate_host, &e};
        vanish_end(c, pool, rec);
    } else {
        GateExitCtx c{current(), now, *g.world_module->gate_host, nullptr};
        vanish_end(c, pool, rec);
    }
}

DeadlineResult run_wave_deadlines(shell::GameState& s) {
    auto h = make_host();
    WaveEndCtx c{current(), s, *g.world_module->wave_end_host, h.get()};
    const DeadlineResult r = wave_deadlines(c);
    if (r == DeadlineResult::kEndPass) log("wave: the tick's deadline block ended the pass (seg7:0x5ce-0x707)");
    return r;
}

gfx::ImagePtr icon_strip() { return setup_state().strip; }
void rebuild_icon_strip() { build_strip(current()); }
bool roster_placed() { return setup_state().roster_placed; }
std::filesystem::path program_ship_dir() { return app::wave_ship_dir(); }

}  // namespace is::world

namespace is::app {

void install_world_hooks(App& app) {
    using namespace is::world;
    setup_state().fs = std::make_unique<nav::Win32Fs>();
    if (g.debug_run) g.debug_run->map_tree(*setup_state().fs);
    setup_state().walker =
        std::make_unique<nav::Walker>(*setup_state().fs, [](const std::string& s) { app::log("world fs " + s); });
    setup_state().icons = std::make_unique<Win32IconReader>(*setup_state().fs);
    set_world_rng(current(), app.rng);
    power_on(current());
    // The guards of ADR 0016 decision 2, those of src/gfx included, and the roster routines' stubs
    // log through the program's TODO facility (base/guard.h).
    set_guard_todo([](const std::string& what, const char* address) { todo_once(what, address); });
    // DGROUP:0x1e84 in one store: the shell's state-9 case reads World::scores_due.
    app.game.bind_scores_due(&current().scores_due);
    auto& h = app.game.hooks();
    // The state-1 entry: seg10:0x0 (the greeting, then the load) or seg9:0x60bc after the
    // briefing (the briefing's part, then the ships).
    auto prev_wave = h.enter[shell::kWave];
    h.enter[shell::kWave] = [prev_wave](shell::GameState& s) {
        const bool start = setup_state().briefed;
        // seg10:0x0 for state 1: seg10:0x6e76(8, 0) at seg10:0x37 (scheme 8 in mode 0, which
        // puts the ramps at 103 ... 192, so the border tiles' trace colour c3af00 is entry
        // 126) and seg10:0x6e4c at seg10:0x3f, before the greeting and the load seg9:0x22b4 at
        // seg10:0xad (s4-draw.md 3.2) [BYTES seg10:0x35 seg10:0x37 seg10:0x3f
        // seg10:0xad].
        if (!start && g.gfx) {
            g.gfx->palette_scheme(8, 0);
            g.gfx->palette_animate();
        }
        if (prev_wave) prev_wave(s);
        if (start)
            wave_start();
        else
            state1(s);
    };
    // The briefing entry: the world part of seg9:0x5cca runs before the briefing's text, as the
    // load, the icon fill and the placement precede it [BYTES seg9:0x5d3c seg9:0x5d66 seg9:0x5e5d].
    auto prev_brief = h.enter[shell::kBriefing];
    h.enter[shell::kBriefing] = [prev_brief](shell::GameState& s) {
        briefing_entry();
        if (prev_brief) prev_brief(s);
    };
    // seg9:0x6cc4(arg) for the Hall of Justice's phase 10, seg9:0x6cc4(1) [BYTES seg16:0x6a57-0x6ad1]
    // (wave_end.h debrief_entry_slot).
    debrief_entry_slot(current()) = [](shell::GameState& s, int arg) {
        auto sh = make_host();
        WaveEndCtx c{current(), s, *g.world_module->wave_end_host, sh.get()};
        debrief_entry(c, arg);
    };
    // seg9:0xd6c's design clear (roster_build.h game_over_designs) [BYTES seg9:0xdb4-0xdca].
    auto prev_over = h.game_over;
    h.game_over = [prev_over](shell::GameState& s) {
        if (prev_over) prev_over(s);
        game_over_designs(current());
        // seg9:0xd6c -> seg10:0x22e -> seg10:0x3864: the roster and the directory records end with
        // the game [BYTES seg9:0xda9 seg10:0x256 seg10:0x386e-0x38d6] [ORACLE gameover-0001].
        free_game_records();
        // seg9:0xd6c -> seg10:0x22e's key loop [BYTES seg9:0xda9 seg10:0x2ae-0x2c9].
        reset_hazard_keys(current().hazard_keys);
    };
    auto prev_teardown = h.teardown;
    h.teardown = [prev_teardown](shell::GameState& s) {
        if (prev_teardown) prev_teardown(s);
        // seg10:0x1fe calls seg10:0x22e(1) only when the state being left is 1 (state 0 takes
        // seg15:0x5932, the others nothing) [BYTES seg10:0x208-0x222]; the teardown runs before the
        // state word changes (shell/game_state.cpp).
        if (s.state() == shell::kWave) {
            free_game_records();  // seg10:0x3864 [BYTES seg10:0x256]
            // seg10:0x22e frees what the wave's objects own when the wave is left without its
            // debriefing: the vanish buffers first, the icons' own images last. A record caught
            // in a vanish would keep its buffer's bitmap and DC for the rest of the run, since
            // the next set-up clears the record's word.
            free_wave_buffers(current(), *g.world_module->wave_end_host);  // [BYTES seg10:0x269-0x29d]
            // seg10:0x22e [BYTES seg10:0x2cb-0x301] (effects.h)
            release_piece_sources(current(), effect_state(current()));
            reset_hazard_keys(current().hazard_keys);  // seg10:0x22e's key loop [BYTES seg10:0x2ae-0x2c9]
            g.world_module->wave_end_host->delete_wave_objects();  // seg9:0x1092 [BYTES seg10:0x31e]
            g.world_module->wave_end_host->release_wave_dcs();  // seg7:0x49b6 [BYTES seg10:0x323]
        }
        setup_state().briefed = false;  // a state change leaves the wave or its briefing
        setup_state().loaded = false;
    };
}

}  // namespace is::app
#endif
