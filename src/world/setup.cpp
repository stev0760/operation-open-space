// owner: world set-up (the single writer of this file in later stages).
// The wave set-up (setup.h, docs/re/world.md "Wave set-up"). Each routine cites its original;
// the readings that go beyond world.md are listed in the stage report for a verifier. Portable.
#include "world/setup.h"

#include "base/arith16.h"
#include "base/text.h"
#include "world/ambulance.h"
#include "world/collide.h"
#include "world/damage.h"
#include "world/defenders.h"
#include "world/fuel_balls.h"
#include "world/hazard_blocks.h"
#include "world/icon_effects.h"
#include "world/missile.h"
#include "world/places.h"
#include "world/purchases.h"
#include "world/relations.h"
#include "world/roster.h"
#include "world/shift.h"
#include "world/smoke.h"

#include "world/shots.h"

#include "world/draw.h"
#include "world/pilot.h"

#include <cstdio>
#include <string>

#include "briefing/debriefing.h"
#include "nav/tree.h"

namespace is::world {

namespace {

using std::int16_t;
using std::int32_t;

void say(SetupHost& h, const std::string& s) {
    if (h.log) h.log(s);
}

std::uint32_t now_of(SetupHost& h) { return h.now ? h.now() : 0; }



// (side << Size) >> 1 [BYTES seg10:0xbbd].
int16_t side(const World& w, int c) { return sprite_side(static_cast<int16_t>(c), w.size); }

ObjectRecord& rec(World& w, int pool, int i) { return w.pools.rec(pool, i); }

// The placers' common start: +0x08 = +0x0a = -1000 and the screen position copied from them
// [BYTES seg10:0x8c7 seg10:0x8e4].
void off_screen(ObjectRecord& r) {
    r.old_scr_x = -1000;
    r.scr_x = r.old_scr_x;
    r.old_scr_y = -1000;
    r.scr_y = r.old_scr_y;
}

// (rand() % (cells - 150) + 150) * 8, the placers' coordinate [BYTES seg10:0x8f8 seg10:0x910].
int16_t random_coord(shell::Rng& rng, int16_t cells) {
    return mul16(add16(mod16_or_zero(rng.rand(), sub16(cells, 150)), 150), 8);
}

bool in_place_range(const SpecialPlace& p, int k) { return p.first <= k && k < p.end; }

// The current directory record with the accessors the set-up uses.
struct DirView {
    DirRecord& r;
    std::array<std::uint8_t, kDirRecordSize>& b;
    explicit DirView(DirRecord& rec) : r(rec), b(rec.b) {}
    std::int8_t s8(int off) const { return r.sbyte(static_cast<std::size_t>(off)); }
    int16_t w(int off) const { return r.word(static_cast<std::size_t>(off)); }
    void set_w(int off, int16_t v) { r.set_word(static_cast<std::size_t>(off), v); }
    std::uint8_t& at(int off) { return b[static_cast<std::size_t>(off)]; }
};
DirView dv(World& w) { return DirView(w.dir()); }

// The hazard class table's row c (hazard_classes.h), a zero row outside 0 ... 12.
const HazardClass& hazard_class(const World& w, int c) { return hazard_class_row(w.classes, c); }

// The log-once flags of the generator's and the placement's M6 sites (ruling R3).
bool g_once_race_class = false;
bool g_once_race_position = false;  // a race hazard's position seg9:0x225a
bool g_once_category_stuck = false; // seg9:0x3f74: no category can be accepted
bool g_once_category_idle = false;  // seg9:0x4079: no accepted category changes S

// The category draws' bound. Two states of the original never end: when the thin pass has raised
// every weight but category 1's to 100 and DGROUP:0x933a + DGROUP:0x933c > 120, no draw is
// accepted at a level above 0 and the draw seg9:0x3efa-0x3f74 repeats for ever (its one exit is
// an accepted c); in a kind-0 wave with DGROUP:0x933a + DGROUP:0x933c > 120 every accepted c is
// 2, 3 or 4, which kind 0 takes back at once, so S stays below a T above 121 and the loop
// seg9:0x3efa-0x4079 repeats for ever unless the budget stop fires. The port ends the draw loop
// after 10 000 refused draws, or 10 000 accepted draws that leave S as it was, as its stop rule
// does (S = T + 1), and logs once [DESIGN ADR 0016 decision 4] (as the special places' centre
// retry, places.cpp).
constexpr int kCategoryTries = 10000;

}  // namespace

// ---------------------------------------------------------------- difficulty inputs

void power_on(World& w) {
    w.teaching_waves = {1, 1, 1, 1, 1, 2};
    w.warrant = 0;
    w.violence = 0;
    w.budget_spent = 0;
}

void read_budget(World& w) {
    // seg6:0x11ec [BYTES seg6:0x1204-0x1256]
    switch (w.complex) {
    case 0: w.budget = 130; w.complex_class = 0; break;
    case 1: w.budget = 220; w.complex_class = 0; break;
    case 2: w.budget = 310; w.complex_class = 1; break;
    case 3: w.budget = 420; w.complex_class = 2; break;
    case 4: w.budget = 2000; w.complex_class = 2; break;
    default: break;  // any other value leaves both words
    }
    // The easy first waves [BYTES seg6:0x1258-0x1284].
    if (w.wave < 10) {
        const int16_t b = w.budget;
        const int16_t v = add16(idiv16(b, 2), idiv16(mul16(w.wave, b), 20));
        if (v <= b) w.budget = v;
    }
}

void level_from_score(World& w) {
    // seg9:0x484c: the thresholds DGROUP:0x9bc + 4k from the file [BYTES DGROUP:0x9bc seg9:0x484c].
    static constexpr std::uint32_t kThreshold[12] = {26000,  40000,  55000,  70000,  90000,  120000,
                                                     150000, 200000, 280000, 400000, 550000, 700000};
    w.score_level = 0;
    const std::int32_t score = static_cast<std::int32_t>(w.rating);
    for (int k = 0; k < 12; ++k)
        if (static_cast<std::int32_t>(kThreshold[k]) < score) w.score_level = static_cast<int16_t>(k + 1);
}

void new_game(World& w) {
    // seg9:0xc06, world.md "New-game reset" [BYTES seg9:0xc06 seg9:0xc56]. The rating, 0xa1cd,
    // 0xa1cf, the bytes 0xa193 ... 0xa196 and the DGROUP:0x4eec table (M3 s3 fixer, C016)
    // [BYTES seg9:0xc3e seg9:0xc44 seg9:0xc4e seg9:0xc52 seg9:0xc7f seg9:0xc97 seg9:0xc9d seg9:0xca5
    // seg9:0xcb0 seg9:0xcc8].
    w.budget_spent = 0;
    if (w.restored == 0) {
        w.score = 0;
        w.rating = 0;
        w.warrant = -1;
        w.killers.fill(-1);
        w.wave = 0;
        w.w967c = 0;
        w.w94ca = 0;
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
    // seg9:0xd18 seg9:0xd25 seg9:0xd33] (M4 s3 ROSTER). The dword DGROUP:0x5018 = -1 at
    // seg9:0xcdd is the SCORE panel's (src/hud panels.h score_shown) [OPEN: its reset].
    w.ba18f.fill(1);
    // The shop's to-do flags live in purchases.h Shop, their one home (M4 s3 fixer, review M2)
    // [DESIGN]; this clears only the bytes seg9:0xc06 clears (not the powerups 0x955d ... or
    // UNIFY 0x957f).
    {
        Shop& sh = shop();
        sh.basic = sh.wing = sh.refuel = sh.double_guns = 0;  // DGROUP:0x953e ... 0x9541
        for (int k = 1; k <= 26; ++k) {
            sh.bought[static_cast<std::size_t>(k)] = 0;  // DGROUP:0x9542 + k
            sh.sold[static_cast<std::size_t>(k)] = 0;    // DGROUP:0x9564 + k
        }
        sh.new_body = 0;  // DGROUP:0x9563
    }
    w.arrest_crime = 0xff;
    // The death and the passage deadlines, on every path (M4 s1 END) [BYTES seg9:0xd28
    // seg9:0xd2b seg9:0xd2f].
    w.scores_due = 0;
    w.wave_end_due = 0;
}

// ---------------------------------------------------------------- the generator seg9:0x3202

namespace {

// One gun-class score for row c after its draw, seg9:0x426a-0x42a3 then seg9:0x41eb-0x4245
// (hazards.md 1.1). Every product is the original's 16-bit one: `imul ax, ax, 0x23` and the two
// `imul byte` (8 x 8 -> 16).
int16_t gun_class_score(const World& w, int c, const HazardClass& hc, int r) {
    int16_t v = add16(mod16_or_zero(r, 90), 50);  // [BYTES seg9:0x426a-0x4278]
    if (w.score_level == 0) {
        // A class no pick of this process took yet: +50. The seen byte is compared with CH, the
        // high byte of the modulus 0x5a, so with 0 [BYTES seg9:0x4284-0x428d].
        if (w.class_seen[static_cast<std::size_t>(c)] == 0) v = add16(v, 50);
        if (5 < hc.level) v = add16(v, mul16(-20, hc.level));  // [BYTES seg9:0x4291-0x42a3]
    } else if (w.score_level < hc.level) {
        // -(byte +5 - level)·35: `sub; neg; imul` [BYTES seg9:0x41eb-0x4203]
        v = add16(v, mul16(sub16(w.score_level, hc.level), 35));
    }
    // A race adds 1000 to the course's own class, byte DGROUP:0x9f39 + DGROUP:0x94a8 +
    // 2·DGROUP:0x9322 (M6; ruling R3) [BYTES seg9:0x4206-0x4221].
    if (w.kind == 6) guard_todo(g_once_race_class, "the race's gun class DGROUP:0x9f39 (M6)", "seg9:0x4206");
    v = add16(v, mul16(5, hc.pick_weight));  // [BYTES seg9:0x4226-0x4230]
    if (hc.weapon == kFireballsWeapon && w.kind == 4) v = add16(v, 35);  // [BYTES seg9:0x4233-0x4241]
    return v;
}

}  // namespace

void pick_gun_classes(World& w, shell::Rng& rng) {
    if (w.categories[4] != 0) {  // DGROUP:0x9342 [BYTES seg9:0x41ae-0x41b3]
        // The split of the count: a part of rand() % n + 1 and the rest when above 5, signed
        // [BYTES seg9:0x41b7-0x41dd].
        if (w.categories[4] < 6) {
            w.gun_counts = {w.categories[4], 0};
        } else {
            const int16_t r = add16(mod16_or_zero(rng.rand(), w.categories[4]), 1);
            w.gun_counts = {r, sub16(w.categories[4], r)};
        }
        for (std::size_t j = 0; j < 2; ++j) {
            int16_t best = -1000;  // [bp - 0xc] [BYTES seg9:0x42c0]
            int16_t idx = -1;      // [bp - 0xe] [BYTES seg9:0x42c5]
            for (int c = 1; c < kHazardClassRows; ++c) {
                const HazardClass& hc = hazard_class(w, c);
                if (hc.category != kHazardGun) continue;  // [BYTES seg9:0x425f-0x4268]
                const int r = rng.rand();
                const int16_t v = gun_class_score(w, c, hc, r);
                if (best < v) {  // a tie keeps the earlier class [BYTES seg9:0x4245-0x4253]
                    best = v;
                    idx = static_cast<int16_t>(c);
                }
            }
            w.hazard_class[j] = idx;  // [BYTES seg9:0x42a6-0x42ae]
            // The seen byte DGROUP:0x1822 + idx = 1, also for idx = -1 (no gun class: the zero table
            // of a process's first run), which writes DGROUP:0x1821, the high byte of the pad's
            // saved-bitmap word DGROUP:0x1820 that seg15:0x507d rewrites before its one reader
            // seg15:0x51c7: the port drops that write [DESIGN ADR 0016 decision 3] [BYTES
            // seg9:0x42b2 seg15:0x507d seg15:0x51c7].
            if (idx >= 0) w.class_seen[static_cast<std::size_t>(idx)] = 1;
        }
        if (w.hazard_class[1] == w.hazard_class[0]) {  // two equal picks merge [BYTES seg9:0x42d1-0x42e6]
            w.gun_counts = {add16(w.gun_counts[0], w.gun_counts[1]), 0};
            w.hazard_class[1] = 0;
        }
    }
    w.categories[4] = add16(w.gun_counts[1], w.gun_counts[0]);  // [BYTES seg9:0x42e9-0x42f0]
}

void pick_block_classes(World& w, shell::Rng& rng) {
    if (w.categories[2] == 0) return;  // DGROUP:0x933e [BYTES seg9:0x42f3-0x42f8]
    if (w.kind == 6) {  // the race's counts [BYTES seg9:0x42fc-0x430c]
        w.block_counts = {w.course_flags, w.course_blocks};
    } else if (5 < w.categories[2]) {  // [BYTES seg9:0x4311-0x432c]
        const int16_t r = add16(mod16_or_zero(rng.rand(), w.categories[2]), 1);
        w.block_counts = {r, sub16(w.categories[2], r)};
    } else {
        w.block_counts = {w.categories[2], 0};
    }
    for (std::size_t j = 0; j < 2; ++j) {
        if (w.kind == 6) {  // dword DGROUP:0x4ee8 = 0x00040003, no draw [BYTES seg9:0x43db-0x43e4]
            w.block_classes = {kCourseFlag, kWall};
            continue;
        }
        int16_t best = -1000;  // [BYTES seg9:0x4342]
        int16_t idx = -1;      // [BYTES seg9:0x4347]
        for (int c = 1; c < kHazardClassRows; ++c) {
            const HazardClass& hc = hazard_class(w, c);
            if (hc.category != kHazardBlock) continue;  // [BYTES seg9:0x4351-0x435a]
            int16_t v = add16(mod16_or_zero(rng.rand(), 50), 40);  // [BYTES seg9:0x435e-0x436c]
            if (w.score_level < hc.level)
                v = add16(v, mul16(sub16(w.score_level, hc.level), 20));  // `sub; neg; imul` [BYTES seg9:0x436f-0x4383]
            if (w.kind == 4 && hc.weapon == kFireballsWeapon) v = add16(v, 50);  // CX = 0x32 [BYTES seg9:0x4386-0x4398]
            // The race's classes are scored out after their draw [BYTES seg9:0x439b-0x43a7].
            if (c == kCourseFlag || c == kWall) v = -1500;
            if (best < v) {
                best = v;
                idx = static_cast<int16_t>(c);
            }
        }
        w.block_classes[j] = idx;  // [BYTES seg9:0x43c6-0x43ce]
    }
}

void generate(World& w, shell::Rng& rng) {
    // The weights of the five categories, a local table [BYTES seg9:0x3214].
    int16_t weight[5] = {1, 1, 3, 5, 5};
    level_from_score(w);  // seg9:0x484c
    w.place_count = 0;
    w.pilot.greed = 100;  // DGROUP:0x967e [BYTES seg9:0x3234] (M5 s3 integrate)
    read_budget(w);  // seg6:0x11ec
    ShipRecord& me = w.ships[static_cast<std::size_t>(w.player)];

    // DGROUP:0x992, the share of the budget already spent.
    if (w.budget < w.budget_spent) {
        const int16_t q = idiv16(w.budget, 4);
        w.budget_spent = idiv16(sub16(w.budget_spent, w.budget), 2);
        if (q < w.budget_spent) w.budget_spent = q;
    } else {
        w.budget_spent = 0;
    }
    if (me.engine_health != 0) w.budget_spent = sub16(w.budget_spent, sub16(idiv16(me.engine_health, 2), 50));
    if (w.warrant != -1) w.budget_spent = add16(w.budget_spent, 100);
    w.avenger_count = 0;
    if (w.added == 0) {
        DirView d = dv(w);
        for (int k = 0; k < 4; ++k) w.budget_spent = add16(w.budget_spent, mul16(d.s8(nav::kDirCategories + k), weight[k]));
        for (int k = 0; k < 2; ++k) {  // [BYTES seg9:0x32db-0x331c]
            const HazardClass& hc = hazard_class_row(w.classes, d.s8(nav::kDirGunClass + k));
            w.budget_spent = add16(w.budget_spent, mul16(static_cast<int16_t>(hc.level + 3), d.s8(nav::kDirGunCount + k)));
        }
    }
    if (w.budget_spent < idiv16(mul16(w.budget, 2), 3)) {
        // The two roster blocks are not ported [OPEN]. The first (seg9:0x3331-0x344e) counts, per
        // team, the entries of the table DGROUP:0x4eec that name the player's roster record and
        // draws (seg9:0x33a0, seg9:0x33ce, with the table DGROUP:0x4fd0 + 6·team) only when one
        // does; the second (seg9:0x344e-0x357b) draws once (seg9:0x3550) only for a roster record
        // of another team that holds the player in a slot +0x17 + j with +0x12 + j <= 5 and word
        // +8 + 2j > 4. Neither draws in a new game (DGROUP:0x4eec is -1 throughout) nor in the
        // restored game of hazards-0002, whose replay reaches the oracle's words; a game where they
        // draw puts the port's later draws out of step [BYTES seg9:0x3331-0x357b].
        // The player's ship block [BYTES seg9:0x357b-0x364e].
        const int16_t v = me.resources;
        if (400 < v && w.budget_spent < sub16(idiv16(mul16(w.budget, 3), 5), mul16(w.avenger_count, 50))) {
            int16_t c = lo16(idiv16(v, 25) - idiv16(me.engine_health, 5) + (w.score_level + 10) * 2 - idiv16(w.budget_spent, 5) -
                            w.avenger_count * 35 + w.complex_class * 3);
            if (75 < c) c = 75;
            if (mod16_or_zero(rng.rand(), 100) < c) {
                w.budget_spent = add16(w.budget_spent, 25);
                if (w.avenger_count < 8) w.avengers[static_cast<std::size_t>(w.avenger_count)] = -100;
                w.avenger_count = add16(w.avenger_count, 1);
            }
            if (mod16_or_zero(rng.rand(), 250) < c &&
                w.budget_spent < sub16(idiv16(mul16(w.budget, 3), 5), mul16(w.avenger_count, 45))) {
                w.budget_spent = add16(w.budget_spent, 30);
                if (w.avenger_count < 8) w.avengers[static_cast<std::size_t>(w.avenger_count)] = -100;
                w.avenger_count = add16(w.avenger_count, 1);
            }
        }
    }

    // The wave kind DGROUP:0x9320 and the target [BYTES seg9:0x3611-0x37bc].
    int16_t target = 0;
    auto& teaching_waves = w.teaching_waves;  // [0] 0x986, [2] 0x98a, [3] 0x98c, [4] 0x98e, [5] 0x990
    w.kind = -1;
    if (w.score_level == 0 && w.added != 0) {
        if (w.wave == 0) {
            w.kind = 0;
            teaching_waves[0] = 0;
            target = add16(mod16_or_zero(rng.rand(), 20), 30);
            w.teammates = 0;
            w.opponents = 0;
        } else if (teaching_waves[2] != 0 && mod16_or_zero(rng.rand(), 2) == 1) {
            w.kind = 2;
            teaching_waves[2] = 0;
            const int r = rng.rand();
            target = add16(mod16_or_zero(r, 20), 20);
            w.opponents = 1;
        } else if (teaching_waves[4] != 0 && mod16_or_zero(rng.rand(), 2) == 1) {
            w.kind = 4;
            teaching_waves[4] = 0;
            target = add16(mod16_or_zero(rng.rand(), 20), 50);
            w.opponents = 0;
        } else {
            bool two = false;  // the paths that end in "9338 = rand % 2 + 1" and the target
            if (teaching_waves[3] != 0 && mod16_or_zero(rng.rand(), 2) == 1) {
                w.kind = 3;
                teaching_waves[3] = 0;
                two = true;
            } else if (teaching_waves[5] != 0) {
                w.kind = 5;
                teaching_waves[5] = sub16(teaching_waves[5], 1);
                two = true;
            } else if (teaching_waves[2] == 0) {
                if (teaching_waves[4] != 0) {
                    w.kind = 4;
                    teaching_waves[4] = 0;
                    const int r = rng.rand();
                    target = add16(mod16_or_zero(r, 40), 40);
                    w.opponents = 1;
                } else {
                    w.score_level = 1;
                }
            } else {
                w.kind = 2;
                teaching_waves[2] = 0;
                target = add16(mod16_or_zero(rng.rand(), 15), 25);
                w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 1);
            }
            if (two) {
                w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 1);
                target = add16(mod16_or_zero(rng.rand(), mul16(sub16(3, w.opponents), 10)), 20);
            }
        }
    }
    if (w.wave < 5 && w.kind == -1) {  // [BYTES seg9:0x37bc-0x37e5]
        w.kind = 5;
        teaching_waves[5] = sub16(teaching_waves[5], 1);
        target = add16(mod16_or_zero(rng.rand(), 15), 30);
        w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 1);
    }
    if (w.added == 0 && w.kind != 6) w.kind = -1;
    if (w.score_level != 0 && w.added != 0) {  // [BYTES seg9:0x3821-0x3947]
        w.teammates = 1;
        const int16_t c = mod16_or_zero(rng.rand(), 5);
        if (c == 0) {
            w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 1) + 2);
            target = lo16(mod16_or_zero(rng.rand(), mul16(sub16(8, w.opponents), 5)) + w.score_level * 2 + 5);
        } else if (c == 1) {
            w.opponents = mod16_or_zero(rng.rand(), 3);
            target = lo16(mod16_or_zero(rng.rand(), mul16(sub16(6, w.opponents), 5)) + w.score_level * 4 + 9);
            if (target < 36) {
                w.score_level = sub16(w.score_level, 1);
            } else {
                w.score_level = sub16(w.score_level, 2);
                if (w.score_level < 1) w.score_level = 1;
            }
        } else if (c == 2) {
            w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 2);
            target = add16(mod16_or_zero(rng.rand(), mul16(sub16(7, w.opponents), 5)), 5);
            if ((rng.rand() & 1) == 0)
                w.score_level = sub16(w.score_level, 1);
            else
                w.teammates = 2;
        } else if (c == 3) {
            target = add16(mod16_or_zero(rng.rand(), 25), 10);
            w.opponents = 2;
            w.score_level = add16(w.score_level, 6);
        } else {
            w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 2);
            target = lo16(mod16_or_zero(rng.rand(), 18 - w.opponents * 4) + (w.score_level + 4) * 3);
            w.score_level = add16(w.score_level, 1);
        }
        if (w.violence_class < 2 && mod16_or_zero(rng.rand(), 6) < 4) w.teammates = sub16(w.teammates, 1);
        w.kind = static_cast<int16_t>(mod16_or_zero(rng.rand(), 8) - 2);
        if (w.kind == 4) {
            target = add16(target, idiv16(target, 2));
            if (2 < w.opponents) w.opponents = sub16(w.opponents, 1);
        }
    }
    if (2 < w.complex) target = idiv16(mul16(target, w.complex), 2);  // [BYTES seg9:0x3947-0x395a]
    if (sub16(idiv16(shl16(w.budget, 2), 5), 20) < w.budget_spent) w.kind = 0;  // [BYTES seg9:0x395d-0x3972]

    // The race chance [BYTES seg9:0x3978-0x3cc0].
    const bool path_form = w.handover.directory.size() > 1 && w.handover.directory[1] == ':';
    const int16_t flag6 = (w.added == 0 && dv(w).s8(nav::kDirGates) < 0 && path_form) ? 1 : 0;
    // seg16:0x5f0e(DGROUP:0x6990, DGROUP:0x8f7a): the selected directory ends with the program's
    // directory [BYTES seg9:0x3a05 seg9:0x3a09 seg9:0x3a0c].
    auto own_dir = [&] { return !w.program_path.empty() && ends_with(w.handover.directory, w.program_path); };
    const bool a = w.added != 0 &&
                   (own_dir() || (4 < sub16(w.wave, w.w94ca) && path_form)) && w.directory_icons < 25;
    bool race_now = false;
    if (a || flag6 != 0) {
        if (own_dir()) {
            race_now = true;
        } else {
            const int16_t r = mod16_or_zero(rng.rand(), 100);
            race_now = (r < lo16((w.wave - w.w94ca - 3) * 2 + w.score_level / 2) && 50 < me.engine_health && 50 < me.thruster_health) ||
                       flag6 != 0;
        }
    }
    if (race_now) {
        int16_t course;
        if (flag6 == 0) {
            course = mod16_or_zero(rng.rand(), 3);
        } else {
            course = static_cast<int16_t>(-(dv(w).s8(nav::kDirGates) + 1));
            dv(w).at(nav::kDirGates) = 1;
        }
        w.kind = 6;
        const int16_t racers = static_cast<int16_t>(mod16_or_zero(rng.rand(), 3) + 1);
        w.handover.laps = static_cast<int16_t>(((rng.rand() & 1) + 1) * 5);
        if (w.handover.laps == 10 && mod16_or_zero(rng.rand(), 5) == 3) w.handover.laps = 1;
        w.race_started = 0;  // byte DGROUP:0x9eb4 = 0 (M5 s3 ROSTER) [BYTES seg9:0x3b03]
        w.handover.race = static_cast<int16_t>(course * 4 + racers + 1);
        int16_t& aa = w.handover.opponent;  // DGROUP:0x94aa
        const int16_t lv = w.score_level, bl = w.complex_class, n = w.w967c;
        if (n == 0) {
            aa = (lv < 5 && bl < 2) ? 5 : 4;
        } else if (n < 3) {
            if (bl < 2 && n == 1 && mod16_or_zero(rng.rand(), 6) < 2 && lv < 5) aa = 5;
            if ((lv < 9 && bl == 0) || (lv < 7 && bl == 1) || mod16_or_zero(rng.rand(), 5) == 1)
                aa = 4;
            else if (7 < lv && bl == 2 && mod16_or_zero(rng.rand(), 6) < 2)
                aa = 1;
            else if (2 < mod16_or_zero(rng.rand(), 6))
                aa = 3;
            else
                aa = 2;
        } else if (n < 4) {
            if (bl == 2 && 7 < lv && (rng.rand() & 1) == 0)
                aa = 1;
            else if (bl < 2 && mod16_or_zero(rng.rand(), 6) < 2 && lv < 5)
                aa = 4;
            else if (2 < mod16_or_zero(rng.rand(), 6))
                aa = 2;
            else
                aa = 3;
        } else {
            aa = ((n < 7 && bl != 2) || 2 < mod16_or_zero(rng.rand(), 6)) ? 1 : 0;
        }
        w.handover.difficulty = 0;
        if (1 < n && mod16_or_zero(rng.rand(), 6) < 3 && aa != 0)
            w.handover.difficulty = (racers < 3 && 6 < lv && 3 < n && mod16_or_zero(rng.rand(), 6) < 4) ? 2 : 1;
    }

    // The opponents [BYTES seg9:0x3cc0-0x3e10].
    int16_t free_icons = 0;
    for (int k = 0; k < kIconRecords && k < w.pools.records(kPoolIcons); ++k)
        if (rec(w, kPoolIcons, k).state == 0) ++free_icons;
    if (600 < w.violence && w.score_level != 0 && w.opponents < 3) {
        w.opponents = add16(w.opponents, 1);
        w.score_level = add16(w.score_level, 1);
    }
    if (850 < w.violence && w.score_level != 0 && w.opponents < 4) {
        w.opponents = add16(w.opponents, 1);
        w.score_level = add16(w.score_level, 1);
    }
    int16_t opp = w.opponents;
    if (free_icons < 5 && 2 < w.opponents) {
        opp = sub16(w.opponents, 1);
        if (free_icons < 3 && 4 < opp) opp = sub16(w.opponents, 2);
    }
    w.opponents = opp;
    target = idiv16(mul16(mul16(add16(w.detail, 3), target), 20), 100);
    if (w.handover.demons_gate != 0 || w.kind == 7) {
        target = 0;
        if (w.handover.demons_gate != 0) w.kind = 0;
        w.patrol_wanted = 0;
    }
    if (w.patrol_wanted != 0 && w.wave != 0 && w.opponents < 5) w.opponents = add16(w.opponents, 1);
    if (w.wave == 1) {
        w.opponents = 1;
        w.teammates = 1;
    }
    if (w.opponents < w.avenger_count) w.opponents = w.avenger_count;
    if (w.handover.race != 0) {  // nav.md "Decoding" [BYTES seg9:0x3db6-0x3e00]
        w.kind = 6;
        w.patrol_wanted = 0;
        target = 0;
        const int16_t v = sub16(w.handover.race, 1);
        w.opponents = imod16(v, 4);
        w.course = idiv16(v, 4);
        // seg10:0x320a, the race course set-up, is M6 [OPEN].
        w.race_started = 0;  // byte DGROUP:0x9eb4 = 0 (M5 s3 ROSTER) [BYTES seg9:0x3dee]
        w.teammates = 0;
    }
    if (w.handover.duel != 0) {  // [BYTES seg9:0x3e00-0x3e10]
        w.kind = 7;
        w.opponents = imod16(sub16(w.handover.duel, 1), 4);
        w.teammates = 0;
        w.gate[0].width = 1200;
        w.gate[0].min_width = 80;
    }

    // The pool-4 count DGROUP:0x940e [BYTES seg9:0x3e26-0x3ea2].
    int16_t p4 = mod16_or_zero(rng.rand(), mul16(add16(w.opponents, 1), 4));
    if (p4 < 3) p4 = 3;
    if (w.kind == 4) p4 = add16(p4, add16(mod16_or_zero(rng.rand(), 15), 9));
    if (mod16_or_zero(rng.rand(), 25) == 4 && 1 < w.detail) p4 = 17;
    if (w.handover.demons_gate == 0) {
        if (w.kind == 6) p4 = w.race_tank_count[static_cast<std::size_t>(w.course) % 3];
    } else {
        p4 = 1;
    }
    w.pools.set_in_use(kPool4, p4);
    w.pools.set_allocated(kPool4, p4);  // DGROUP:0x92f4
    w.pool4 = p4;

    w.categories.fill(0);
    if (w.kind == 3) w.categories[2] = 5;
    if (w.kind == 2) w.categories[3] = 5;
    if (w.kind == 5) w.categories[4] = 5;

    if (w.added == 0 && w.handover.race == 0) {
        // A revisited directory copies its counts [BYTES seg9:0x3214 seg9:0x3efa].
        DirView d = dv(w);
        for (int k = 0; k < 5; ++k) w.categories[static_cast<std::size_t>(k)] = d.s8(nav::kDirCategories + k);
        for (int k = 0; k < 2; ++k) {
            const auto u = static_cast<std::size_t>(k);
            w.gun_counts[u] = d.s8(nav::kDirGunCount + k);
            w.block_classes[u] = d.s8(nav::kDirBlockClass + k);
            w.block_counts[u] = d.s8(nav::kDirBlockCount + k);
            w.hazard_class[u] = d.s8(nav::kDirGunClass + k);
        }
        restore_places(w);  // seg9:0x45a3-0x4677: the stale-count guard and the place table (places.h)
        w.gates = d.s8(nav::kDirGates);
    } else {
        // The category draw loop [BYTES seg9:0x3efa-0x4079], then the thin categories
        // [BYTES seg9:0x407d-0x40cd] (world.md "Difficulty inputs", Categories "Draw", "Stop",
        // "Thin pass"; M3 s3 fixer, C021-C023); DGROUP:0x994 stays [OPEN DGROUP:0x994].
        bool settled = false;
        while (!settled) {
            int16_t sum = 0;
            int16_t last_sum = 0;
            int idle = 0;  // accepted draws since S last changed
            do {
                int16_t c = 0;
                bool ok = false;
                for (int tries = 0; !ok && tries < kCategoryTries; ++tries) {
                    ok = true;
                    c = mod16_or_zero(rng.rand(), 5);
                    if (add16(w.score_level, 2) < weight[c]) ok = false;
                    if (w.score_level < weight[c] && mod16_or_zero(rng.rand(), 5) < 3) ok = false;
                    if (w.score_level == 0) ok = true;
                    if ((c == 1 || c == 0) && 120 < add16(w.categories[1], w.categories[0])) ok = false;
                }
                if (!ok) {
                    guard_todo(g_once_category_stuck,
                               "generator: no category accepted after 10000 draws, the draw loop ends "
                               "[DESIGN ADR 0016 decision 4]",
                               "seg9:0x3f74");
                    sum = add16(target, 1);
                    break;
                }
                int16_t& n = w.categories[static_cast<std::size_t>(c)];
                n = add16(n, 1);
                if ((w.kind == 1 || w.kind == 4) && (c == 0 || c == 1))
                    n = add16(n, 2);
                else if ((w.kind == 2 && c == 3) || (w.kind == 3 && c == 2) || (w.kind == 5 && c == 4))
                    n = add16(n, 3);
                else if (w.kind == 4)
                    n = add16(n, 1);
                if ((w.kind == 0 && (c == 2 || c == 3 || c == 4)) ||
                    (w.kind != 2 && w.kind != -1 && c == 3 && w.score_level < 3))
                    n = sub16(n, 1);
                sum = 0;
                for (int k = 0; k < 5; ++k) sum = add16(sum, mul16(weight[k], w.categories[static_cast<std::size_t>(k)]));
                const int16_t limit = idiv16(mul16(w.budget, 3), 4);
                const int16_t used = add16(add16(mul16(add16(mul16(w.opponents, 2), w.avenger_count), 15), sum), w.budget_spent);
                if (limit < used) sum = add16(target, 1);
                idle = sum == last_sum ? idle + 1 : 0;
                last_sum = sum;
                if (idle >= kCategoryTries) {
                    guard_todo(g_once_category_idle,
                               "generator: 10000 accepted category draws left S as it was, the draw loop "
                               "ends [DESIGN ADR 0016 decision 4]",
                               "seg9:0x4079");
                    sum = add16(target, 1);
                }
            } while (sum < target);
            settled = true;
            for (int k = 0; k < 5; ++k) {
                int16_t& n = w.categories[static_cast<std::size_t>(k)];
                if (0 < n) {
                    int16_t m = idiv16(target, 12);
                    if (5 < m) m = 5;
                    if (n < m && k != 1) {
                        weight[k] = 100;
                        n = 0;
                        settled = false;
                    }
                }
            }
        }
        w.gun_counts = {0, 0};
        w.block_counts = {0, 0};
        if (w.kind == 6) {  // [BYTES seg9:0x40dc-0x41ae]
            w.categories.fill(0);
            const auto c = static_cast<std::size_t>(w.course) % 3;
            w.course_flags = w.race_flag_count[c];
            w.course_blocks = static_cast<int16_t>(w.race_block_count[c] - w.race_flag_count[c]);
            w.course_guns = (w.complex_class < 2 || w.handover.difficulty < 1) ? int16_t(0) : int16_t(w.race_gun_count[c]);
            w.categories[2] = add16(w.course_flags, w.course_blocks);
            w.categories[4] = w.course_guns;
            // The race buffer GlobalAlloc(0x42, ...) DGROUP:0x92e0 is M6 [OPEN].
        }
        pick_gun_classes(w, rng);    // seg9:0x41ae-0x42f0
        pick_block_classes(w, rng);  // seg9:0x42f3-0x43ed
        // The record keeps the counts for a revisit [BYTES seg9:0x43f0-0x4490].
        DirView d = dv(w);
        for (int k = 0; k < 5; ++k) d.at(nav::kDirCategories + k) = static_cast<std::uint8_t>(w.categories[static_cast<std::size_t>(k)]);
        for (int k = 0; k < 2; ++k) {
            const auto u = static_cast<std::size_t>(k);
            d.at(nav::kDirGunCount + k) = static_cast<std::uint8_t>(w.gun_counts[u]);
            d.at(nav::kDirBlockClass + k) = static_cast<std::uint8_t>(w.block_classes[u]);
            d.at(nav::kDirBlockCount + k) = static_cast<std::uint8_t>(w.block_counts[u]);
            d.at(nav::kDirGunClass + k) = static_cast<std::uint8_t>(w.hazard_class[u]);
        }
        // The gate count [BYTES seg9:0x4496-0x44f8].
        w.gates = 1;
        if (1 < w.wave && (rng.rand() & 1) != 0 && w.handover.demons_gate == 0 && w.kind != 6 && w.kind != 7) {
            w.gates = 2;
            if (3 < w.wave && mod16_or_zero(rng.rand(), 10) == 1) {
                w.gates = 3;
                if (7 < w.wave && mod16_or_zero(rng.rand(), 5) == 1) w.gates = 4;
            }
        }
    }
    // seg6:0x72d8(5, 5), the particle blocks, draws no rand() [OPEN: the blocks]; DGROUP:0x94c4 = 0,
    // DGROUP:0x9330 = 1 [BYTES seg9:0x4683-0x4695 seg6:0x72d8-0x73d5].
    if (w.added != 0) {  // [BYTES seg9:0x469b-0x46ed]
        for (int k = 0; k < 4; ++k) w.budget_spent = add16(w.budget_spent, mul16(weight[k], w.categories[static_cast<std::size_t>(k)]));
        for (int k = 0; k < 2; ++k) {
            const auto u = static_cast<std::size_t>(k);
            if (w.gun_counts[u] != 0) {
                const HazardClass& hc = hazard_class_row(w.classes, w.hazard_class[u]);
                w.budget_spent = add16(w.budget_spent, mul16(static_cast<int16_t>(hc.level + 3), w.gun_counts[u]));
            }
        }
    }
    // The pool-2 units DGROUP:0x932e [BYTES seg9:0x46f6-0x4775].
    if (w.wave < 1)
        w.pool2_units = 0;
    else
        w.pool2_units = lo16(mod16_or_zero(rng.rand(), 3) + w.score_level / 2 - 1);
    if (w.pool2_units < 0) w.pool2_units = 0;
    if (w.detail < 3 || w.pool2_units < 5) {
        if (w.detail == 2 && 3 < w.pool2_units)
            w.pool2_units = 3;
        else if (w.detail < 2 && 2 < w.pool2_units)
            w.pool2_units = 2;
    } else {
        w.pool2_units = 4;
    }
    if (w.handover.demons_gate != 0 || w.kind == 6) w.pool2_units = 0;
    // The opponents against the budget [BYTES seg9:0x4775-0x4840].
    if (w.kind != 6 && w.kind != 7 && w.handover.demons_gate == 0) {
        const int16_t t = lo16(w.budget - w.opponents * 40 - w.budget_spent);
        if (50 < t) {
            const int16_t d = idiv16(add16(t, 60), 50);
            int16_t inc = 2;
            if (mod16_or_zero(rng.rand(), d) < 3) inc = mod16_or_zero(rng.rand(), d);
            w.opponents = add16(w.opponents, inc);
        }
        if (5 < w.opponents) w.opponents = 5;
        if (w.budget < add16(mul16(w.opponents, 45), w.budget_spent))
            w.opponents = add16(w.opponents, idiv16(sub16(w.budget_spent, w.budget), 45));
        if (w.opponents < w.avenger_count) w.opponents = w.avenger_count;
    }
}

