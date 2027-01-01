// The wave set-up's generator seg9:0x3202 and its difficulty inputs seg6:0x11ec and seg9:0x484c
// (setup.h, docs/re/world.md "Wave set-up"). Portable.
#include "base/arith16.h"
#include "base/guard.h"
#include "base/text.h"
#include "nav/dir_offsets.h"
#include "world/hazard_classes.h"
#include "world/places.h"
#include "world/race.h"
#include "world/relations.h"
#include "world/roster.h"
#include "world/setup_generate.h"
#include "world/setup_internal.h"

namespace is::world {

// The hazard class table's row c (hazard_classes.h), a zero row outside 0 ... 12.
const HazardClass& hazard_class(const World& w, int c) { return hazard_class_row(w.classes, c); }

namespace {

LogOnce g_once_category_stuck;  // seg9:0x3f74: no category can be accepted
LogOnce g_once_category_idle;   // seg9:0x4079: no accepted category changes S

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

void read_budget(World& w) {
    // seg6:0x11ec [BYTES seg6:0x1204-0x1256]
    switch (w.complex) {
        // clang-format off
    case 0: w.budget = 130; w.complex_class = 0; break;
    case 1: w.budget = 220; w.complex_class = 0; break;
    case 2: w.budget = 310; w.complex_class = 1; break;
    case 3: w.budget = 420; w.complex_class = 2; break;
    case 4: w.budget = 2000; w.complex_class = 2; break;
    // clang-format on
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
    static constexpr std::uint32_t kThreshold[12] = {26000, 40000, 55000, 70000, 90000, 120000,
                                                     150000, 200000, 280000, 400000, 550000, 700000};
    w.score_level = 0;
    const std::int32_t score = static_cast<std::int32_t>(w.rating);
    for (int k = 0; k < 12; ++k)
        if (static_cast<std::int32_t>(kThreshold[k]) < score) w.score_level = static_cast<int16_t>(k + 1);
}

// ---------------------------------------------------------------- the generator seg9:0x3202

namespace {

// The class of the guns on the race's course, byte DGROUP:0x9f39 + DGROUP:0x94a8 + 2·DGROUP:0x9322: the two bytes a
// course has are those of difficulty 1 and 2. For another difficulty, which no box and no draw gives a course with
// guns, the original reads on in its tables; here it is class 0, which no pick looks at [DESIGN ADR 0016 decision 2]
// [BYTES seg9:0x420d-0x421b].
int16_t course_gun_class(const World& w) {
    const auto& classes = race_course(w.race.course).gun_class;
    const int k = w.race.difficulty - 1;
    if (k >= 0 && k < static_cast<int>(classes.size())) return classes[static_cast<std::size_t>(k)];
    base::guard_todo_site("a race's gun class for a difficulty outside 1 and 2 reads 0", "seg9:0x4217");
    return 0;
}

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
    // 1000 more for the course's own class, which no other term outweighs, so both picks take it [BYTES
    // seg9:0x4206-0x4221].
    if (w.kind == kRaceWave && course_gun_class(w) == c) v = add16(v, 1000);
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
    if (w.kind == kRaceWave) {  // the race's counts [BYTES seg9:0x42fc-0x430c]
        w.block_counts = {w.race.flags, w.race.walls};
    } else if (5 < w.categories[2]) {  // [BYTES seg9:0x4311-0x432c]
        const int16_t r = add16(mod16_or_zero(rng.rand(), w.categories[2]), 1);
        w.block_counts = {r, sub16(w.categories[2], r)};
    } else {
        w.block_counts = {w.categories[2], 0};
    }
    for (std::size_t j = 0; j < 2; ++j) {
        if (w.kind == kRaceWave) {  // dword DGROUP:0x4ee8 = 0x00040003, no draw [BYTES seg9:0x43db-0x43e4]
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

namespace {

// The generator's working state: the locals of seg9:0x3202 that its steps share.
struct WaveDraft {
    // The weights of the five categories, a local table [BYTES seg9:0x3214].
    int16_t weight[5] = {1, 1, 3, 5, 5};
    int16_t target = 0;       // the weighted sum the category draws run up to
    int16_t stored_race = 0;  // 1 when a revisited directory's record holds a race course
};

// The share of the budget already spent, DGROUP:0x992: what is left of the last wave's, the
// player's engine, the warrant and the hazards of a revisited directory.
void carry_budget_spent(World& w, const ShipRecord& me, const WaveDraft& s) {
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
        DirView d = directory_view(w);
        for (int k = 0; k < 4; ++k) w.budget_spent = add16(w.budget_spent, mul16(d.s8(nav::kDirCategories + k), s.weight[k]));
        for (int k = 0; k < 2; ++k) {  // [BYTES seg9:0x32db-0x331c]
            const HazardClass& hc = hazard_class_row(w.classes, d.s8(nav::kDirGunClass + k));
            w.budget_spent = add16(w.budget_spent, mul16(static_cast<int16_t>(hc.level + 3), d.s8(nav::kDirGunCount + k)));
        }
    }
}

// Two thirds of the budget, what the avengers' three blocks may spend up to [BYTES
// seg9:0x331e-0x3327 seg9:0x342e-0x3437 seg9:0x3463-0x346c].
int16_t avenger_budget(const World& w) { return idiv16(mul16(w.budget, 2), 3); }

// One more entry of the avenger list DGROUP:0x4f1c, with what it costs the budget. A run of the
// generator makes at most five of the list's eight [BYTES seg9:0x3400-0x340e seg9:0x3568-0x3576
// seg9:0x35fc-0x360d seg9:0x3639-0x364a].
void list_avenger(World& w, int16_t entry, int16_t cost) {
    if (w.avenger_count >= 0 && w.avenger_count < static_cast<int16_t>(w.avengers.size())) {
        w.avengers[static_cast<std::size_t>(w.avenger_count)] = entry;
    } else {  // the store is dropped [DESIGN ADR 0016 decision 2]
        static LogOnce once;
        guard_todo(once, "an avenger past the list's eight entries", "seg9:0x3404");
    }
    w.avenger_count = add16(w.avenger_count, 1);
    w.budget_spent = add16(w.budget_spent, cost);
}

// The team of roster record r, byte +0x64. A number past the roster's records reads a zeroed
// record [DESIGN ADR 0016 decision 2] [BYTES seg9:0x3339-0x3342 seg9:0x34f5-0x3508].
int16_t roster_team(World& w, int r, const char* address) {
    if (const RosterRecord* const record = roster_at(w, r)) return record->team;
    base::guard_todo_site("the generator reads a zeroed record for a number past the roster", address);
    return 0;
}

// How many of the team's three places in the killers' table DGROUP:0x4eec name the player. None
// count for the player's own team, nor for a team that is in the avenger list, as -team, already
// [BYTES seg9:0x3339-0x338d].
int16_t team_grudges(World& w, int16_t team) {
    int16_t named = 0;
    for (int k = 0; k < 3; ++k)
        if (roster_team(w, w.player_roster, "seg9:0x3342") != team &&
            w.killers[static_cast<std::size_t>(3 * team + k)] == w.player_roster)
            named = add16(named, 1);
    for (std::size_t a = 0; a < w.avengers.size() && static_cast<int>(a) < w.avenger_count; ++a)
        if (add16(w.avengers[a], team) == 0) named = 0;
    return named;
}

// One pass of the first roster block: the team that lost the most members to the player may send
// an avenger, more surely the more it lost and the longer ago. Of two teams that lost as many, one
// draw decides [BYTES seg9:0x3413-0x344b seg9:0x338f-0x3410].
void draw_team_avenger(World& w, shell::Rng& rng) {
    if (w.roster.empty()) return;  // the far pointer DGROUP:0x6e24 is 0
    if (avenger_budget(w) <= add16(mul16(w.avenger_count, 100), w.budget_spent)) return;
    int16_t most = 0;   // [bp - 0x2c]
    int16_t team = -1;  // [bp - 0x2e]
    for (int16_t t = 0; t < 8; ++t) {
        const int16_t named = team_grudges(w, t);
        if (named < most || named == 0) continue;
        if (named == most && (rng.rand() & 1) == 0) continue;
        most = named;
        team = t;
    }
    if (most <= 0) return;
    const int16_t r = mod16_or_zero(rng.rand(), 100);
    // The wave of the kill is the team's first place's, whichever place names the player, and an
    // empty place keeps the wave of its last kill, from an earlier game too [BYTES seg9:0x33dc-0x33e0].
    const int16_t killed_in = contact_words(w).killer_waves[static_cast<std::size_t>(3 * team)];
    const int16_t waves = sub16(sub16(w.wave, killed_in), mul16(w.avenger_count, 3));
    const int16_t chance = add16(add16(mul16(waves, 10), mul16(most, 35)), 25);
    if (r < chance) list_avenger(w, sub16(0, team), 30);
}

// The second roster block: the ship of another team that remembers the player's attacks most
// strongly may come as an avenger. A dead ship forgets the player here, whether or not the wave
// draws. Neither the first nor the last record of the roster is looked at, as in the original
// [BYTES seg9:0x344e-0x3576].
void draw_ship_avenger(World& w, shell::Rng& rng) {
    if (w.roster.empty()) return;  // the far pointer DGROUP:0x6e24 is 0
    if (avenger_budget(w) <= add16(mul16(w.avenger_count, 75), w.budget_spent)) return;
    int16_t strongest = 0;  // [bp - 0x2c]
    int16_t ship = -1;      // [bp - 0x2e]
    for (int r = 1; r < roster_last(w); ++r) {
        RosterRecord& record = w.roster[static_cast<std::size_t>(r)];
        for (std::size_t a = 0; a < record.revenge.size(); ++a) {
            if (s8(record.remembered[a]) != w.player_roster) continue;
            if (5 < s8(record.memory_kind[a])) continue;
            if (record.revenge[a] <= 4) continue;
            // The player's ship slot DGROUP:0x9646 stands where a roster number belongs, a fault of
            // the original [BYTES seg9:0x34f5].
            if (record.team == roster_team(w, w.player, "seg9:0x3502")) continue;
            if (record.systems[0] <= 0) {  // [BYTES seg9:0x350e-0x3530]
                record.remembered[a] = 0xff;
                record.revenge[a] = -1;
            } else if (strongest < record.revenge[a]) {
                strongest = record.revenge[a];
                ship = static_cast<int16_t>(r);
            }
        }
    }
    if (strongest == 0) return;
    if (mod16_or_zero(rng.rand(), 100) < add16(strongest, 40)) list_avenger(w, ship, 30);
}

// The third block: up to two Pirates (entry -100) after a player with resources above 400 [BYTES
// seg9:0x357b-0x364a].
void draw_pirate_avengers(World& w, shell::Rng& rng, const ShipRecord& me) {
    const int16_t v = me.resources;
    if (v <= 400 || sub16(idiv16(mul16(w.budget, 3), 5), mul16(w.avenger_count, 50)) <= w.budget_spent) return;
    int16_t c = lo16(idiv16(v, 25) - idiv16(me.engine_health, 5) + (w.score_level + 10) * 2 - idiv16(w.budget_spent, 5) -
                     w.avenger_count * 35 + w.complex_class * 3);
    if (75 < c) c = 75;
    if (mod16_or_zero(rng.rand(), 100) < c) list_avenger(w, -100, 25);
    if (mod16_or_zero(rng.rand(), 250) < c &&
        w.budget_spent < sub16(idiv16(mul16(w.budget, 3), 5), mul16(w.avenger_count, 45)))
        list_avenger(w, -100, 30);
}

// The avenger list DGROUP:0x4f1c, as far as the budget has room: -team for any ship of the team, a
// roster number for one ship, -100 for a Pirate. The roster builder gives a ship that answers an
// entry 2000 points (roster_build.cpp; docs/re/ships.md "The generator's counts") [BYTES
// seg9:0x331e-0x364e].
void draw_avengers(World& w, shell::Rng& rng, const ShipRecord& me) {
    if (avenger_budget(w) <= w.budget_spent) return;
    for (int pass = 0; pass < 2; ++pass) draw_team_avenger(w, rng);
    draw_ship_avenger(w, rng);
    draw_pirate_avengers(w, rng, me);
}

// The wave kind DGROUP:0x9320 and the target at score level 0 and in the first five waves [BYTES
// seg9:0x3611-0x37e5].
void draw_opening_wave(World& w, shell::Rng& rng, WaveDraft& s) {
    auto& teaching_waves = w.teaching_waves;  // [0] 0x986, [2] 0x98a, [3] 0x98c, [4] 0x98e, [5] 0x990
    w.kind = -1;
    if (w.score_level == 0 && w.added != 0) {
        if (w.wave == 0) {
            w.kind = 0;
            teaching_waves[0] = 0;
            s.target = add16(mod16_or_zero(rng.rand(), 20), 30);
            w.teammates = 0;
            w.opponents = 0;
        } else if (teaching_waves[2] != 0 && mod16_or_zero(rng.rand(), 2) == 1) {
            w.kind = 2;
            teaching_waves[2] = 0;
            const int r = rng.rand();
            s.target = add16(mod16_or_zero(r, 20), 20);
            w.opponents = 1;
        } else if (teaching_waves[4] != 0 && mod16_or_zero(rng.rand(), 2) == 1) {
            w.kind = 4;
            teaching_waves[4] = 0;
            s.target = add16(mod16_or_zero(rng.rand(), 20), 50);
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
                    s.target = add16(mod16_or_zero(r, 40), 40);
                    w.opponents = 1;
                } else {
                    w.score_level = 1;
                }
            } else {
                w.kind = 2;
                teaching_waves[2] = 0;
                s.target = add16(mod16_or_zero(rng.rand(), 15), 25);
                w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 1);
            }
            if (two) {
                w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 1);
                s.target = add16(mod16_or_zero(rng.rand(), mul16(sub16(3, w.opponents), 10)), 20);
            }
        }
    }
    if (w.wave < 5 && w.kind == -1) {  // [BYTES seg9:0x37bc-0x37e5]
        w.kind = 5;
        teaching_waves[5] = sub16(teaching_waves[5], 1);
        s.target = add16(mod16_or_zero(rng.rand(), 15), 30);
        w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 1);
    }
}

// The opponents, the kind and the target at a score level, then what `Complex` and the budget make
// of them [BYTES seg9:0x3821-0x3972].
void draw_level_wave(World& w, shell::Rng& rng, WaveDraft& s) {
    if (w.added == 0 && w.kind != kRaceWave) w.kind = -1;
    if (w.score_level != 0 && w.added != 0) {  // [BYTES seg9:0x3821-0x3947]
        w.teammates = 1;
        const int16_t c = mod16_or_zero(rng.rand(), 5);
        if (c == 0) {
            w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 1) + 2);
            s.target = lo16(mod16_or_zero(rng.rand(), mul16(sub16(8, w.opponents), 5)) + w.score_level * 2 + 5);
        } else if (c == 1) {
            w.opponents = mod16_or_zero(rng.rand(), 3);
            s.target = lo16(mod16_or_zero(rng.rand(), mul16(sub16(6, w.opponents), 5)) + w.score_level * 4 + 9);
            if (s.target < 36) {
                w.score_level = sub16(w.score_level, 1);
            } else {
                w.score_level = sub16(w.score_level, 2);
                if (w.score_level < 1) w.score_level = 1;
            }
        } else if (c == 2) {
            w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 2);
            s.target = add16(mod16_or_zero(rng.rand(), mul16(sub16(7, w.opponents), 5)), 5);
            if ((rng.rand() & 1) == 0)
                w.score_level = sub16(w.score_level, 1);
            else
                w.teammates = 2;
        } else if (c == 3) {
            s.target = add16(mod16_or_zero(rng.rand(), 25), 10);
            w.opponents = 2;
            w.score_level = add16(w.score_level, 6);
        } else {
            w.opponents = static_cast<int16_t>(mod16_or_zero(rng.rand(), 2) + 2);
            s.target = lo16(mod16_or_zero(rng.rand(), 18 - w.opponents * 4) + (w.score_level + 4) * 3);
            w.score_level = add16(w.score_level, 1);
        }
        if (w.violence_class < 2 && mod16_or_zero(rng.rand(), 6) < 4) w.teammates = sub16(w.teammates, 1);
        w.kind = static_cast<int16_t>(mod16_or_zero(rng.rand(), 8) - 2);
        if (w.kind == 4) {
            s.target = add16(s.target, idiv16(s.target, 2));
            if (2 < w.opponents) w.opponents = sub16(w.opponents, 1);
        }
    }
    if (2 < w.complex) s.target = idiv16(mul16(s.target, w.complex), 2);  // [BYTES seg9:0x3947-0x395a]
    if (sub16(idiv16(shl16(w.budget, 2), 5), 20) < w.budget_spent) w.kind = 0;  // [BYTES seg9:0x395d-0x3972]
}

