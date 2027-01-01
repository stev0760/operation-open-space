// The wave set-up (setup.h, docs/re/world.md "Wave set-up"). Each routine cites its original;
// the readings that go beyond world.md await a verifier. Portable.
// This file: the new game, the load seg9:0x22b4 and the entries. The generator is in
// setup_generate.cpp, the record templates in setup_templates.cpp, the programs and icons in
// setup_icons.cpp, the placement in setup_place.cpp.
#include "world/setup.h"

#include "base/arith16.h"
#include "briefing/debriefing.h"
#include "nav/dir_offsets.h"
#include "world/ambulance.h"
#include "world/collide.h"
#include "world/commands.h"
#include "world/damage.h"
#include "world/defenders.h"
#include "world/draw.h"
#include "world/flight.h"
#include "world/hazard_classes.h"
#include "world/icon_effects.h"
#include "world/pilot.h"
#include "world/player_tick.h"
#include "world/purchases.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/setup_internal.h"
#include "world/view.h"

#include <cstdio>
#include <string>

namespace is::world {

namespace {

// The tracks a wave can start with [BYTES seg9:0x65b1-0x65d4].
constexpr std::int16_t kMusicWave = 1;
constexpr std::int16_t kMusicLineUp = 3;  // a race's, until the gun (race.cpp kMusicRace)
constexpr std::int16_t kMusicDuel = 7;    // Demon's Gate's too

}  // namespace

void log_setup(SetupHost& h, const std::string& s) {
    if (h.log) h.log(s);
}

std::uint32_t setup_now(SetupHost& h) { return h.now ? h.now() : 0; }

ObjectRecord& pool_object(World& w, int pool, int i) { return w.pools.rec(pool, i); }

DirView directory_view(World& w) { return DirView(w.dir()); }

void power_on(World& w) {
    w.teaching_waves = {1, 1, 1, 1, 1, 2};
    w.warrant = 0;
    w.violence = 0;
    w.budget_spent = 0;
}

void new_game(World& w) {
    // seg9:0xc06, world.md "New-game reset" [BYTES seg9:0xc06 seg9:0xc56]. The rating, 0xa1cd,
    // 0xa1cf, the bytes 0xa193 ... 0xa196 and the DGROUP:0x4eec table
    // [BYTES seg9:0xc3e seg9:0xc44 seg9:0xc4e seg9:0xc52 seg9:0xc7f seg9:0xc97 seg9:0xc9d seg9:0xca5
    // seg9:0xcb0 seg9:0xcc8].
    w.budget_spent = 0;
    if (w.restored == 0) {
        w.score = 0;
        w.rating = 0;
        w.warrant = -1;
        w.killers.fill(-1);
        w.wave = 0;
        w.race.won = 0;
        w.race.last_wave = 0;
        w.w93ac = 0;
        w.wa1cd = 0;
        w.violence = 100;
        w.wa1cf = 1;
        w.ba193.fill(1);
    }
    w.teaching_waves.fill(1);
    w.teaching_waves[5] = 2;  // DGROUP:0x990
    // On every path (claim 28): bytes DGROUP:0xa18f ... 0xa192 = 1, DGROUP:0x953e ... 0x9541 = 0,
    // DGROUP:0x9542 + k = DGROUP:0x9564 + k = 0 for k = 1 ... 26, DGROUP:0x9563 = 0 and
    // DGROUP:0xa161 = 0xff [BYTES seg9:0xcd7 seg9:0xcdd seg9:0xcee seg9:0xcfe-0xd07 seg9:0xd14
    // seg9:0xd18 seg9:0xd25 seg9:0xd33]. The dword DGROUP:0x5018 = -1 at
    // seg9:0xcdd is the SCORE panel's (src/hud panels.h score_shown) [OPEN: its reset].
    w.ba18f.fill(1);
    // The shop's to-do flags live in purchases.h Shop, their one home
    // [DESIGN]; this clears only the bytes seg9:0xc06 clears (not the powerups 0x955d ... or
    // UNIFY 0x957f).
    {
        Shop& sh = shop(w);
        sh.basic = sh.wing = sh.refuel = sh.double_guns = 0;  // DGROUP:0x953e ... 0x9541
        for (int k = 1; k <= 26; ++k) {
            sh.bought[static_cast<std::size_t>(k)] = 0;  // DGROUP:0x9542 + k
            sh.sold[static_cast<std::size_t>(k)] = 0;    // DGROUP:0x9564 + k
        }
        sh.new_body = 0;  // DGROUP:0x9563
    }
    w.arrest_crime = 0xff;
    // The death and the passage deadlines, on every path [BYTES seg9:0xd28
    // seg9:0xd2b seg9:0xd2f].
    w.scores_due = 0;
    w.wave_end_due = 0;
}

// ---------------------------------------------------------------- the load seg9:0x22b4

// seg9:0x2828 as the load calls it, for wave 0 [BYTES seg9:0x241e seg9:0x2426], world.md
// "seg9:0x2828" and "DGROUP:0x9346".
// Its DGROUP:0x91f8 > 0 path, the wave's result with the flame of every ship put out, runs at a wave's end alone:
// wave_end.cpp wave_into_directory [BYTES seg9:0x2b14-0x2b22 seg9:0x2e5c-0x2e69].
void wave0_followups(World& w, SetupHost& h) {
    shell::Rng& rng = h.rng;
    auto type_of = [&h](const ShipRecord& s) -> int16_t {
        return h.design_type ? h.design_type(s.design_index) : int16_t{0};
    };
    // The per-ship seg13:0x2688 reads the roster (M5) [OPEN]. A ship of design type 7 sets the
    // local flag [bp - 0x16] [BYTES seg9:0x2839 seg9:0x2855 seg9:0x285b
    // seg9:0x2862].
    bool type7 = false;
    for (int i = 0; i <= w.last_ship && i < kShipCount; ++i)
        if (type_of(w.ship(i)) == kTeamEnforcers) type7 = true;
    // The DGROUP:0x9346 rule [BYTES seg9:0x29d6 seg9:0x29e3 seg9:0x29ea
    // seg9:0x29f1 seg9:0x29fb seg9:0x2a05 seg9:0x2a09].
    for (int i = 0; i <= w.last_ship && i < kShipCount; ++i) {
        const ShipRecord& s = w.ship(i);
        if (s.alive != 0 && type_of(s) == kTeamEnforcers && ship_b(s, pw::kClass) == 0 && s.order_pool == 14 && s.order_rec == w.player)
            w.warrant = w.ship(w.player).roster_index;
    }
    if (w.violence < 50)
        w.violence_class = 3;
    else if (w.violence < 180)
        w.violence_class = 2;
    else if (w.violence < 400)
        w.violence_class = 1;
    else
        w.violence_class = 0;
    w.patrol_wanted = 0;
    const int16_t n = w.crimes_session;
    // [bp - 8]: a negative DGROUP:0x964a reaches seg9:0x2ac1 with it unset; the port draws
    // nothing there [DESIGN] [BYTES seg9:0x2ab5 seg9:0x2aba seg9:0x2ac1].
    int a = 0;
    if (n == 0)
        a = 1;
    else if ((0 < n && n < 5))
        a = 2;
    else if (n < 5 || 8 < n) {
        if (n < 9 || 15 < n) {
            if (n >= 16) a = 4;
        } else if (1 < w.violence_class && !type7) {  // [BYTES seg9:0x2aa6 seg9:0x2aad]
            a = 3;
        } else {
            a = 4;
        }
    } else {
        a = 3;
    }
    static constexpr int kChance[5] = {0, 20, 50, 80, 0};
    if (a >= 1 && a <= 3) {
        if (mod16_or_zero(rng.rand(), 100) < kChance[a]) w.patrol_wanted = 1;
    } else if (a == 4) {
        w.patrol_wanted = 1;
    }
    if (w.wave == 0) w.patrol_wanted = 0;
}

std::int16_t race_base_handicap(std::int16_t complexity, std::int16_t level) {
    if (complexity == 2 || (complexity == 1 && level > 8)) return 1;
    return (complexity == 0 && level > 3) || level < 4 ? std::int16_t{2} : std::int16_t{3};
}

void load(World& w, SetupHost& h) {
    // Roles and resets [BYTES seg9:0x22c2-0x22e0].
    w.roles = wave_roles(false);
    // The DEMO command line's DScale draw (seg9:0x237e) needs the DEMO command line, which the
    // port does not run [DESIGN].
    if (w.wave == 0) wave0_followups(w, h);
    for (ShipRecord& s : w.ships) {  // [BYTES seg9:0x2430-0x2480]
        s.hit_stamps[0] = s.hit_stamps[1] = s.hit_stamps[2] = s.hit_stamps[3] = s.hit_stamps[4] = 0;
        for (int j = 0; j < 8; ++j) {
            set_ship_b(s, pw::kFight0 + j, 0);
            set_ship_b(s, pw::kGrudge0 + j, 0);
        }
    }
    w.hit_stamp.fill(0);
    generate(w, h.rng);
    // DGROUP:0x9432 [BYTES seg9:0x249e-0x24b2].
    w.violence = idiv16(mul16(w.violence, w.violence < 251 ? 9 : 7), 10);
    // The pool counts [BYTES seg9:0x24b5-0x257e].
    Pools& p = w.pools;
    p.set_in_use(0, 8);
    p.set_in_use(1, 0);
    p.set_in_use(2, 0);
    p.set_in_use(w.roles.pool5, 0);
    p.set_allocated(0, 8);
    p.set_allocated(1, 2);
    p.set_allocated(2, shl16(w.pool2_units, 3));
    p.set_in_use(6, 0);
    p.set_in_use(7, 0);
    p.set_in_use(10, 0);
    p.set_in_use(11, 0);
    p.set_in_use(13, 0);
    p.set_allocated(w.roles.pool5, 0);
    p.set_allocated(6, 1);
    p.set_allocated(7, 1);
    p.set_allocated(10, 3);
    p.set_allocated(11, 3);
    p.set_allocated(13, 0);
    int16_t rocks = add16(w.categories[1], w.categories[0]);
    p.set_allocated(kPoolRocks, rocks);
    p.set_in_use(kPoolRocks, rocks);
    p.set_in_use(kPool9, w.categories[3]);
    p.set_allocated(kPool9, w.categories[3]);
    w.small_rocks = w.categories[0];
    if (127 < rocks) {  // the rock clamp [BYTES seg9:0x253c-0x255b]
        p.set_in_use(kPoolRocks, 120);
        p.set_allocated(kPoolRocks, 920);
        w.categories[0] = 60;
        w.categories[1] = 60;
    }
    const int16_t centres = mul16(w.gates, 2);
    p.set_allocated(kPoolGateCentres, centres);
    int16_t posts = add16(add16(w.categories[2], w.categories[4]), centres);
    if (80 < posts) posts = 80;
    p.set_in_use(kPoolGatePosts, posts);
    p.set_allocated(kPoolGatePosts, posts);
    if (w.handover.demons_gate != 0) {  // [BYTES seg9:0x2588-0x2596]
        w.roles.radar_first = 1;
        p.set_in_use(kPoolRocks, 0);
        w.teammates = 0;
        w.opponents = 0;
    }
    if (w.kind == kRaceWave) {  // [BYTES seg9:0x25a3]
        p.set_in_use(2, 0);
        p.set_in_use(kPoolRocks, 0);
        p.set_allocated(2, 0);
        w.race.base_handicap = race_base_handicap(w.complex_class, w.score_level);
    }
    p.set_in_use(kPoolGateCentres, centres);
    // GlobalReAlloc of pools 0 .. DGROUP:0x9324 [BYTES seg9:0x25c0-0x2619].
    for (int q = 0; q <= w.roles.ships; ++q) p.realloc(q);
    apply_templates(w);
    // seg10:0x69a, the defender entries' template (defenders.h) [BYTES seg9:0x2646 seg9:0x264b]
    defender_entry_template(w, defender_table(w));
    // The graphics loads of seg9:0x22b4 are the renderer's [DESIGN]; the two the briefing's pages
    // read (slot 0, the DEF sheet, and slot 0x16, the virus cells) run here, in every load, as the
    // original's chain does at both of its calls [BYTES seg9:0x26a7-0x26b5 seg9:0x2707-0x2710
    // seg9:0x5d3c seg10:0xad].
    if (h.load_graphics) h.load_graphics(w);
    w.crowding = lo16((w.categories[3] + w.categories[4]) * 2 + w.categories[1] + w.categories[2] + w.categories[0]);
    log_setup(h, "world: load seg9:0x22b4 wave " + std::to_string(w.wave) + ": " + describe_counts(w));
}

// ---------------------------------------------------------------- the entries

void state1_load(World& w, SetupHost& h) {
    // seg10:0x0 -> seg9:0x22b4(0) [BYTES seg10:0xad]
    load(w, h);
    // seg10:0x2ffa at seg10:0xb4, after the load: the class table is filled after this first
    // generator run, so a process's first run finds no class and draws none of the 16 + 8 pick
    // draws; the counting run of the briefing entry (seg9:0x5d3c) finds it filled
    // (hazards.md 3.1) [BYTES seg10:0xad-0xb4 seg10:0x2ffa-0x3208].
    fill_hazard_classes(w.classes);
}

namespace {

// The collision context of the briefing's icon calls seg7:0x233c(0, k, 0) and seg7:0x2512:
// their pictures go to icon_effects.h's plans (deferred until the strip's pixels exist,
// icon_effects.h defer_icon_plans); seg7:0x65aa(0, k) draws nothing here, because the IS_ICON
// column DGROUP:0x9458 and the HUD windows are closed at the debriefing entry (seg9:0x6cc4 steps
// 2 and 7, core.md) and not made before wave 1, so seg7:0x64ac returns at once [BYTES
// seg7:0x64be] [DESIGN].
class BriefingIconHost final : public CollideHost {
public:
    explicit BriefingIconHost(World& w) : w_(w) {}
    void icon_crack(const CrackPlan& p) override { icon_draw(w_, p); }
    void refresh_object(int pool, int rec) override { (void)pool, (void)rec; }

private:
    World& w_;
};

struct BriefingIcons {
    BriefingIconHost host;
    WaveGlobals g;
    CollideGlobals c;
    ViewState view;
    std::int16_t collider_pool = 0, collider_rec = 0, rock_heat = 0;
    CollideCtx x;
    BriefingIcons(World& w, shell::Rng& rng)
        : host(w), x{w, g, c, host, view, nullptr, rng, collider_pool, collider_rec, rock_heat} {
        g.size = w.size;  // DGROUP:0x9156
    }
    BriefingIcons(const BriefingIcons&) = delete;
    BriefingIcons& operator=(const BriefingIcons&) = delete;
};

}  // namespace

void icon_overlay_pass(CollideCtx& x) {
    World& w = x.w;
    for (int k = 0; k < kIconRecords; ++k) {
        const std::int8_t mark = w.dir().sbyte(static_cast<std::size_t>(nav::kDirIconOverlay + k));  // `cbw` [BYTES seg9:0x94cd-0x94eb]
        if (mark != 0) icon_overlay(x, k, mark - 1);  // seg7:0x2512(k, byte - 1) [BYTES seg9:0x94ef]
        if (w.dir().byte(static_cast<std::size_t>(nav::kDirIconOverlay + k)) == 2 && k < w.pools.records(kPoolIcons))
            w.pools.rec(kPoolIcons, k).flame = 0x9c;  // [BYTES seg9:0x94f7-0x9519]
        // A kind-2 wave virus-marks the icons: all without rand() at DGROUP:0x9334 = 0, else one in
        // three [BYTES seg9:0x951e-0x9545].
        if (w.kind == 2 && (w.score_level == 0 || mod16_or_zero(x.rng.rand(), 3) == 0)) icon_overlay(x, k, 0);
    }
}

namespace {

// The words a wave starts from at zero, or at none [BYTES seg9:0x5dba-0x5e53].
void clear_wave_words(World& w) {
    // The guns' next aim: the frame counter it is compared with restarts with the wave [BYTES
    // seg9:0x5dc0-0x5dc3].
    w.gun_aim_frame = 0;
    w.inner_demon = 0;
    w.w913a = 0;
    w.w913c = 0;
    w.last_effect = 0;
    w.autopilot = 0;  // [BYTES seg9:0x5dd9]
    // The eight newest hits name no object [BYTES seg9:0x5df0-0x5dff].
    w.hit_pool.fill(0xff);
    w.hit_rec.fill(0);
    w.hit_stamp.fill(0);
    w.pod_recipient.fill(-1);  // [BYTES seg9:0x5e2a-0x5e41]
    // The player's hits and damage in the fights of the wave [BYTES seg9:0x5e43-0x5e53].
    ContactWords& contact = contact_words(w);
    contact.hits_dealt = contact.hits_taken = 0;
    contact.damage_dealt = contact.damage_taken = 0;
}

}  // namespace

void enter_briefing(World& w, SetupHost& h) {
    // seg9:0x5cca [BYTES seg9:0x5cca]
    // The relayout seg2:0xba4 of the entry pins the player's screen position to the play area's
    // centre [BYTES seg9:0x5d14 seg2:0xc38].
    pin_player(w);
    w.placed = 0;  // DGROUP:0x93b0 = 0 [BYTES seg9:0x5d24]
    // The two frame stamps of the virus requests, dwords DGROUP:0x8714 and DGROUP:0x8710, are
    // zeroed: the frame counter they are compared with restarts with the wave
    // [BYTES seg9:0x5d2a-0x5d31].
    player_tick_state(w).virus_goal_frame = 0;
    command_words(w).virus_ask = 0;
    load(w, h);        // seg9:0x22b4(1) [BYTES seg9:0x5d3c]
    w.pools.rec(7, 0).state = 1;  // the ambulance, DGROUP:0x1e14 [BYTES seg9:0x5d42 seg9:0x5d46] (claim 71)
    w.amb_state = 10;
    w.served_ship = -1;
    ambulance_briefing_entry(ambulance_state(w), w);  // DGROUP:0x9e5b = 1, DGROUP:0x1e88 = 0 [BYTES seg9:0x5d35 seg9:0x5d58]
    // seg10:0x5b30: the strip for N = the pool-0 in-use count, blacked [BYTES seg10:0x5b3d].
    w.strip_slots = w.pools.in_use(kPoolIcons);
    for (StripCell& c : w.strip) c = StripCell{};
    // The strip's pictures from here to seg9:0x94ba wait for its pixels (icon_effects.h): a list
    // a missing flush left behind is dropped [DESIGN].
    clear_icon_plans(w);
    defer_icon_plans(w, true);
    fill_icons(w, h);  // seg9:0xb2a [BYTES seg9:0x5d66]
    icon_backup_all(w);  // seg10:0x506c, the bare icons into slot 32 [BYTES seg9:0x5d6b]
    BriefingIcons bi(w, h.rng);
    // seg7:0x233c(0, k, 0) for k < 8 (s5-icons.md 4.3, verified claims 50, 51): each record's
    // `damage` into directory word +0x1d2 + 2k (the -1 of the directory's first seg9:0xb2a stays
    // in the records it did not activate), and the cracks of a damaged icon at the unscaled 32 / 6
    // [BYTES seg9:0x5d70-0x5d8b].
    for (int k = 0; k < kIconRecords; ++k) icon_damage(bi.x, 0, k, 0);
    w.race.tank.fill(-1);          // [BYTES seg9:0x5d8d-0x5da4]
    w.race.centres_unset = 1;      // [BYTES seg9:0x5dba]
    // seg10:0x6308(0xd, -1, -1, -1) [BYTES seg9:0x5da6-0x5db3] (hud/icon_images.h
    // IconImages::strip_rescale); seg9:0x94ba [BYTES seg9:0x94ba] (verified
    // claims 21, 22).
    icon_draw(w, IconStripRescalePlan{w.size});
    icon_overlay_pass(bi.x);
    defer_icon_plans(w, false);
    clear_wave_words(w);
    int16_t live = 0;
    for (int k = 0; k < kIconRecords; ++k)
        if (w.pools.rec(kPoolIcons, k).state == 0) ++live;
    w.budget_spent = add16(w.budget_spent, mul16(live, 4));  // [BYTES seg9:0x5e20-0x5e26]
    w.wave = add16(w.wave, 1);  // [BYTES seg9:0x5e58]
    place(w, h);                // [BYTES seg9:0x5e5d]
    w.wave = sub16(w.wave, 1);  // [BYTES seg9:0x5e60]
    // The pool-2 rewrite [BYTES seg9:0x5e9c-0x5ecd].
    if (live == 0) {
        w.pool2_units = 0;
    } else if (add16(w.budget, 10) < add16(mul16(mul16(live, w.pool2_units), 4), w.budget_spent)) {
        w.pool2_units = idiv16(add16(sub16(w.budget, w.budget_spent), 20), shl16(live, 2));
        if (w.pool2_units < 0) w.pool2_units = 0;
    }
    if (w.complex == 0) {
        if (1 < w.pool2_units) w.pool2_units = 1;
    } else if (w.complex == 1 && 2 < w.pool2_units) {
        w.pool2_units = 2;
    }
    w.budget_spent = add16(w.budget_spent, mul16(mul16(live, w.pool2_units), 4));
    w.pools.set_allocated(2, shl16(w.pool2_units, 3));
    w.wave = add16(w.wave, 1);  // [BYTES seg9:0x5fbf]
    if (w.kind == kRaceWave) {
        if (h.race_map) h.race_map(w);  // [BYTES seg9:0x5fcc-0x6081]
        w.race.last_wave = w.wave;      // [BYTES seg9:0x6093-0x6096]
    }
}

namespace {

// How often a resident ship's place is drawn before the port keeps the last one. The original
// draws on for as long as the ship's square meets another object's; no wave of the game fills the
// world [DESIGN ADR 0016 decision 4] [BYTES seg9:0x6433-0x6495].
constexpr int kResidentTries = 10000;

// Whether ship i was in the directory when the player left it: its roster index stands in the
// record's list of residents. The loop reads nine bytes where the list has eight, so the first
// icon's overlay counts as a ninth, as in the original. The player is no resident [BYTES
// seg9:0x63dd-0x6421].
bool is_resident(World& w, int i) {
    if (w.added != 0 || i == w.player) return false;
    const DirView d = directory_view(w);
    const std::int16_t roster_index = w.ships[static_cast<std::size_t>(i)].roster_index;
    for (int k = 0; k < 9; ++k)
        if (d.s8(nav::kDirResidents + k) == roster_index) return true;
    return false;
}

// Whether the square of the object at `s` meets that of an object in use, the ships left out
// [BYTES seg9:0x6237-0x62a8 seg9:0x6461-0x6495].
bool meets_an_object(const Pools& p, const ObjectRecord& s) {
    const Rect16 square = rect16(s.x, s.y, s.x + s.extent, s.y + s.extent);
    for (int q = 0; q < kPoolShips; ++q)
        for (int k = 0; k < p.in_use(q) && k < p.records(q); ++k) {
            const ObjectRecord& o = p.rec(q, k);
            if (intersect(square, rect16(o.x, o.y, o.x + o.extent, o.y + o.extent))) return true;
        }
    return false;
}

// A resident ship drifts at a place of its own [BYTES seg9:0x6433-0x6495 seg9:0x62aa-0x62fe].
void place_resident(World& w, shell::Rng& rng, ObjectRecord& s) {
    bool meets = true;
    for (int tries = 0; meets && tries < kResidentTries; ++tries) {
        s.x = shl16(mod16_or_zero(rng.rand(), kWorldCells), 3);
        s.y = shl16(mod16_or_zero(rng.rand(), kWorldCells), 3);
        meets = meets_an_object(w.pools, s);
    }
    if (meets) {
        static LogOnce once;
        guard_todo(once, "a resident ship's place: the last of 10000 tries is taken", "seg9:0x62ae");
    }
    s.state = 0;
    s.vx = static_cast<int16_t>(mod16_or_zero(rng.rand(), 60) - 30);
    s.vy = static_cast<int16_t>(mod16_or_zero(rng.rand(), 60) - 30);
}

// A ship that waits off the world for its turn at the gate; the player at the first gate's
// centre, which is where the view of the wave's first frame stands [BYTES seg9:0x6301-0x6394].
void park_off_world(World& w, SetupHost& h, int i, ObjectRecord& s) {
    s.x = -1000;
    s.y = static_cast<int16_t>((-10 - i) * 100);
    if (i == w.player) {
        const ObjectRecord& c = w.pools.rec(kPoolGateCentres, 0);
        s.x = c.x;
        s.y = c.y;
        if (h.recentre) h.recentre(w);  // seg8:0x0
    }
    s.state = kStateOffWorld;
    s.vx = 0;
    s.vy = -30;
}

// The ships of the wave, one after the other [BYTES seg9:0x6234-0x6495].
void place_ships_at_start(World& w, SetupHost& h) {
    const std::uint32_t now = setup_now(h);
    for (int i = 0; i <= w.last_ship && i < w.pools.records(kPoolShips) && i < kShipCount; ++i) {
        ObjectRecord& s = w.pools.rec(kPoolShips, i);
        ShipRecord& ship = w.ships[static_cast<std::size_t>(i)];
        s.scr_y = -100;  // [BYTES seg9:0x63ca seg9:0x63d2]
        if (is_resident(w, i) && w.kind != kRaceWave) {
            place_resident(w, h.rng, s);
            ship.entry_time.set(now);
        } else {
            park_off_world(w, h, i, s);
            ship.entry_time.set(now + static_cast<std::uint32_t>(i) * 500000u);
        }
        // No ship was called in for anybody yet. A Terminator keeps the ship it is after [BYTES
        // seg9:0x639a-0x63b8].
        if (design_team(w, ship.design_index) != kTeamEnforcers || ship_b(ship, pw::kClass) != 0) ship.called_for = -1;
    }
}

}  // namespace

std::int16_t wave_music(const World& w) {
    if (w.handover.race != 0) return kMusicLineUp;
    return w.handover.demons_gate != 0 || w.handover.duel != 0 ? kMusicDuel : kMusicWave;
}

void start_wave(World& w, SetupHost& h) {
    // seg9:0x60bc [BYTES seg9:0x60ff seg9:0x6320]
    w.command_line.clear();  // DGROUP:0x8630, the last wave's line [BYTES seg9:0x60ce-0x60d6]
    w.info_mode = 2;
    w.amb_state = 10;
    w.hall_of_justice = 0;  // the Hall of Justice flag [BYTES seg9:0x6111]
    // seg8:0x190e at seg9:0x6117: the stars, six rand() each before the chance block
    // [BYTES seg9:0x6117]. seg13:0x2dcc (the radar brushes, called at seg9:0x611c) is
    // unread and not ported [OPEN seg13:0x2dcc] [BYTES seg9:0x611c].
    init_stars(w, h.rng);
    w.wave_event_pending = 0;
    ShipRecord& me = w.ships[static_cast<std::size_t>(w.player)];
    const int16_t since = sub16(w.wave, w.w93ac);
    // world.md "Chance block"; the edition DGROUP:0x920c neither 0 nor 3
    // [BYTES seg9:0x6126 seg9:0x612c].
    if (4 < w.score_level && w.handover.demons_gate == 0 && w.kind != kRaceWave && w.kind != kDuelWave &&
        w.edition != 0 && w.edition != 3 && (add16(w.budget_spent, 30) < w.budget || 15 < since)) {
        // The count loop k = 0 ... n - 1 and the chance's second loop k = 1 ... n (one slot later)
        // [BYTES seg9:0x617d seg9:0x61bb seg9:0x61cf seg9:0x61dd seg9:0x6217 seg9:0x6229], read
        // twice for the port; an independent verifier is still due [OPEN weapon-slot count].
        int16_t heavy = 0;
        const int n = s8(me.slots);
        for (int k = 0; k < n; ++k) {
            const std::uint8_t c = ship_b(me, pw::kWeapon0 + k);
            if (c == 0x18 || c == 0x19 || c == 0x17 || c == 0x16) ++heavy;
            if (c == 0x1a) heavy = static_cast<int16_t>(heavy + 2);
        }
        if (4 < since && heavy < 4) {
            int16_t chance = lo16(((since - 3) * 2 + w.score_level) * 2);
            for (int k = 1; k <= n; ++k) {
                const std::uint8_t c = ship_b(me, pw::kWeapon0 + k);
                if (0x15 < c && c < 0x1b) chance = idiv16(shl16(chance, 2), 5);
            }
            if (mod16_or_zero(h.rng.rand(), 100) < chance) w.wave_event_pending = 1;
        }
    }
    place_ships_at_start(w, h);
    // seg8:0x4d94(&ship[player].+0x88, &ship[0].+0x88) at seg9:0x64a7, after the ship loop:
    // the two dwords swap, so the player's entry time is ship 0's (now + 0) and the gate test
    // seg12:0x1f7a compares that (s4-draw.md 4) [BYTES seg8:0x4da1 seg8:0x4dbe
    // seg8:0x4dce seg9:0x6498 seg9:0x649e seg9:0x64a4 seg9:0x64a7].
    {
        ShipRecord& s0 = w.ships[0];
        const std::uint32_t t = me.entry_time.get();
        me.entry_time.set(s0.entry_time.get());
        s0.entry_time.set(t);
    }
    // seg3:0x45a(2) and seg11:0x3cc2(player, 0) (the HUD, whose seg11:0xafe seeds rand) follow
    // [BYTES seg9:0x64ae seg9:0x64ba]: hud::wave_start() runs seg3:0x45a(2).
    w.info_mode = 2;
    // DGROUP:0x9648 = 0, the wave's crime count (relations.h ContactWords, its one home) [BYTES
    // seg9:0x64c8].
    contact_words(w).crimes_wave = 0;
    // The player's +0x5d / +0x5e / +0xd0 / +0xd2 reset while DGROUP:0x91f8 <= 1, the first two
    // waves (structs.md +0x5d, +0x5e; C071) [BYTES seg9:0x64ce seg9:0x64d3 seg9:0x64e3 seg9:0x64f9
    // seg9:0x64fd].
    if (w.wave < 2) {
        me.allies = 2;
        me.enemies = 2;
        me.captured = 0;
        me.destroyed = 0;
    }
    if (w.kind == kDuelWave) w.gate[0].speed = 0;
    // The player's captured and destroyed counts at the wave start, for the debriefing's string
    // 3012 (s1-end.md claim 58) [BYTES seg9:0x6514 seg9:0x6518 seg9:0x651b seg9:0x651f].
    w.captured_at_start = me.captured;
    w.destroyed_at_start = me.destroyed;
    w.seconds = 0;  // [BYTES seg9:0x6524]
    w.pilot.called_in = 0;  // DGROUP:0x964c [BYTES seg9:0x6527]
    // DGROUP:0x9350 ... 0x935e, the copy of T(t, tp) the debriefing's relations paragraph reads
    // (briefing/debriefing.h snapshot_relations) [BYTES seg9:0x654c-0x6583].
    briefing::snapshot_relations(w);
    // DGROUP:0x93b6: the ship that wanted to meet the player in Dodge City did so in the wave before, and its
    // roster record may be gone. The placement of a duel has read the word by now [BYTES seg9:0x65ab].
    w.duel_challenger = -1;
    if (h.music) h.music(wave_music(w), 1);  // [BYTES seg9:0x65d9-0x65de]
    log_setup(h, "world: wave start seg9:0x60bc wave " + std::to_string(w.wave) + ", player at (" +
                     std::to_string(w.pools.rec(kPoolShips, w.player).x) + ", " +
                     std::to_string(w.pools.rec(kPoolShips, w.player).y) + ") heading " +
                     std::to_string(w.pools.rec(kPoolShips, w.player).frame));
}

std::string describe_counts(const World& w) {
    std::string s = "pools";
    for (int q = 0; q < kStartupPools; ++q)
        s += " " + std::to_string(q) + ":" + std::to_string(w.pools.allocated(q)) + "/" +
             std::to_string(w.pools.in_use(q));
    char buf[160] = {};
    std::snprintf(buf, sizeof buf,
                  "; kind %d, categories %d %d %d %d %d, gates %d, pool-2 units %d, opponents %d, "
                  "budget %d, 0x992 %d",
                  w.kind, w.categories[0], w.categories[1], w.categories[2], w.categories[3], w.categories[4], w.gates,
                  w.pool2_units, w.opponents, w.budget, w.budget_spent);
    return s + buf;
}

}  // namespace is::world