// ---------------------------------------------------------------- the load seg9:0x22b4

// seg9:0x2828 as the load calls it, for wave 0 [BYTES seg9:0x241e seg9:0x2426], world.md
// "seg9:0x2828" and "DGROUP:0x9346".
// Its DGROUP:0x91f8 > 0 path (seg9:0x2b14-0x2b22) is not ported, and with it the loop
// seg9:0x2b1d-0x2e69 that calls seg11:0xb09c(i, 0) for i = 0 ... DGROUP:0x9316: object byte
// +0x2f = 0 and the flame-off paste for each ship [BYTES seg9:0x2b14-0x2b22 seg9:0x2e5c-0x2e69]
// (s2-flame-verify.md). The placement's seg14:0x0(-1) rebuilds the sheets after it, so only
// +0x2f outlives it [OPEN M5].
void wave0_followups(World& w, SetupHost& h) {
    shell::Rng& rng = h.rng;
    auto type_of = [&h](const ShipRecord& s) -> int16_t {
        return h.design_type ? h.design_type(s.design_index) : int16_t{0};
    };
    // The per-ship seg13:0x2688 reads the roster (M5) [OPEN]. A ship of design type 7 sets the
    // local flag [bp - 0x16] (M3 s3 fixer, C026) [BYTES seg9:0x2839 seg9:0x2855 seg9:0x285b
    // seg9:0x2862].
    bool type7 = false;
    for (int i = 0; i <= w.last_ship && i < kShipCount; ++i)
        if (type_of(w.ship(i)) == 7) type7 = true;
    // The DGROUP:0x9346 rule (M3 s3 fixer, C017) [BYTES seg9:0x29d6 seg9:0x29e3 seg9:0x29ea
    // seg9:0x29f1 seg9:0x29fb seg9:0x2a05 seg9:0x2a09].
    for (int i = 0; i <= w.last_ship && i < kShipCount; ++i) {
        const ShipRecord& s = w.ship(i);
        if (s.alive != 0 && type_of(s) == 7 && ship_b(s, pw::kClass) == 0 && s.order_pool == 14 && s.order_rec == w.player)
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
        } else if (1 < w.violence_class && !type7) {  // [BYTES seg9:0x2aa6 seg9:0x2aad] (M3 s3 fixer, C026)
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
    if (w.kind == 6) {  // [BYTES seg9:0x25a3]
        p.set_in_use(2, 0);
        p.set_in_use(kPoolRocks, 0);
        p.set_allocated(2, 0);
        if (w.complex_class == 2 || (w.complex_class == 1 && 8 < w.score_level))
            w.w9348 = 1;
        else if ((w.complex_class == 0 && 3 < w.score_level) || w.score_level < 4)
            w.w9348 = 2;
        else
            w.w9348 = 3;
    }
    p.set_in_use(kPoolGateCentres, centres);
    // GlobalReAlloc of pools 0 .. DGROUP:0x9324 [BYTES seg9:0x25c0-0x2619].
    for (int q = 0; q <= w.roles.ships; ++q) p.realloc(q);
    apply_templates(w);
    // seg10:0x69a, the defender entries' template (defenders.h) [BYTES seg9:0x2646 seg9:0x264b] (M5 s5)
    defender_entry_template(w, defender_table());
    // The graphics loads of seg9:0x22b4 are the renderer's [DESIGN]; the two the briefing's pages
    // read (slot 0, the DEF sheet, and slot 0x16, the virus cells) run here, in every load, as the
    // original's chain does at both of its calls [BYTES seg9:0x26a7-0x26b5 seg9:0x2707-0x2710
    // seg9:0x5d3c seg10:0xad] (M5 s5 fixer, review M1).
    if (h.load_graphics) h.load_graphics(w);
    w.crowding = lo16((w.categories[3] + w.categories[4]) * 2 + w.categories[1] + w.categories[2] + w.categories[0]);
    say(h, "world: load seg9:0x22b4 wave " + std::to_string(w.wave) + ": " + describe_counts(w));
}

void apply_templates(World& w) {
    // seg10:0xb94 [BYTES seg10:0xb94-0x145f]
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(0); ++i) {  // icons [BYTES seg10:0xbe5 seg10:0xc34]
        ObjectRecord& r = p.rec(0, i);
        r.size = side(w, 32);
        r.extent = 256;
        r.gap = side(w, 6);
        r.frame = static_cast<int16_t>(i);
        r.mass = 160;
        r.hit_sound = 0x12;
        r.radar_brush = 2;
        r.radar_draw.set(kRadarDot);
        r.on_damage.set(kDamageIcon);
        r.capturable = 1;
    }
    for (int i = 0; i < p.allocated(1); ++i) {
        ObjectRecord& r = p.rec(1, i);
        r.size = side(w, 20);
        r.gap = side(w, 6);
        r.extent = 160;
        r.mass = 60;
        r.hit_sound = 0x12;
        r.radar_color.set(0x00808000);
        r.max_damage = 14;
        r.damage = 0;
        r.state = 1;
        r.x = -1000;
        r.y = -1000;
        r.on_destroy.set(kDestroyPickup);
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamageGeneric);
        r.capturable = 0;
        r.blast_size = 1;
    }
    for (int i = 0; i < p.allocated(2); ++i) {
        ObjectRecord& r = p.rec(2, i);
        r.size = side(w, 14);
        r.gap = side(w, 2);
        r.extent = 104;
        r.mass = 55;
        r.blast_size = 0;
        r.hit_sound = 7;
        r.flame = 4;
        r.radar_color.set(0x0000ffff);
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamagePool2);
        r.capturable = 0;
    }
    const int16_t rocks = p.allocated(kPoolRocks);
    for (int i = 0; i < rocks && i < p.records(kPoolRocks); ++i) {
        ObjectRecord& r = p.rec(kPoolRocks, i);
        if (i < sub16(rocks, w.small_rocks)) {  // big rocks
            r.size = side(w, 44);
            r.extent = 344;
            r.mass = 1400;
            r.radar_draw.set(kRadarBig);
            r.max_damage = 60;
            r.gap = side(w, 4);
        } else {  // small rocks
            r.size = side(w, 22);
            r.extent = 168;
            r.mass = 350;
            r.radar_draw.set(kRadarSmall);
            r.max_damage = 200;
            r.gap = side(w, 4);
            if (w.size == 2) r.gap = 4;
            if (w.size == 1 && w.small_rocks_aliased != 0) r.gap = 2;
            if (w.size == 0 && w.small_rocks_aliased != 0) r.gap = 1;
        }
        r.blast_size = 9;
        r.hit_sound = 8;
        r.radar_brush = 4;
        r.radar_color.set(0x00c0c0c0);
        r.on_damage.set(kDamageRock);
        r.capturable = 0;
        r.fixed = 0;
    }
    const int16_t c4 = w.meal == 0 ? 36 : 30, g4 = w.meal == 0 ? 6 : 4;
    for (int i = 0; i < p.allocated(kPool4); ++i) {
        ObjectRecord& r = p.rec(kPool4, i);
        r.size = side(w, c4);
        r.extent = shl16(c4, 3);
        r.gap = side(w, g4);
        r.mass = 110;
        r.hit_sound = 0x1e;
        r.radar_color.set(0x000000ff);
        r.blast_size = 10;
        r.radar_brush = 5;
        r.radar_draw.set(kRadarBig);
        r.on_damage.set(kDamagePool4);
        r.capturable = 1;
        r.fixed = 0;
    }
    for (int i = 0; i < p.allocated(5); ++i) {
        ObjectRecord& r = p.rec(5, i);
        r.mass = 120;
        r.hit_sound = 100;
        r.radar_color.set(0x000000ff);
        r.radar_draw.set(kRadarSmall);
        // seg7:0x570a, pool 5's handler [BYTES seg10:0x1056 seg10:0x105a] (M4 s2 MISSILE).
        r.on_damage.set(kDamagePool5);
        r.capturable = 0;
        r.fixed = 0;
    }
    // Pool 6, every allocated record (DGROUP:0x1e10, bound DGROUP:0x92f8): the missile template
    // [BYTES seg10:0x108a-0x1101] (s2-missile.md 6.1, verified claim 69; M4 s2 MISSILE).
    for (int i = 0; i < p.allocated(6); ++i) {
        ObjectRecord& r = p.rec(6, i);
        r.mass = 20;
        r.hit_sound = 6;
        r.radar_color.set(0x00007f00);
        r.max_damage = -1;
        r.blast_size = 5;
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamageGeneric);
        r.capturable = 0;
        r.fixed = 0;
    }
    {  // pool 7, record 0 (DGROUP:0x1e14), the ambulance [BYTES seg10:0x1103-0x11ac] (verified
       // claim 70; M4 s2 MISSILE)
        ObjectRecord& r = p.rec(7, 0);
        r.size = side(w, 40);
        r.extent = 320;
        r.gap = side(w, 6);
        r.mass = 800;
        r.hit_sound = 8;
        r.state = 1;
        r.max_damage = 800;
        r.radar_brush = 1;
        r.blast_size = 7;
        r.on_destroy.set(kDestroyGeneric);
        r.radar_draw.set(kRadarShip);
        r.on_damage.set(kDamagePool7);
        r.capturable = 0;
        r.fixed = 0;
    }
    for (int i = 0; i < p.allocated(kPoolGatePosts); ++i) {
        ObjectRecord& r = p.rec(kPoolGatePosts, i);
        r.vx = 0;
        r.vy = 0;
        r.capturable = 0;
    }
    for (int i = 0; i < p.allocated(kPool9); ++i) {
        ObjectRecord& r = p.rec(kPool9, i);
        r.size = side(w, 38);
        r.extent = 296;
        r.gap = side(w, 4);
        r.mass = 360;
        r.state = 1;
        r.hit_sound = 0x12;
        r.radar_brush = 6;
        r.max_damage = 80;
        r.blast_size = 4;
        r.radar_draw.set(kRadarDot);
        r.on_damage.set(kDamageGeneric);
        r.on_destroy.set(kDestroyGeneric);
        r.capturable = 0;
        r.fixed = 0;
        r.flame = 7;
    }
    for (int i = 0; i < p.allocated(10); ++i) {
        ObjectRecord& r = p.rec(10, i);
        r.size = side(w, 12);
        r.extent = 96;
        r.gap = side(w, 6);
        r.vx = 0;
        r.vy = 0;
        r.mass = 11;
        r.state = 1;
        r.hit_sound = 6;
        r.radar_brush = 4;
        r.radar_color.set(0x007f7f7f);
        r.max_damage = -1;
        r.blast_size = 0;
        r.on_destroy.set(kDestroyGeneric);
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamageGeneric);
        r.capturable = 0;
        r.fixed = 0;
    }
    for (int i = 0; i < p.allocated(11); ++i) {
        ObjectRecord& r = p.rec(11, i);
        r.gap = side(w, 4);
        r.mass = 101;
        r.state = 1;
        r.hit_sound = 0x12;
        r.radar_brush = 2;
        r.max_damage = 400;
        r.blast_size = 5;
        r.radar_draw.set(kRadarDot);
        r.on_damage.set(kDamageGeneric);
        r.on_destroy.set(kDestroyPool11);
        r.capturable = 1;
        r.fixed = 0;
    }
    // DGROUP:0x2408 (dword) and DGROUP:0x238c = 0 [BYTES seg10:0x1450].
}