// The race chance: true when the wave becomes a race [BYTES seg9:0x3978-0x3cc0, with draw_race].
bool draw_race_chance(World& w, shell::Rng& rng, const ShipRecord& me, WaveDraft& s) {
    const bool path_form = w.handover.directory.size() > 1 && w.handover.directory[1] == ':';
    s.stored_race = (w.added == 0 && directory_view(w).s8(nav::kDirGates) < 0 && path_form) ? 1 : 0;
    // seg16:0x5f0e(DGROUP:0x6990, DGROUP:0x8f7a): the selected directory ends with the program's
    // directory [BYTES seg9:0x3a05 seg9:0x3a09 seg9:0x3a0c].
    auto own_dir = [&] { return !w.program_path.empty() && ends_with(w.handover.directory, w.program_path); };
    const bool a = w.added != 0 &&
                   (own_dir() || (4 < sub16(w.wave, w.race.last_wave) && path_form)) && w.directory_icons < 25;
    bool race_now = false;
    if (a || s.stored_race != 0) {
        if (own_dir()) {
            race_now = true;
        } else {
            const int16_t r = mod16_or_zero(rng.rand(), 100);
            race_now = (r < lo16((w.wave - w.race.last_wave - 3) * 2 + w.score_level / 2) && 50 < me.engine_health && 50 < me.thruster_health) ||
                       s.stored_race != 0;
        }
    }
    return race_now;
}

