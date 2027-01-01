// Who flies against the player in a race and in a duel (src/world/roster_build.h race_score, duel_score, pick_design;
// docs/re/races.md "Which ships race", "The duel's opponents"): the score of a design for each speed and each strength
// that the boxes offer, against numbers worked from the listing with the marks of the game's own designs, and the
// choice among the game's designs, which skips without its files. The recorded duels and races are
// test_world_duel_chain.cpp's and test_world_race_chain.cpp's. Portable.
#include <cstdint>
#include <string>
#include <vector>

#include "base/arith16.h"
#include "doctest.h"
#include "formats/ships.h"
#include "roster_fakes.h"
#include "shell/rng.h"
#include "world/design_marks.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/world.h"

using namespace is::world;
using is::test::FakeHost;
using is::test::load_master;

namespace {

// Acceleration, top speed and toughness of five designs of the game (test_world_design_marks.cpp).
constexpr DesignMarks kTransformer{11, 2829, 24}, kEagle{9, 1791, 10}, kViper{14, 4504, 24}, kSkyTalon{14, 3967, 24}, kBlueShark{12, 3375, 24};

using Score = std::int16_t (*)(const DesignMarks&, DesignMarks, int, bool, is::shell::Rng&);

// The score without its draw, which is taken modulo `modulus`; 0 for no draw.
int score_without_draw(Score score, const DesignMarks& design, const DesignMarks& player, int box, int modulus, bool own = false) {
    is::shell::Rng rng;
    rng.srand(0x1a21);
    is::shell::Rng same = rng;
    const int s = score(design, player, box, own, rng);
    const int draw = modulus != 0 ? same.rand() % modulus : 0;
    CHECK(rng.state() == same.state());
    return s - draw;
}

}  // namespace

TEST_CASE("opponents: a race's scores for each speed [BYTES seg14:0x2793-0x2892 seg14:0x2bdc-0x2bec]") {
    const auto race = [](const DesignMarks& design, const DesignMarks& player, int speed, int modulus, bool own = false) {
        return score_without_draw(race_score, design, player, speed, modulus, own);
    };
    CHECK(race(kTransformer, kEagle, 0, 100) == 138);  // "Fastest": 110 + 28
    CHECK(race(kViper, kEagle, 0, 100) == 185);        // 140 + 45
    // "Faster": 13 and 3536 against 14 and 3967: 500 - 38, 400 - 48.
    CHECK(race(kSkyTalon, kTransformer, 1, 150) == 814);
    // "Similar": 500 - 45, 400 - 77.
    CHECK(race(kBlueShark, kTransformer, 2, 150) == 778);
    CHECK(race(kTransformer, kTransformer, 2, 150) == 900);
    CHECK(race(kTransformer, kTransformer, 3, 0, true) == 900);  // "Same Ships", without a draw
    CHECK(race(kTransformer, kTransformer, 3, 0, false) == 0);   // another design with the same marks
    // "Slower": 8 and 2121 against 9 and 1791: 500 - 62, 400 - 62.
    CHECK(race(kEagle, kTransformer, 4, 150) == 776);
    CHECK(race(kEagle, kTransformer, 5, 100) == 893);  // "Slowest": 910 - 17
    for (const int speed : {-1, 6}) CHECK(race(kViper, kTransformer, speed, 0) == 0);
    // A race takes an acceleration below 1 as it is, and one of 0 on the player's side leaves the full 500.
    CHECK(race(DesignMarks{-3, 200, 1}, kEagle, 0, 100) == -28);
    CHECK(race(kTransformer, DesignMarks{0, 2829, 1}, 2, 150) == 900);
}

TEST_CASE("opponents: a duel's scores for each strength [BYTES seg14:0x2ad6-0x2c5a]") {
    const auto duel = [](const DesignMarks& design, const DesignMarks& player, int strength, int modulus, bool own = false) {
        return score_without_draw(duel_score, design, player, strength, modulus, own);
    };
    CHECK(duel(kTransformer, kEagle, 0, 230) == 378);  // "Toughest": 10·(24 + 11) + 28
    CHECK(duel(kEagle, kTransformer, 0, 230) == 207);
    // "Tougher": 16, 4243 and 36 against 14, 3967 and 24: 300 - 37, 200 - 13, 700 - 233.
    CHECK(duel(kSkyTalon, kTransformer, 1, 150) == 917);
    // "Similar": 300 - 27, 200 - 38, 700; 300, 200 - 27, 700.
    CHECK(duel(kBlueShark, kTransformer, 2, 150) == 1135);
    CHECK(duel(kViper, kSkyTalon, 2, 150) == 1173);
    CHECK(duel(kEagle, kEagle, 2, 150) == 1200);
    CHECK(duel(kEagle, kEagle, 3, 0, true) == 900);
    CHECK(duel(kEagle, kEagle, 3, 0, false) == 0);
    // "Weaker": 7, 1886 and 16 against 9, 1791 and 10: 300 - 85, 200 - 10, 700 - 262.
    CHECK(duel(kEagle, kTransformer, 4, 150) == 843);
    CHECK(duel(kEagle, kTransformer, 5, 200) == 793);  // "Weakest": 10·(100 - 10 - 9) - 17
    for (const int strength : {-1, 6}) CHECK(duel(kViper, kTransformer, strength, 0) == 0);
    // A duel takes 1 for an acceleration below it; "Weaker" makes a mark of 1 a 0, which leaves the term's full value.
    CHECK(duel(DesignMarks{-3, 200, 1}, kEagle, 0, 230) == 22);
    CHECK(duel(kEagle, DesignMarks{1, 2829, 1}, 4, 150) == 300 + 190 + 700);
}