// ---------------------------------------------------------------- programs and icons

namespace {

// seg9:0xac4(n, inc): bit n of the record's bitmap +0x1e2; inc first increments DGROUP:0x9200.
bool captured(World& w, int16_t n, bool inc) {
    if (inc) w.icon_number = add16(w.icon_number, 1);
    const DirView d = dv(w);
    const int16_t byte = idiv16(n, 8);  // sar with the sign fix: n / 8
    if (byte < 0 || nav::kDirIconsTaken + byte >= static_cast<int>(kDirRecordSize)) return false;
    return (d.b[static_cast<std::size_t>(nav::kDirIconsTaken + byte)] & (1u << (imod16(n, 8) & 7))) != 0;
}

// seg9:0x94c: the first pool-0 record with state != 0, or -1 [BYTES seg9:0x94c seg9:0x979
// seg9:0x99a seg9:0x9a0].
int free_slot(World& w) {
    for (int s = 0; s < w.pools.in_use(kPoolIcons); ++s)
        if (rec(w, kPoolIcons, s).state != 0) return s;
    dv(w).at(nav::kDirState) = 1;
    w.icon_tries = add16(w.icon_tries, 1);
    return -1;
}

// seg9:0x9b0(s) [BYTES seg9:0x9d1-0xab7].
void activate(World& w, SetupHost& h, int s, const std::string& name) {
    if (captured(w, w.icon_number, true)) return;
    if (w.icon_tries < w.icon_limit) {
        IconRecord& ir = w.icons[static_cast<std::size_t>(s)];
        ir.effect_countdown = 0;
        ir.flame_frame = 0;
        ir.killer_rec = 0xff;
        ir.killer_pool = 0xff;
        ir.shattered = 0;
        DirView d = dv(w);
        if (d.w(nav::kDirIconDamage + 2 * s) < 0) d.set_w(nav::kDirIconDamage + 2 * s, 0);
        ObjectRecord& r = rec(w, kPoolIcons, s);
        r.damage = d.w(nav::kDirIconDamage + 2 * s);
        ir.number = sub16(w.icon_number, 1);
        ir.name = name;
        r.state = 0;
        place_icon(w, h.rng, s);  // seg10:0x736
        r.vx = static_cast<int16_t>(mod16_or_zero(h.rng.rand(), 60) - 30);
        r.vy = static_cast<int16_t>(mod16_or_zero(h.rng.rand(), 60) - 30);
        w.icons_placed = add16(w.icons_placed, 1);
    } else {
        dv(w).at(nav::kDirState) = 1;
    }
    w.icon_tries = add16(w.icon_tries, 1);
}

// seg9:0x278(type, slot) [BYTES seg9:0x278 seg9:0x2f1 seg9:0x2fa seg9:0x307 seg9:0x33c].
void placeholder(World& w, SetupHost& h, int type, int slot, const std::string& name) {
    const int flag = (0x105 < type && static_cast<unsigned>(type - 0x106) < 2) ? 0 : 0x20;
    if (slot == -1) {
        slot = free_slot(w);
        if (slot == -1) return;
    }
    StripCell& c = w.strip[static_cast<std::size_t>(slot)];
    c.kind = StripCell::Kind::kPlaceholder;
    c.flag = flag;
    c.name = name;  // seg9:0x352 cuts the extension when it draws
    activate(w, h, slot, name);
}

// seg9:0x156(path) [BYTES seg9:0x156 seg9:0x176 seg9:0x178 seg9:0x1a5 seg9:0x1d2 seg9:0x1fc
// seg9:0x24f seg9:0x251].
void icons_of_file(World& w, SetupHost& h, const std::string& path, const std::string& name) {
    const int n = h.icons.count(path);
    h.walker.icon_call("seg9:0x156", path, -1, n);
    if (n == 0) {
        const bool any = h.icons.cell(path, 0).has_value();
        h.walker.icon_call("seg9:0x156", path, 0, any ? 2 : 0);
        placeholder(w, h, any ? 0x107 : 0, -1, name);
        return;
    }
    for (int k = 0;; ++k) {
        if (9 < w.icon_tries) return;
        if (n <= k) break;
        if (captured(w, w.icon_number, false)) {
            w.icon_number = add16(w.icon_number, 1);
            continue;
        }
        const int slot = free_slot(w);
        if (slot == -1) return;
        const std::optional<fmt::IconCell> cell = h.icons.cell(path, k);
        h.walker.icon_call("seg9:0x156", path, k, cell ? 2 : 0);
        StripCell& c = w.strip[static_cast<std::size_t>(slot)];
        if (cell) {  // PatBlt BLACKNESS, DrawIcon, DestroyIcon
            c.kind = StripCell::Kind::kIcon;
            c.cell = *cell;
        }
        if (blank_cell(c))
            placeholder(w, h, 0, slot, name);
        else
            activate(w, h, slot, name);
    }
}

}  // namespace