// The opponent of a drawn race, DGROUP:0x94aa [BYTES seg9:0x3b15-0x3bb7 seg9:0x3c17-0x3cb7].
int16_t race_opponent(shell::Rng& rng, int16_t races_won, int16_t level, int16_t complex_class) {
    if (races_won == 0) return level < 5 && complex_class < 2 ? 5 : 4;
    if (races_won < 3) {
        // The original draws once more here in the second race and may store 5, but every path from here on
        // stores another opponent: a fault of the original, of which only the draw is left [BYTES
        // seg9:0x3b3d-0x3b64].
        if (complex_class < 2 && races_won == 1) (void)rng.rand();
        if (level < 9 && complex_class == 0) return 4;
        if (level < 7 && complex_class == 1) return 4;
        if (rng.rand() % 5 == 1) return 4;
        if (level > 7 && complex_class == 2 && rng.rand() % 6 < 2) return 1;
        return rng.rand() % 6 >= 3 ? 3 : 2;
    }
    if (races_won == 3) {
        if (complex_class == 2 && level > 7 && (rng.rand() & 1) == 0) return 1;
        if (complex_class < 2 && rng.rand() % 6 < 2 && level < 5) return 4;  // drawn at every level
        return rng.rand() % 6 >= 3 ? 2 : 3;
    }
    if (races_won <= 6 && complex_class != 2) return 1;
    return rng.rand() % 6 >= 3 ? 1 : 0;
}