namespace {

// A wave of `kind` with the player's ship, a SKY TALON of team 0, as its roster's first record.
struct Wave {
    World w;
    FakeHost h;
    bool ready = false;
    int own = -1;  // the design's index

    explicit Wave(std::int16_t kind) {
        if (!load_master(h)) {
            MESSAGE("skipped: IS_ORIGINAL_DIR not available");
            return;
        }
        ready = true;
        for (std::size_t v = 0; v < h.shp.records.size(); ++v)
            if (h.shp.records[v].name == "SKY TALON") own = static_cast<int>(v);
        w.kind = kind;
        w.player = 0;
        w.player_game = 1;
        w.plus = 1;  // every body is accepted
        w.budget = 1000;
        w.roster.assign(1, RosterRecord{});
        w.roster[0].shp = static_cast<std::int16_t>(own);
        roster_words(w) = RosterWords{};
    }
    // The designs that are weighed: named ones of any team but the Enforcers'.
    int weighed() const {
        int n = 0;
        for (const is::fmt::ShipRecord& r : h.shp.records) n += !r.name.empty() && r.team != 7 ? 1 : 0;
        return n;
    }
    // The draws of one pick.
    int draws(int kind, int slot, int* picked = nullptr) {
        is::shell::Rng before = h.r;
        const int v = pick_design(w, h, kind, slot);
        if (picked != nullptr) *picked = v;
        for (int n = 0; n < 400; ++n) {
            if (before.state() == h.r.state()) return n;
            (void)before.rand();
        }
        return -1;
    }
};

}  // namespace

TEST_CASE("opponents: every design but the Enforcers' is weighed, the player's team too [BYTES seg14:0x25ec-0x2614 seg14:0x2894-0x28b6]") {
    for (const std::int16_t kind : {std::int16_t{6}, std::int16_t{7}}) {
        CAPTURE(kind);
        Wave t(kind);
        if (!t.ready) return;
        CHECK(t.weighed() == 112);
        // "Same Ships" flies the player's own design, of his own team, and draws nothing but the routine's first number.
        t.w.race.opponent = 3;
        int picked = -1;
        CHECK(t.draws(4, 1, &picked) == 1);
        CHECK(picked == t.own);
        CHECK(t.w.new_ship_score == 900);
        // Every other box draws one number for each design.
        for (const std::int16_t box : {std::int16_t{0}, std::int16_t{1}, std::int16_t{2}, std::int16_t{4}, std::int16_t{5}}) {
            CAPTURE(box);
            t.w.race.opponent = box;
            CHECK(t.draws(4, 1) == 1 + 112);
        }
        // A box without a selection gives every design 0, and the first is taken.
        t.w.race.opponent = -1;
        CHECK(t.draws(4, 1, &picked) == 1);
        CHECK(t.h.shp.records.at(static_cast<std::size_t>(picked)).team != 7);
        CHECK(t.w.new_ship_score == 0);
    }
}

TEST_CASE("opponents: a race weighs its competitors alone, a duel every new ship [BYTES seg14:0x260e-0x2612 seg14:0x2894-0x28b6]") {
    Wave race(6), duel(7);
    if (!race.ready) return;
    race.w.race.opponent = duel.w.race.opponent = 3;
    // A teammate (kind 1) is scored by the ordinary rules in a race and by the duel's in a duel.
    (void)race.draws(1, 1);
    CHECK(race.w.new_ship_score != 900);
    (void)duel.draws(1, 1);
    CHECK(duel.w.new_ship_score == 900);
    // The player's slot is the INI's MainShip in both.
    int picked = -1;
    (void)duel.draws(0, 0, &picked);
    CHECK(duel.h.shp.records.at(static_cast<std::size_t>(picked)).name == "TRANSFORMER");
}

TEST_CASE("opponents: with the budget spent a design below 1000 gives way to a known ship [BYTES seg14:0x3195-0x31bb]") {
    Wave t(7);
    if (!t.ready) return;
    t.w.budget_spent = 971;  // 971 + 30 is above the 1000
    t.w.race.opponent = 3;
    (void)t.draws(4, 1);
    CHECK(t.w.new_ship_score == -1);
    t.w.race.opponent = 2;  // "Similar" finds the player's own design, 1200 at least
    (void)t.draws(4, 1);
    CHECK(t.w.new_ship_score >= 1200);
    t.w.budget_spent = 970;
    t.w.race.opponent = 3;
    (void)t.draws(4, 1);
    CHECK(t.w.new_ship_score == 900);
}

TEST_CASE("opponents: a race takes no known ship, a duel the one that asked for it first [BYTES seg14:0x3283-0x32a7 seg14:0x35e7-0x3607]") {
    Wave race(6), duel(7);
    if (!race.ready) return;
    for (Wave* t : {&race, &duel}) {
        t->w.wave = 5;
        t->w.roster.resize(3);
        for (std::size_t r : {1u, 2u}) {
            t->w.roster[r].shp = static_cast<std::int16_t>(t->own);  // the player's team, which the ordinary rules leave out
            t->w.roster[r].systems[0] = 100;
        }
        t->w.duel_challenger = 2;
    }
    const auto known = [](Wave& t, int slot) { return pick_known(t.w, t.h, 4, slot); };
    CHECK(known(race, 1) == 0);
    CHECK(race.w.known_ship_score == -10000);
    CHECK(known(duel, 1) == 2);
    CHECK(duel.w.known_ship_score == 30000);
    CHECK(known(duel, 2) == kNoKnownShip);  // the first opponent alone is the one that asked
    duel.w.roster[2].systems[0] = 0;        // destroyed since
    CHECK(known(duel, 1) == kNoKnownShip);
}