bool blank_cell(const StripCell& c) {
    switch (c.kind) {
    case StripCell::Kind::kBlack: return true;
    case StripCell::Kind::kIcon: return fmt::is_uniform(c.cell, c.cell.at(0, 0));  // GetPixel(0, 0)
    case StripCell::Kind::kPlaceholder: return false;  // the frame and the name are not black
    }
    return false;
}

void fill_icons(World& w, SetupHost& h) {
    // seg9:0xb2a [BYTES seg9:0xb2a seg9:0xbf5 seg9:0xbf7]
    DirView d = dv(w);
    for (int s = 0; s < w.pools.in_use(kPoolIcons); ++s) {
        if (s < kIconRecords) w.icons[static_cast<std::size_t>(s)].number = -1;
        ObjectRecord& r = rec(w, kPoolIcons, s);
        if (w.added != 0) {
            r.damage = -1;
            d.set_w(nav::kDirIconDamage + 2 * s, r.damage);
        }
        r.state = 1;
    }
    for (int s = 0; s < w.pools.in_use(1); ++s) rec(w, 1, s).state = 1;
    if (w.added != 0) {
        d.at(nav::kDir1d1) = 0;
        d.set_w(nav::kDirCaptured, 0);
        d.set_w(nav::kDirDestroyed, d.w(nav::kDirCaptured));
    }
    // seg9:0x0(8) [BYTES seg9:0x0 seg9:0x2a seg9:0x46 seg9:0x58 seg9:0x8e seg9:0xb8 seg9:0x100]
    w.icon_limit = 8;
    w.icons_placed = 0;
    w.icon_number = 0;
    w.icon_tries = 0;
    d.at(nav::kDirState) = 2;
    const std::string dir = w.handover.directory;
    for (const char* mask : {"*.exe", "*.dll"}) {  // DGROUP:0x71c, DGROUP:0x722
        nav::Walker::Find f = h.walker.find("seg9:0x0", dir + mask, nav::kAttrReadOnly);
        nav::FindEntry e;
        bool ok = f.next(e);
        while (ok && w.icon_tries < 10) {
            icons_of_file(w, h, dir + e.name, e.name);
            ok = f.next(e);
        }
    }
    if (w.icons_placed != 0 && d.b[nav::kDirState] != 1) d.at(nav::kDirState) = 0;
    w.icons_a = w.icon_tries < w.icon_limit ? w.icon_tries : w.icon_limit;
    w.icons_b = w.icons_a;
    w.icons_c = w.icons_a;
    w.icon_limit = 8;
    say(h, "world: icons seg9:0x0 " + std::to_string(w.icons_a) + " of " +
               std::to_string(w.icon_tries) + " candidates, " + std::to_string(w.icons_placed) +
               " placed, icon number " + std::to_string(w.icon_number));
}