// Its difficulty, DGROUP:0x94a8 [BYTES seg9:0x3bbd-0x3c0e seg9:0x3cba].
int16_t race_difficulty(shell::Rng& rng, int16_t races_won, int16_t level, int16_t racers, int16_t opponent) {
    if (races_won <= 1) return 0;
    if (rng.rand() % 6 >= 3 || opponent == 0) return 0;
    if (racers >= 3 || level <= 6 || races_won <= 3) return 1;
    return rng.rand() % 6 < 4 ? 2 : 1;
}

// A race's course, racers and laps, its opponent and the difficulty.
void draw_race(World& w, shell::Rng& rng, const WaveDraft& s) {
    int16_t course = 0;
    if (s.stored_race == 0) {
        course = mod16_or_zero(rng.rand(), 3);
    } else {
        course = static_cast<int16_t>(-(directory_view(w).s8(nav::kDirGates) + 1));
        directory_view(w).at(nav::kDirGates) = 1;
    }
    w.kind = 6;
    const int16_t racers = static_cast<int16_t>(mod16_or_zero(rng.rand(), 3) + 1);
    w.race.laps = static_cast<int16_t>(((rng.rand() & 1) + 1) * 5);
    if (w.race.laps == 10 && mod16_or_zero(rng.rand(), 5) == 3) w.race.laps = 1;
    w.race.started = 0;  // byte DGROUP:0x9eb4 = 0 [BYTES seg9:0x3b03]
    w.handover.race = static_cast<int16_t>(course * 4 + racers + 1);
    const RaceDraw drawn = draw_race_opponent(rng, w.race.won, w.score_level, w.complex_class, racers);
    w.race.opponent = drawn.opponent;
    w.race.difficulty = drawn.difficulty;
}