// ---------------------------------------------------------------- placement

Rect16 centre_exclusion(const World& w) {
    // [BYTES seg10:0x998 seg10:0x99d]: all 16-bit, << DGROUP:0x9150.
    const int16_t cx = idiv16(kWorldCells, 2), cy = idiv16(kWorldCells, 2);
    const int16_t hw = idiv16(w.W, 2), hh = idiv16(w.H, 2);
    return Rect16{shl16(sub16(cx, hw), w.shift), shl16(sub16(cy, hh), w.shift),
                  shl16(add16(cx, hw), w.shift), shl16(add16(cy, hh), w.shift)};
}

void place_rock(World& w, shell::Rng& rng, int i) {
    // seg10:0x864 [BYTES seg10:0x8e4-0x994]
    ObjectRecord& r = rec(w, kPoolRocks, i);
    const Rect16 ex = centre_exclusion(w);
    do {
        r.charge = 0;
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.vx = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.vy = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        if ((r.vx < 0 ? -r.vx : r.vx) < 10 && (r.vy < 0 ? -r.vy : r.vy) < 10) r.vx = add16(r.vx, 20);
        r.state = 0;
        r.flame = 0;
        r.vanish_state = 0;
        r.cool_at.set(0);
        r.angle = mod16_or_zero(rng.rand(), 1700);
    } while (pt_in_rect(ex, r.x, r.y));
}

void place_pool9(World& w, shell::Rng& rng, int i) {
    // seg10:0xa26 [BYTES seg10:0xa3a-0xaf3]
    ObjectRecord& r = rec(w, kPool9, i);
    const Rect16 ex = centre_exclusion(w);
    do {
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.vx = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.vy = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.state = 0;
        r.vanish_state = 0;
        r.angle = mod16_or_zero(rng.rand(), 900);
    } while (pt_in_rect(ex, r.x, r.y));
}

void place_pool4(World& w, shell::Rng& rng, int i) {
    // seg9:0xdf6 [BYTES seg9:0xdf6 seg9:0xe81 seg9:0xe99 seg9:0xfe1]
    const Rect16 ex = centre_exclusion(w);
    bool again = true;
    while (again) {
        ObjectRecord& r = rec(w, kPool4, i);
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.vx = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.vy = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.angle = 0;
        if ((w.meal == 3 || w.meal == 4) && i % 2 == 1) r.angle = 5;
        if (w.meal == 1 || w.meal == 2 || (w.meal == 4 && (i & 1) == 0))
            r.on_destroy.set(kDestroyPickup);
        else
            r.on_destroy.set(kDestroyGeneric);
        r.flame = 0;
        r.damage = 0;
        r.charge = 0;
        r.race_status = 0;
        r.state = w.kind == 6 ? 1 : 0;
        again = pt_in_rect(ex, r.x, r.y);
        if (w.pools.in_use(kPool4) == 17 && i == 16) {
            // The ring of 17: the offsets DGROUP:0x104c + 4k (y) and 0x104e + 4k (x) from the
            // file, times 208 [BYTES DGROUP:0x104c seg9:0xfe1].
            static constexpr int16_t kOff[17][2] = {{0, 0},   {0, -16},  {6, -15},  {11, -11}, {15, -6},
                                                    {16, 0},  {15, 6},   {11, 11},  {6, 15},   {0, 16},
                                                    {-6, 16}, {-11, 11}, {-15, 6},  {-16, 0},  {-15, -6},
                                                    {-11, -11}, {-6, -15}};
            ObjectRecord& r0 = rec(w, kPool4, 0);
            r0.vy = 0;
            r0.vx = r0.vy;
            for (int k = 1; k < 17; ++k) {
                ObjectRecord& q = rec(w, kPool4, k);
                q.y = imod16(add16(mul16(kOff[k][0], 208), r0.y), shl16(kWorldCells, 3));
                q.x = imod16(add16(mul16(kOff[k][1], 208), r0.x), shl16(kWorldCells, 3));
                q.vy = 0;
                q.vx = q.vy;
            }
        }
    }
}