// The opponents by the violence score and the free icons, the target by `Detail`, and what the
// Demon's Gate, a Patrol officer, wave 1, a race and a duel set [BYTES seg9:0x3cc0-0x3e10].
void settle_opponents(World& w, WaveDraft& s) {
    int16_t free_icons = 0;
    for (int k = 0; k < kIconRecords && k < w.pools.records(kPoolIcons); ++k)
        if (pool_object(w, kPoolIcons, k).state == 0) ++free_icons;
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
    s.target = idiv16(mul16(mul16(add16(w.detail, 3), s.target), 20), 100);
    if (w.handover.demons_gate != 0 || w.kind == kDuelWave) {
        s.target = 0;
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
        s.target = 0;
        const int16_t v = sub16(w.handover.race, 1);
        w.opponents = imod16(v, 4);
        w.race.course = idiv16(v, 4);
        w.race.started = 0;  // byte DGROUP:0x9eb4 = 0 [BYTES seg9:0x3dee]
        w.teammates = 0;
    }
    if (w.handover.duel != 0) {  // [BYTES seg9:0x3e00-0x3e10]
        w.kind = 7;
        w.opponents = imod16(sub16(w.handover.duel, 1), 4);
        w.teammates = 0;
        w.gate[0].width = 1200;
        w.gate[0].min_width = 80;
    }
}