void place_icon(World& w, shell::Rng& rng, int i) {
    // seg10:0x736 [BYTES seg10:0x736 seg10:0x757 seg10:0x776]
    ObjectRecord& r = rec(w, kPoolIcons, i);
    const Rect16 ex = centre_exclusion(w);
    do {
        r.fixed = 0;
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.flame = 0;
    } while (pt_in_rect(ex, r.x, r.y));
}

void place_gates(World& w, SetupHost& h) {
    // seg9:0x10d4 [BYTES seg9:0x10d4 seg9:0x11e7 seg9:0x1218 seg9:0x18b8 seg9:0x18cc seg9:0x1aaf
    // seg9:0x1be0]
    shell::Rng& rng = h.rng;
    Pools& p = w.pools;
    DirView d = dv(w);
    const int16_t n_posts = mul16(w.gates, 2);
    const int16_t cells_x = kWorldCells, cells_y = kWorldCells;
    for (int k = 0; k < n_posts; ++k) {
        ObjectRecord& r = p.rec(kPoolGatePosts, k);
        off_screen(r);
        r.damage = w.added == 0 ? d.w(nav::kDirHazardDamage + 2 * k) : int16_t(0);
        int16_t x, y;
        if (w.added == 0) {
            x = d.w(nav::kDirHazardX + 4 * k);
            y = d.w(nav::kDirHazardY + 4 * k);
        } else {  // two numbers drawn and not used [BYTES seg9:0x10d4]
            x = mul16(add16(mod16_or_zero(rng.rand(), sub16(cells_x, 60)), 30), 8);
            y = mul16(add16(mod16_or_zero(rng.rand(), sub16(cells_y, 60)), 30), 8);
        }
        r.state = 0;
        r.gap = side(w, 6);
        r.flame = 2;
        r.fixed = 1;
        w.pool8[static_cast<std::size_t>(k)].at(HazardEntryLayout::kClass) = -1;
        r.mass = 0xdac;
        r.size = side(w, 34);
        r.extent = 272;
        r.hit_sound = 8;
        r.radar_brush = 1;
        r.radar_draw.set(kRadarDot);
        r.on_damage.set(kDamageRock);
        w.pool8[static_cast<std::size_t>(k)].at(HazardEntryLayout::kKind) = 3;
        if ((k & 1) != 0) continue;
        const int g = k / 2;
        GateRecord& gr = w.gate[static_cast<std::size_t>(g)];
        gr.width = 1200;
        gr.min_width = 80;
        if (w.kind == 6) {
            const auto c = static_cast<std::size_t>(w.course) % 3;
            x = lo16(w.race_gate[2 * c] - idiv16(gr.width, 2) - 160);
            y = w.race_gate[2 * c + 1];
        } else if (w.added != 0) {
            x = shl16(mod16_or_zero(rng.rand(), sub16(cells_x, 300)), 3);
            y = mul16(add16(mod16_or_zero(rng.rand(), sub16(cells_y, 200)), 200), 8);
        }
        if (w.added == 0 || w.kind == 6) {
            // Objects under the gate move down by 1600 [BYTES seg9:0x10d4].
            const Rect16 gate = rect16(x - 720, y - 720, x + 2400, y + 1200);
            for (int pool : {0, 3, 4, 9}) {
                for (int a = 0; a < p.in_use(pool); ++a) {
                    ObjectRecord& o = p.rec(pool, a);
                    const Rect16 b = rect16(o.x - 160, o.y - 160, o.x + 320, o.y + 320);
                    if (intersect(gate, b)) o.y = imod16(add16(o.y, 1600), shl16(cells_y, 3));
                }
            }
        } else {
            // Redrawn while the gate meets any in-use object of pools 0-13 [BYTES seg9:0x10d4].
            bool clear = false;
            while (!clear) {
                const Rect16 gate = rect16(x - 720, y - 720, x + 2400, y + 1200);
                clear = true;
                for (int pool = 0; pool < w.roles.ships; ++pool) {
                    for (int a = 0; a < p.in_use(pool); ++a) {
                        const ObjectRecord& o = p.rec(pool, a);
                        const Rect16 b = rect16(o.x - 160, o.y - 160, o.x + 320, o.y + 320);
                        if (intersect(gate, b)) {
                            clear = false;
                            x = shl16(mod16_or_zero(rng.rand(), sub16(cells_x, 300)), 3);
                            y = mul16(add16(mod16_or_zero(rng.rand(), sub16(cells_y, 200)), 200), 8);
                            break;
                        }
                    }
                }
            }
        }
        ObjectRecord& post = p.rec(kPoolGatePosts, k);
        ObjectRecord& post2 = p.rec(kPoolGatePosts, k + 1);
        post.x = x;
        post.y = y;
        post2.x = x;
        post2.y = y;
        post2.x = add16(post2.x, add16(post.extent, gr.width));
        gr.post = static_cast<int16_t>(k);
        ObjectRecord& c0 = p.rec(kPoolGateCentres, k);
        ObjectRecord& c1 = p.rec(kPoolGateCentres, k + 1);
        c0.x = add16(x, add16(idiv16(gr.width, 2), 160));
        c0.y = sub16(y, 150);
        c1.x = add16(x, add16(idiv16(gr.width, 2), 160));
        c1.y = y;
        const int16_t bx = add16(post.x, post.extent);
        const int16_t by = add16(idiv16(post.extent, 2), post.y);
        gr.beam = rect16(bx, by - 24, bx + gr.width, by + 24);
        c0.mass = 0;
        c0.size = 0;
        c0.extent = 0;
        c1.mass = 0;
        c1.size = 0;
        if (k == 2) w.gate[1].speed = 1;
        if (k == 4) w.gate[2].speed = 2;
    }
    // seg9:0x4896 (places.h). Its view-origin copies DGROUP:0x240c / 0x2410 are not handed to
    // the view: seg8:0x0 rewrites them at the wave's first frame and no reader before it is
    // known [OPEN s6-places.md "Later stages" S3].
    if (w.added != 0 && w.kind != 6) (void)make_special_places(w, h.rng);  // [BYTES seg9:0x1655-0x1664]

    // The hazards [BYTES seg9:0x10d4 seg9:0x18b8 seg9:0x18cc seg9:0x1aaf seg9:0x1be0].
    for (int k = n_posts; k < p.in_use(kPoolGatePosts); ++k) {
        ObjectRecord& r = p.rec(kPoolGatePosts, k);
        Pool8Entry& e = w.pool8[static_cast<std::size_t>(k)];
        off_screen(r);
        if (w.added == 0) {
            r.damage = d.w(nav::kDirHazardDamage + 2 * k);
            e.at(HazardEntryLayout::kAngle) = d.w(nav::kDirHazardAngle + 2 * k);
        } else {
            r.damage = 0;
        }
        int16_t x = r.x, y = r.y;
        if (w.added == 0 && w.kind != 6) {
            x = d.w(nav::kDirHazardX + 4 * k);
            y = d.w(nav::kDirHazardY + 4 * k);
            e.at(HazardEntryLayout::kPlace) = place_of_record(w, k);  // the last match [BYTES seg9:0x1837-0x1866]
        } else {
            bool found = false;
            for (int q = 0; q < w.place_count; ++q) {
                if (in_place_range(place_at(w, q), k)) {  // the first match [BYTES seg9:0x169a-0x16d5]
                    found = true;
                    e.at(HazardEntryLayout::kPlace) = static_cast<int16_t>(q);
                    r.fixed = 1;
                    break;
                }
            }
            if (!found) {
                e.at(HazardEntryLayout::kPlace) = -1;
                if (w.kind != 6) {
                    bool ok = false;
                    while (!ok) {
                        ok = true;
                        x = shl16(mod16_or_zero(rng.rand(), cells_x), 3);
                        y = shl16(mod16_or_zero(rng.rand(), cells_y), 3);
                        int16_t dx, dy;
                        for (int g = 0; g < w.gates; ++g) {
                            const ObjectRecord& c = p.rec(kPoolGateCentres, 2 * g);
                            if (distance_cells(c.x, c.y, x, y, dx, dy, cells_x, cells_y) < 150) ok = false;
                        }
                        for (int q = 0; q < w.place_count; ++q) {
                            const SpecialPlace pl = place_at(w, q);
                            if (distance_cells(pl.x, pl.y, x, y, dx, dy, cells_x, cells_y) <
                                add16(sar16(pl.radius, 3), 200))
                                ok = false;
                        }
                        for (int q = 0; q < k; ++q) {
                            const ObjectRecord& o = p.rec(kPoolGatePosts, q);
                            if (distance_cells(o.x, o.y, x, y, dx, dy, cells_x, cells_y) < 80) ok = false;
                        }
                    }
                }
                // A race takes seg9:0x225a's position (M6, ruling R3).
                if (w.kind == 6)
                    guard_todo(g_once_race_position, "a race hazard's position seg9:0x225a (M6)", "seg9:0x17f5");
            }
        }
        r.x = x;
        r.y = y;
        r.state = 0;
        r.gap = side(w, 5);
        r.fixed = 1;
        if (k < add16(n_posts, w.categories[2])) {
            r.mass = 0xdac;
            r.hit_sound = 8;
            r.radar_brush = 4;
            r.radar_draw.set(kRadarDot);
            r.on_damage.set(kDamageGeneric);
            r.on_destroy.set(kDestroyGeneric);
            const int16_t cls = k < add16(n_posts, w.block_counts[0]) ? w.block_classes[0] : w.block_classes[1];
            e.at(HazardEntryLayout::kWeapon) = hazard_class(w, cls).weapon;
            e.at(HazardEntryLayout::kClass) = cls;
            if (cls == 3) {
                r.gap = side(w, 4);
                r.size = side(w, 14);
                r.extent = 0x70;
                r.max_damage = 12000;
                r.blast_size = 0;
            } else {
                if (cls == 4) {
                    r.gap = side(w, 4);
                    r.size = side(w, 20);
                    r.extent = 0x98;
                } else {
                    r.gap = side(w, 6);
                    r.size = side(w, 34);
                    r.extent = 0x110;
                }
                r.max_damage = 120;
                r.blast_size = 8;
            }
            e.at(HazardEntryLayout::kKind) = 1;
            if (e.at(HazardEntryLayout::kWeapon) != 4) r.flame = 2;
        } else {
            e.at(HazardEntryLayout::kKind) = 2;
            const std::size_t sel = (add16(add16(n_posts, w.categories[2]), w.gun_counts[0]) <= k) ? 1 : 0;
            const int16_t cls = w.hazard_class[sel];
            const HazardClass& hc = hazard_class(w, cls);
            e.at(HazardEntryLayout::kGraphicA) = hc.graphic_a;
            e.at(HazardEntryLayout::kGraphicB) = hc.graphic_b;
            e.at(HazardEntryLayout::kImageKey) = hc.image_key;
            e.at(HazardEntryLayout::kWeapon) = hc.weapon;
            e.at(HazardEntryLayout::kBurst) = hc.burst;
            r.mass = hc.mass;
            r.fixed = w.kind == 6 ? 1 : hc.stationary;
            r.blast_size = 9;
            r.max_damage = hc.max_damage;
            if (r.max_damage < abs16(r.damage)) r.state = 1;  // seg9:0x88ba [BYTES seg9:0x1b19-0x1b2c]
            if (e.at(HazardEntryLayout::kWeapon) != 4) r.flame = 5;
            if (w.added != 0 && e.at(HazardEntryLayout::kWeapon) == -1) {
                if ((rng.rand() & 1) == 0) e.at(HazardEntryLayout::kWeapon) = -3;
            } else if (w.added == 0 && e.at(HazardEntryLayout::kWeapon) == -1 && r.damage < 0) {
                r.damage = sub16(0, r.damage);  // [BYTES seg9:0x1baf]
                e.at(HazardEntryLayout::kWeapon) = -3;
            }
            e.at(HazardEntryLayout::kClass) = cls;
            r.hit_sound = 6;
            r.radar_brush = 4;
            r.radar_draw.set(kRadarDot);
            r.on_damage.set(kDamageGeneric);
            r.on_destroy.set(kDestroyPickup);
            // seg10:0x18b0(+0x22, +0x20, +0x2a, fan, class) before the size stores, which read the
            // class bytes +8/+9 it writes (hc refers to the row) [BYTES seg9:0x1c18-0x1c32]; then
            // seg10:0x533a(weapon) for a weapon above 0 with W(w)+0x0a != 0 [BYTES seg9:0x1c38-0x1c54]
            // (hazard_images.h) (M5 s6 IMAGES).
            HazardEntry he = hazard_entry(w, k);
            const std::optional<std::int16_t> built =
                h.hazard_image ? h.hazard_image(w, hazard_image_request(e, w.classes)) : std::nullopt;
            const std::int16_t image_slot = built.value_or(he.image_slot());
            const std::int16_t gun_weapon = he.weapon();
            if (gun_weapon > 0 && missile_state().words.word(gun_weapon, ww::kKind) != 0 && h.hazard_weapon_image)
                h.hazard_weapon_image(gun_weapon);
            r.gap = sprite_side(hc.cell_gap, w.size);
            r.size = sprite_side(hc.cell_side, w.size);
            r.extent = shl16(hc.cell_side, 3);
            he.image_slot() = image_slot;  // [BYTES seg9:0x1cb3]
        }
        if (e.at(HazardEntryLayout::kWeapon) == 1)
            e.at(HazardEntryLayout::kFireBase) = static_cast<int16_t>(mod16_or_zero(rng.rand(), 7) * 500 + 600);
        else
            e.at(HazardEntryLayout::kFireBase) = static_cast<int16_t>(mod16_or_zero(rng.rand(), 7) * 500 + 1200);
        e.at(HazardEntryLayout::kNextFire) = 0;
        e.at(HazardEntryLayout::kNextFire + 2) = 0;
        e.at(HazardEntryLayout::kFireRandom) = static_cast<int16_t>(mod16_or_zero(rng.rand(), mul16(add16(w.wave, 1), 200)) + 20);
        int16_t t = mul16(add16(w.wave, 5), 3);
        e.at(HazardEntryLayout::kBallLife) = 22 < t ? int16_t(22) : t;
        e.at(HazardEntryLayout::kCoin) = mod16_or_zero(rng.rand(), 2);
        if (e.at(HazardEntryLayout::kClass) != 4 && e.at(HazardEntryLayout::kClass) != 3) {
            r.x = sub16(r.x, idiv16(r.extent, 2));
            r.y = sub16(r.y, idiv16(r.extent, 2));
        }
        for (int q = 0; q < w.place_count; ++q) {
            if (in_place_range(place_at(w, q), k)) {
                r.fixed = 1;
                break;
            }
        }
    }
    // seg10:0x1dd8, the image cache's eviction, after the hazard loop [BYTES seg9:0x1e54]
    // (hazard_images.h) (M5 s6 IMAGES).
    if (h.evict_hazard_images) h.evict_hazard_images(w);
    // Icons at the special places [BYTES seg9:0x10d4].
    int16_t slot = 0;
    for (int q = 0; q < w.place_count; ++q) {
        const SpecialPlace pl = place_at(w, q);
        const bool first = q == 0;
        if (first || (place_at(w, q - 1).x != pl.x && place_at(w, q - 1).y != pl.y)) {
            if (slot < p.records(kPoolIcons)) {
                ObjectRecord& o = p.rec(kPoolIcons, slot);
                o.fixed = 1;
                o.vy = 0;
                o.vx = o.vy;
                o.x = sub16(pl.x, 0x80);
                o.y = sub16(pl.y, 0x80);
            }
            slot = add16(slot, 1);
            w.budget_spent = add16(w.budget_spent, mul16(add16(sub16(pl.end, pl.first), 5), 2));
        }
    }
    if (w.kind == 6 && p.in_use(kPoolIcons) != 0) {  // the race lines the icons up (M6)
        const auto c = static_cast<std::size_t>(w.course) % 3;
        const int16_t y0 = w.race_icon_line[2 * c];
        const int16_t x0 = p.rec(kPoolGateCentres, 0).x;
        const int16_t n = p.in_use(kPoolIcons);
        for (int k = 0; k < n; ++k) {
            ObjectRecord& o = p.rec(kPoolIcons, k);
            o.fixed = 1;
            o.vy = 0;
            o.vx = 0;
            o.x = add16(mul16(lo16(idiv16(mul16(sub16(n, 1), 64), 2) - k * 64 - 16), 8), x0);
            o.y = sub16(y0, 0x168);
        }
    }
    d.at(nav::kDirGates) = static_cast<std::uint8_t>(w.gates);
    if (w.kind == 6) d.at(nav::kDirGates) = static_cast<std::uint8_t>(-1 - w.course);
    for (int k = 0; k < p.in_use(kPoolGatePosts) && 4 * k + 3 < static_cast<int>(kDirRecordSize); ++k) {
        d.set_w(nav::kDirHazardX + 4 * k, p.rec(kPoolGatePosts, k).x);
        d.set_w(nav::kDirHazardY + 4 * k, p.rec(kPoolGatePosts, k).y);
    }
    // seg9:0x2012 for a race (M6) [OPEN].
}