// The pool-4 count DGROUP:0x940e [BYTES seg9:0x3e26-0x3ea2].
void draw_fuel_tank_count(World& w, shell::Rng& rng) {
    int16_t p4 = mod16_or_zero(rng.rand(), mul16(add16(w.opponents, 1), 4));
    if (p4 < 3) p4 = 3;
    if (w.kind == 4) p4 = add16(p4, add16(mod16_or_zero(rng.rand(), 15), 9));
    if (mod16_or_zero(rng.rand(), 25) == 4 && 1 < w.detail) p4 = 17;
    if (w.handover.demons_gate == 0) {
        if (w.kind == kRaceWave) p4 = placed_course(w).tanks;
    } else {
        p4 = 1;
    }
    w.pools.set_in_use(kPool4, p4);
    w.pools.set_allocated(kPool4, p4);  // DGROUP:0x92f4
    w.pool4 = p4;
}

// A revisited directory copies its counts [BYTES seg9:0x3214 seg9:0x3efa].
void restore_directory_counts(World& w) {
    DirView d = directory_view(w);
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
}

// The category draw loop [BYTES seg9:0x3efa-0x4079], then the thin categories
// [BYTES seg9:0x407d-0x40cd] (world.md "Difficulty inputs", Categories "Draw", "Stop",
// "Thin pass"); DGROUP:0x994 stays [OPEN DGROUP:0x994].
void draw_categories(World& w, shell::Rng& rng, WaveDraft& s) {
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
                if (add16(w.score_level, 2) < s.weight[c]) ok = false;
                if (w.score_level < s.weight[c] && mod16_or_zero(rng.rand(), 5) < 3) ok = false;
                if (w.score_level == 0) ok = true;
                if ((c == 1 || c == 0) && 120 < add16(w.categories[1], w.categories[0])) ok = false;
            }
            if (!ok) {
                guard_todo(g_once_category_stuck,
                           "generator: no category accepted after 10000 draws, the draw loop ends "
                           "[DESIGN ADR 0016 decision 4]",
                           "seg9:0x3f74");
                sum = add16(s.target, 1);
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
            for (int k = 0; k < 5; ++k) sum = add16(sum, mul16(s.weight[k], w.categories[static_cast<std::size_t>(k)]));
            const int16_t limit = idiv16(mul16(w.budget, 3), 4);
            const int16_t used = add16(add16(mul16(add16(mul16(w.opponents, 2), w.avenger_count), 15), sum), w.budget_spent);
            if (limit < used) sum = add16(s.target, 1);
            idle = sum == last_sum ? idle + 1 : 0;
            last_sum = sum;
            if (idle >= kCategoryTries) {
                guard_todo(g_once_category_idle,
                           "generator: 10000 accepted category draws left S as it was, the draw loop "
                           "ends [DESIGN ADR 0016 decision 4]",
                           "seg9:0x4079");
                sum = add16(s.target, 1);
            }
        } while (sum < s.target);
        settled = true;
        for (int k = 0; k < 5; ++k) {
            int16_t& n = w.categories[static_cast<std::size_t>(k)];
            if (0 < n) {
                int16_t m = idiv16(s.target, 12);
                if (5 < m) m = 5;
                if (n < m && k != 1) {
                    s.weight[k] = 100;
                    n = 0;
                    settled = false;
                }
            }
        }
    }
}

// A race takes its course's counts, whatever the categories drew, and starts with its course not shown and an empty
// table of passages [BYTES seg9:0x40dc-0x41ae].
void take_race_counts(World& w) {
    w.categories.fill(0);
    const RaceCourse& course = placed_course(w);
    w.race.flags = course.flags;
    w.race.walls = static_cast<int16_t>(course.posts - course.flags);
    w.race.guns = (w.complex_class < 2 || w.race.difficulty < 1) ? int16_t{0} : int16_t{course.guns};
    w.categories[2] = add16(w.race.flags, w.race.walls);
    w.categories[4] = w.race.guns;
    w.race.phase = kRaceNotShown;  // [BYTES seg9:0x4137]
    w.race.make_passages();        // [BYTES seg9:0x414c-0x41aa]
}

// The record keeps the counts for a revisit [BYTES seg9:0x43f0-0x4490].
void store_directory_counts(World& w) {
    DirView d = directory_view(w);
    for (int k = 0; k < 5; ++k) d.at(nav::kDirCategories + k) = static_cast<std::uint8_t>(w.categories[static_cast<std::size_t>(k)]);
    for (int k = 0; k < 2; ++k) {
        const auto u = static_cast<std::size_t>(k);
        d.at(nav::kDirGunCount + k) = static_cast<std::uint8_t>(w.gun_counts[u]);
        d.at(nav::kDirBlockClass + k) = static_cast<std::uint8_t>(w.block_classes[u]);
        d.at(nav::kDirBlockCount + k) = static_cast<std::uint8_t>(w.block_counts[u]);
        d.at(nav::kDirGunClass + k) = static_cast<std::uint8_t>(w.hazard_class[u]);
    }
}

// The gate count [BYTES seg9:0x4496-0x44f8].
void draw_gate_count(World& w, shell::Rng& rng) {
    w.gates = 1;
    if (1 < w.wave && (rng.rand() & 1) != 0 && w.handover.demons_gate == 0 && w.kind != kRaceWave && w.kind != kDuelWave) {
        w.gates = 2;
        if (3 < w.wave && mod16_or_zero(rng.rand(), 10) == 1) {
            w.gates = 3;
            if (7 < w.wave && mod16_or_zero(rng.rand(), 5) == 1) w.gates = 4;
        }
    }
}