void ship_setup_minimal(World& w) {
    w.last_ship = 0;
    w.player = 0;
    w.pools.resize(kPoolShips, 1);
    w.pools.set_in_use(kPoolShips, 1);
    ObjectRecord& r = w.pools.rec(kPoolShips, 0);
    r.frame = 0;  // seg14:0x15fa: heading 0 [BYTES seg14:0x15fa]
}

ShipCellRaw ship_cell_raw(int16_t body_height) {
    // [bp-0xc] = 5 when ordinal 5's result has bit 0 set, else 6 [BYTES seg14:0x12e0-0x12f0]
    return ShipCellRaw{body_height, static_cast<int16_t>((body_height & 1) != 0 ? 5 : 6)};
}

void ship_cell_sizes(ObjectRecord& o, ShipCellRaw raw, int16_t size) {
    int16_t side = raw.side;  // [bp-0x24] from +0x22 [BYTES seg14:0xb97 seg14:0xb9b]
    int16_t gap = raw.gap;    // [bp-0x88] from +0x24 [BYTES seg14:0xbad seg14:0xbb1]
    if (size == 0 && (side & 1) != 0) {  // [BYTES seg14:0xbb5-0xbc5]
        side = add16(side, 1);
        gap = 4;
    }
    o.size = sar16(shl16(side, size), 1);  // [BYTES seg14:0xbcb-0xbe5]
    o.gap = sar16(shl16(gap, size), 1);    // [BYTES seg14:0xbf8-0xc04]
    o.extent = shl16(side, 3);             // [BYTES seg14:0xc2a-0xc30]
}