// The counts of a directory with none stored, and of a race: the categories, the hazard classes and
// the gates [BYTES seg9:0x3efa-0x44f8].
void draw_directory_counts(World& w, shell::Rng& rng, WaveDraft& s) {
    draw_categories(w, rng, s);
    w.gun_counts = {0, 0};
    w.block_counts = {0, 0};
    if (w.kind == kRaceWave) take_race_counts(w);
    pick_gun_classes(w, rng);    // seg9:0x41ae-0x42f0
    pick_block_classes(w, rng);  // seg9:0x42f3-0x43ed
    store_directory_counts(w);
    draw_gate_count(w, rng);
}

// The share of the budget the drawn hazards take [BYTES seg9:0x469b-0x46ed].
void spend_on_hazards(World& w, const WaveDraft& s) {
    for (int k = 0; k < 4; ++k) w.budget_spent = add16(w.budget_spent, mul16(s.weight[k], w.categories[static_cast<std::size_t>(k)]));
    for (int k = 0; k < 2; ++k) {
        const auto u = static_cast<std::size_t>(k);
        if (w.gun_counts[u] != 0) {
            const HazardClass& hc = hazard_class_row(w.classes, w.hazard_class[u]);
            w.budget_spent = add16(w.budget_spent, mul16(static_cast<int16_t>(hc.level + 3), w.gun_counts[u]));
        }
    }
}

// The pool-2 units DGROUP:0x932e [BYTES seg9:0x46f6-0x4775].
void draw_defender_units(World& w, shell::Rng& rng) {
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
    if (w.handover.demons_gate != 0 || w.kind == kRaceWave) w.pool2_units = 0;
}

// The opponents against the budget [BYTES seg9:0x4775-0x4840].
void fit_opponents_to_budget(World& w, shell::Rng& rng) {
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

}  // namespace

RaceDraw draw_race_opponent(shell::Rng& rng, int16_t races_won, int16_t level, int16_t complex_class, int16_t racers) {
    RaceDraw d;
    d.opponent = race_opponent(rng, races_won, level, complex_class);
    d.difficulty = race_difficulty(rng, races_won, level, racers, d.opponent);
    return d;
}

void generate(World& w, shell::Rng& rng) {
    WaveDraft s;
    level_from_score(w);  // seg9:0x484c
    w.place_count = 0;
    w.pilot.greed = 100;  // DGROUP:0x967e [BYTES seg9:0x3234]
    read_budget(w);  // seg6:0x11ec
    ShipRecord& me = w.ships[static_cast<std::size_t>(w.player)];

    carry_budget_spent(w, me, s);
    draw_avengers(w, rng, me);
    draw_opening_wave(w, rng, s);
    draw_level_wave(w, rng, s);
    if (draw_race_chance(w, rng, me, s)) draw_race(w, rng, s);
    settle_opponents(w, s);
    draw_fuel_tank_count(w, rng);

    w.categories.fill(0);
    if (w.kind == 3) w.categories[2] = 5;
    if (w.kind == 2) w.categories[3] = 5;
    if (w.kind == 5) w.categories[4] = 5;

    if (w.added == 0 && w.handover.race == 0)
        restore_directory_counts(w);
    else
        draw_directory_counts(w, rng, s);
    // seg6:0x72d8(5, 5), the particle blocks, draws no rand() [OPEN: the blocks]; DGROUP:0x94c4 = 0,
    // DGROUP:0x9330 = 1 [BYTES seg9:0x4683-0x4695 seg6:0x72d8-0x73d5].
    if (w.added != 0) spend_on_hazards(w, s);
    draw_defender_units(w, rng);
    if (w.kind != kRaceWave && w.kind != kDuelWave && w.handover.demons_gate == 0) fit_opponents_to_budget(w, rng);
}

}  // namespace is::world