void place(World& w, SetupHost& h) {
    // seg9:0x6624 [BYTES seg9:0x6624 seg9:0x6633 seg9:0x663c]
    if (w.placed != 0) return;
    w.placed = 1;
    // The status dialog 0x65 (CreateDialog) while the state is not 3 is the renderer's [DESIGN].
    Pools& p = w.pools;
    w.frames = 0;
    w.burst_count = 0x65;
    // Every allocated pool-6 record: entry age DGROUP:0x66ec + 0x1c·i = 0x191 and `state` 1
    // [BYTES seg9:0x669c seg9:0x66a0 seg9:0x66ae seg9:0x66b7] (verified claim 72; M4 s2 MISSILE).
    for (int i = 0; i < p.allocated(6); ++i) {
        p.missile(i).age = 0x191;
        p.rec(6, i).state = 1;
    }
    for (int i = 0; i < p.allocated(10); ++i) p.rec(10, i).state = 1;
    // The link slots DGROUP:0x65cc + 0x20 k, k < DGROUP:0x9300: both ends' pools -1 (M3 s4 DRAW)
    // [BYTES seg9:0x66ce seg9:0x66dd seg9:0x66e1].
    for (int k = 0; k < p.allocated(10) && k < kLinkSlots; ++k) {
        w.links[static_cast<std::size_t>(k)].pool_a = -1;
        w.links[static_cast<std::size_t>(k)].pool_b = -1;
    }
    w.entry_effect_pools.fill(-1);
    w.smoke_count = 0;
    w.effect_count = 0;
    // The nine shot slots DGROUP:0x6098: +0x74 = 50, +0x76 = -1 (shots.h) [BYTES seg9:0x6624].
    place_shot_slots(shot_state());
    clear_effects(w.effects);
    smoke_place(w.smoke);  // the smoke counters DGROUP:0x58cc + 0x14·k = -1 [BYTES seg9:0x6747-0x675d]
    // E(r)+0 = -1 and `state` 1 for every allocated pool-5 record (fuel_balls.h) [BYTES
    // seg9:0x677b-0x67af] (M4 s7 FUEL).
    pool5_wave_start(p, w.roles.pool5, pool5_tables());
    for (World::Particle& q : w.particles) {
        q.age = 0;
        q.x = -100;
        q.y = -100;
    }
    w.amb_state = 10;
    // The beam brush index DGROUP:0x9492 and its step DGROUP:0x9494 (M3 s4 DRAW) [BYTES
    // seg9:0x67f4 seg9:0x67f7 seg9:0x67fa].
    w.beam_step = 1;
    w.beam_index = 1;
    for (int i = 0; i < p.in_use(kPoolRocks); ++i) place_rock(w, h.rng, i);  // [BYTES seg9:0x6807]
    for (int i = 0; i < p.in_use(kPool9); ++i) place_pool9(w, h.rng, i);     // [BYTES seg9:0x6822]
    w.tank_mover_on = 1;
    for (int i = 0; i < p.in_use(kPool4); ++i) place_pool4(w, h.rng, i);     // [BYTES seg9:0x6843]
    place_gates(w, h);                                                         // [BYTES seg9:0x6854]
    w.clock = now_of(h);                                                  // [BYTES seg9:0x6859]
    p.set_in_use(7, 0);
    ambulance_placement(ambulance_state());  // DGROUP:0x9e5b, 0x9e4b, 0x9e45 = 0 [BYTES seg9:0x6865-0x686d] (M4 s3 fixer)
    w.amb_state = 10;
    p.rec(7, 0).state = 1;  // the ambulance, DGROUP:0x1e14 [BYTES seg9:0x6876 seg9:0x687a] (claim 71)
    // seg14:0x3eda, seg14:0x0(-1), seg14:0x4074 [BYTES seg9:0x685e seg9:0x6883 seg9:0x688a seg9:0x6890]
    if (h.ship_setup)
        h.ship_setup(w);
    else
        ship_setup_minimal(w);
    w.entry_pending = 1;
    for (int q = 0; q < kStartupPools; ++q) {  // [BYTES seg9:0x6624]
        for (int i = 0; i < p.allocated(q) && i < p.records(q); ++i) {
            ObjectRecord& r = p.rec(q, i);
            r.src_y = r.gap;
            r.vanish_state = 0;
            r.owner_pool = -1;
            r.held_pool = -1;
        }
    }
    // seg9:0x6db0 (every ship's fuel to its design tank) only in a kind-6 wave; its three
    // sounds are M6 [OPEN M6]. Every other wave keeps the roster's fuel (roster.h ship_from_roster)
    // [BYTES seg9:0x6901 seg9:0x6906 seg9:0x6909] (M4 s3 ROSTER, claim 25).
    if (w.kind == 6) refuel_all(w);
    w.defender_launch_due = w.clock + 10000;
    // `sub eax, eax; mov dword [0x6da8], eax`: the re-entry deadline cleared at every placement,
    // so a watch store of the tick (player_tick.cpp reentry_watch) whose step 20 has not run
    // when a wave ends does not reach the next wave [BYTES seg9:0x694a-0x694d] (M4 s8 fixer,
    // review M2). The frame's FrameGlobals::reentry_due takes it at the next sync
    // (flight_hooks.cpp, ambulance.cpp).
    ambulance_state().reentry_due = 0;
    // seg11:0xae94 and seg11:0x2f8c (the weapon picture) run only for wave 1 or a restored game;
    // the program runs them at the wave start (src/hud/wave_win32.cpp) [BYTES seg9:0x6951
    // seg9:0x6958 seg9:0x695c seg9:0x695e seg9:0x6963] (M3 s4 fixer, review M6).
    w.picture_due = w.wave == 1 || w.restored != 0;
    // DGROUP:0x8e2c = 0 [BYTES seg9:0x6968-0x696b] (World::pilot, callin.h) and DGROUP:0x9378 =
    // PlayMode [BYTES seg9:0x6987-0x698a] (shift.h ShiftWords::saved_mode) (M5 s3 integrate, ENTRY
    // binding 7).
    w.pilot.callin_frame = 0;
    shift_words().saved_mode = w.play_mode;
    // DGROUP:0x92e4 stays set through the restored first wave: seg9:0x6cc4 clears it at the
    // debriefing entry (wave_end.cpp debrief_entry) [BYTES seg9:0x6ceb] (M4 s3 ROSTER).
    say(h, "world: placement seg9:0x6624 wave " + std::to_string(w.wave) + ", gate 0 at (" +
               std::to_string(p.rec(kPoolGatePosts, 0).x) + ", " + std::to_string(p.rec(kPoolGatePosts, 0).y) +
               "), " + std::to_string(p.in_use(kPoolRocks)) + " rocks");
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

// The collision context of the briefing's icon calls seg7:0x233c(0, k, 0) and seg7:0x2512 (M4 s5
// ICONS): their pictures go to icon_effects.h's plans (deferred until the strip's pixels exist,
// icon_effects.h defer_icon_plans); seg7:0x65aa(0, k) draws nothing here, because the IS_ICON
// column DGROUP:0x9458 and the HUD windows are closed at the debriefing entry (seg9:0x6cc4 steps
// 2 and 7, core.md) and not made before wave 1, so seg7:0x64ac returns at once [BYTES
// seg7:0x64be] [DESIGN].
class BriefingIconHost final : public CollideHost {
public:
    void icon_crack(const CrackPlan& p) override { icon_draw(p); }
    void refresh_object(int pool, int rec) override { (void)pool, (void)rec; }
};

struct BriefingIcons {
    BriefingIconHost host;
    WaveGlobals g;
    CollideGlobals c;
    ViewState view;
    std::int16_t collider_pool = 0, collider_rec = 0, rock_heat = 0;
    CollideCtx x;
    BriefingIcons(World& w, shell::Rng& rng)
        : x{w, g, c, host, view, nullptr, rng, collider_pool, collider_rec, rock_heat} {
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

void enter_briefing(World& w, SetupHost& h) {
    // seg9:0x5cca [BYTES seg9:0x5cca]
    w.placed = 0;  // DGROUP:0x93b0 = 0 [BYTES seg9:0x5d24]
    load(w, h);        // seg9:0x22b4(1) [BYTES seg9:0x5d3c]
    w.pools.rec(7, 0).state = 1;  // the ambulance, DGROUP:0x1e14 [BYTES seg9:0x5d42 seg9:0x5d46] (claim 71)
    w.amb_state = 10;
    w.served_ship = -1;
    ambulance_briefing_entry(ambulance_state(), w);  // DGROUP:0x9e5b = 1, DGROUP:0x1e88 = 0 [BYTES seg9:0x5d35 seg9:0x5d58] (M4 s3 fixer)
    // seg10:0x5b30: the strip for N = the pool-0 in-use count, blacked [BYTES seg10:0x5b3d].
    w.strip_slots = w.pools.in_use(kPoolIcons);
    for (StripCell& c : w.strip) c = StripCell{};
    // The strip's pictures from here to seg9:0x94ba wait for its pixels (icon_effects.h): a list
    // a missing flush left behind is dropped [DESIGN].
    clear_icon_plans();
    defer_icon_plans(true);
    fill_icons(w, h);  // seg9:0xb2a [BYTES seg9:0x5d66]
    icon_backup_all(w);  // seg10:0x506c, the bare icons into slot 32 [BYTES seg9:0x5d6b]
    BriefingIcons bi(w, h.rng);
    // seg7:0x233c(0, k, 0) for k < 8 (s5-icons.md 4.3, verified claims 50, 51): each record's
    // `damage` into directory word +0x1d2 + 2k (the -1 of the directory's first seg9:0xb2a stays
    // in the records it did not activate), and the cracks of a damaged icon at the unscaled 32 / 6
    // [BYTES seg9:0x5d70-0x5d8b].
    for (int k = 0; k < kIconRecords; ++k) icon_damage(bi.x, 0, k, 0);
    w.w8e34.fill(-1);  // [BYTES seg9:0x5d8d-0x5da4]
    // seg10:0x6308(0xd, -1, -1, -1) [BYTES seg9:0x5da6-0x5db3] (hud/icon_images.h
    // IconImages::strip_rescale) (M4 s8 SIZE-SITES); seg9:0x94ba [BYTES seg9:0x94ba] (verified
    // claims 21, 22).
    icon_draw(IconStripRescalePlan{w.size});
    icon_overlay_pass(bi.x);
    defer_icon_plans(false);
    w.inner_demon = 0;
    w.w913a = 0;
    w.w913c = 0;
    w.last_effect = 0;
    w.autopilot = 0;  // [BYTES seg9:0x5dd9] (M5 s3 integrate, ENTRY binding 7)
    int16_t live = 0;
    for (int k = 0; k < kIconRecords; ++k)
        if (w.pools.rec(kPoolIcons, k).state == 0) ++live;
    w.hit_stamp.fill(0);
    w.budget_spent = add16(w.budget_spent, mul16(live, 4));
    w.pod_recipient.fill(-1);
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
    if (w.kind == 6) w.w94ca = w.wave;
}

void start_wave(World& w, SetupHost& h) {
    // seg9:0x60bc [BYTES seg9:0x60ff seg9:0x6320]
    w.info_mode = 2;
    w.amb_state = 10;
    w.hall_of_justice = 0;  // the Hall of Justice flag [BYTES seg9:0x6111]
    // seg8:0x190e at seg9:0x6117: the stars, six rand() each before the chance block (M3 s4
    // DRAW) [BYTES seg9:0x6117]. seg13:0x2dcc (the radar brushes, called at seg9:0x611c) is
    // unread and not ported [OPEN seg13:0x2dcc] [BYTES seg9:0x611c].
    init_stars(w, h.rng);
    w.wave_event_pending = 0;
    ShipRecord& me = w.ships[static_cast<std::size_t>(w.player)];
    const int16_t since = sub16(w.wave, w.w93ac);
    // world.md "Chance block"; the edition DGROUP:0x920c neither 0 nor 3 (M3 s3 fixer, C029)
    // [BYTES seg9:0x6126 seg9:0x612c].
    if (4 < w.score_level && w.handover.demons_gate == 0 && w.kind != 6 && w.kind != 7 &&
        w.edition != 0 && w.edition != 3 && (add16(w.budget_spent, 30) < w.budget || 15 < since)) {
        // The count loop k = 0 ... n - 1 and the chance's second loop k = 1 ... n (one slot later)
        // [BYTES seg9:0x617d seg9:0x61bb seg9:0x61cf seg9:0x61dd seg9:0x6217 seg9:0x6229], read by
        // the M3 s4 input analyst and implementer; an independent verifier is still due [OPEN
        // weapon-slot count].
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
    Pools& p = w.pools;
    const std::uint32_t now = now_of(h);
    for (int i = 0; i <= w.last_ship && i < p.records(kPoolShips); ++i) {
        ObjectRecord& s = p.rec(kPoolShips, i);
        ShipRecord& sr = w.ships[static_cast<std::size_t>(i)];
        s.scr_y = -100;  // [BYTES seg9:0x63ca seg9:0x63d2]
        bool resident = false;
        if (w.added == 0) {
            for (int k = 0; k < 9; ++k)
                if (i != w.player && dv(w).s8(nav::kDirResidents + k) == sr.roster_index) resident = true;
        }
        if (!resident || w.kind == 6) {
            // Off-world, the player at the first gate's centre [BYTES seg9:0x6320-0x633a].
            s.x = -1000;
            s.y = static_cast<int16_t>((-10 - i) * 100);
            if (i == w.player) {
                const ObjectRecord& c = p.rec(kPoolGateCentres, 0);
                s.x = c.x;
                s.y = c.y;
                if (h.recentre) h.recentre(w);  // seg8:0x0
            }
            s.state = 100;
            sr.entry_time.set(now + static_cast<std::uint32_t>(i) * 500000u);
            s.vx = 0;
            s.vy = -30;
        } else {
            // A resident ship [BYTES seg9:0x6433-0x6488 seg9:0x628a-0x62f6].
            bool hit = true;
            while (hit) {
                s.x = shl16(mod16_or_zero(h.rng.rand(), kWorldCells), 3);
                s.y = shl16(mod16_or_zero(h.rng.rand(), kWorldCells), 3);
                const Rect16 a = rect16(s.x, s.y, s.x + s.extent, s.y + s.extent);
                hit = false;
                for (int q = 0; q < 14; ++q)
                    for (int k = 0; k < p.in_use(q); ++k) {
                        const ObjectRecord& o = p.rec(q, k);
                        if (intersect(a, rect16(o.x, o.y, o.x + o.extent, o.y + o.extent))) hit = true;
                    }
            }
            s.state = 0;
            s.vx = static_cast<int16_t>(mod16_or_zero(h.rng.rand(), 60) - 30);
            s.vy = static_cast<int16_t>(mod16_or_zero(h.rng.rand(), 60) - 30);
            sr.entry_time.set(now);
        }
        // Ship byte +0xcd = 0xff unless its design type is 7 (M5) [OPEN].
    }
    // seg8:0x4d94(&ship[player].+0x88, &ship[0].+0x88) at seg9:0x64a7, after the ship loop:
    // the two dwords swap, so the player's entry time is ship 0's (now + 0) and the gate test
    // seg12:0x1f7a compares that (s4-draw.md 4) (M3 s4 DRAW) [BYTES seg8:0x4da1 seg8:0x4dbe
    // seg8:0x4dce seg9:0x6498 seg9:0x649e seg9:0x64a4 seg9:0x64a7].
    {
        ShipRecord& s0 = w.ships[0];
        const std::uint32_t t = me.entry_time.get();
        me.entry_time.set(s0.entry_time.get());
        s0.entry_time.set(t);
    }
    // seg3:0x45a(2) and seg11:0x3cc2(player, 0) (the HUD, whose seg11:0xafe seeds rand) follow
    // [BYTES seg9:0x64ae seg9:0x64ba]: hud::wave_start() runs seg3:0x45a(2) (M3 s3 fixer).
    w.info_mode = 2;
    // DGROUP:0x9648 = 0, the wave's crime count (relations.h ContactWords, its one home) [BYTES
    // seg9:0x64c8] (M5 s3 integrate).
    contact_words().crimes_wave = 0;
    // The player's +0x5d / +0x5e / +0xd0 / +0xd2 reset while DGROUP:0x91f8 <= 1, the first two
    // waves (structs.md +0x5d, +0x5e; C071) [BYTES seg9:0x64ce seg9:0x64d3 seg9:0x64e3 seg9:0x64f9
    // seg9:0x64fd].
    if (w.wave < 2) {
        me.allies = 2;
        me.enemies = 2;
        me.captured = 0;
        me.destroyed = 0;
    }
    if (w.kind == 7) w.gate[0].speed = 0;
    // The player's captured and destroyed counts at the wave start, for the debriefing's string
    // 3012 (s1-end.md claim 58) [BYTES seg9:0x6514 seg9:0x6518 seg9:0x651b seg9:0x651f].
    w.captured_at_start = me.captured;
    w.destroyed_at_start = me.destroyed;
    w.seconds = 0;  // [BYTES seg9:0x6524]
    w.pilot.called_in = 0;  // DGROUP:0x964c [BYTES seg9:0x6527] (M5 s3 integrate)
    // DGROUP:0x9350 ... 0x935e, the copy of T(t, tp) the debriefing's relations paragraph reads
    // (briefing/debriefing.h snapshot_relations) [BYTES seg9:0x654c-0x6583] (M5 s4 integrate,
    // HALL binding 5).
    briefing::snapshot_relations(w);
    say(h, "world: wave start seg9:0x60bc wave " + std::to_string(w.wave) + ", player at (" +
               std::to_string(p.rec(kPoolShips, w.player).x) + ", " +
               std::to_string(p.rec(kPoolShips, w.player).y) + ") heading " +
               std::to_string(p.rec(kPoolShips, w.player).frame));
}

std::string describe_counts(const World& w) {
    std::string s = "pools";
    for (int q = 0; q < kStartupPools; ++q)
        s += " " + std::to_string(q) + ":" + std::to_string(w.pools.allocated(q)) + "/" +
             std::to_string(w.pools.in_use(q));
    char buf[160];
    std::snprintf(buf, sizeof buf,
                  "; kind %d, categories %d %d %d %d %d, gates %d, pool-2 units %d, opponents %d, "
                  "budget %d, 0x992 %d",
                  w.kind, w.categories[0], w.categories[1], w.categories[2], w.categories[3], w.categories[4], w.gates,
                  w.pool2_units, w.opponents, w.budget, w.budget_spent);
    return s + buf;
}

}  // namespace is::world
