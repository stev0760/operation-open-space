// The wave generator's draws one by one (src/world/setup_generate.cpp): the avengers of the two
// roster blocks seg9:0x3331-0x3576 and the race chance seg9:0x3978-0x3b12, each against numbers
// worked from the listing with a generator of the test's own. Portable.
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/relations.h"
#include "world/setup.h"
#include "world/setup_generate.h"
#include "world/world.h"

using namespace is::world;

namespace {

// The numbers of a seed in order: seg5:0xdc written out (docs/re/rng.md).
struct Draws {
    std::uint32_t state = 0;
    int taken = 0;
    explicit Draws(int seed) : state(static_cast<std::uint16_t>(seed)) {}
    int next() {
        state = state * 214013u + 2531011u;
        ++taken;
        return static_cast<int>((state >> 16) & 0x7fffu);
    }
    int below(int n) { return next() % n; }
};

// A revisited directory with no hazards in wave 8 at `Complex` 4: the budget is 1000 + 800, the
// avengers may spend up to 1200 of it, and the generator draws nothing before the roster blocks
// and the fuel tanks' count seg9:0x3e26 right after them. The player's roster record is 0, of
// team 0; the records 1 and 2 are ships of other teams and record 3 is the last, which no block
// looks at.
struct RosterRig {
    World w;
    is::shell::Rng rng;
    explicit RosterRig(int seed) {
        power_on(w);
        w.warrant = -1;
        w.complex = 4;
        w.detail = 1;
        w.wave = 8;
        w.added = 0;
        w.opponents = 5;
        w.dir();
        w.killers.fill(-1);
        w.player = 0;
        w.player_roster = 0;
        ShipRecord& me = w.ship(0);
        me.engine_health = 100;
        me.resources = 0;
        w.roster.assign(4, RosterRecord{});
        for (std::size_t r = 0; r < w.roster.size(); ++r) {
            w.roster[r].team = static_cast<std::int8_t>(r);
            w.roster[r].systems[0] = 100;
            w.roster[r].remembered.fill(0xff);
        }
        rng.srand(static_cast<std::uint16_t>(seed));
    }
    void remember_player(std::size_t record, std::size_t slot, int strength, int kind = 1) {
        RosterRecord& r = w.roster[record];
        r.remembered[slot] = 0;
        r.memory_kind[slot] = static_cast<std::uint8_t>(kind);
        r.revenge[slot] = static_cast<std::int16_t>(strength);
    }
    void run() { generate(w, rng); }
    std::vector<int> avengers() const {
        std::vector<int> out;
        for (int a = 0; a < w.avenger_count; ++a) out.push_back(w.avengers[static_cast<std::size_t>(a)]);
        return out;
    }
};

// The fuel tanks' count, rand() % ((opponents + 1)·4) and at least 3, drawn from the number that
// follows the roster blocks' (seg9:0x3e26): it tells how many those were.
int tanks_from(Draws& d) { return std::max(d.below((5 + 1) * 4), 3); }

}  // namespace

TEST_CASE("generator: nobody holds a grudge, so the roster blocks draw nothing [BYTES seg9:0x3397 seg9:0x33c8 seg9:0x354a]") {
    for (int seed = 1; seed <= 40; ++seed) {
        RosterRig r(seed);
        r.run();
        Draws d(seed);
        CHECK(r.avengers().empty());
        CHECK(r.w.pool4 == tanks_from(d));
    }
    // Without a roster the table is not read, whatever it holds: a process's first generator run
    // finds it zeroed, which names record 0 [BYTES seg9:0x3426-0x342c seg9:0x3458-0x345f].
    RosterRig r(7);
    r.w.roster.clear();
    r.w.killers.fill(0);
    r.run();
    Draws d(7);
    CHECK(r.avengers().empty());
    CHECK(r.w.pool4 == tanks_from(d));
}

TEST_CASE("generator: a team that lost one ship to the player sends an avenger in 60 of 100 [BYTES seg9:0x3339-0x344b]") {
    // Team 2's second place names the player; the wave is read from its first place, 8, so the
    // chance is (8 - 8 - 0)·10 + 35 + 25 = 60. A pass that failed draws again; a pass that
    // succeeded lists -2, and the second pass then finds the team listed.
    int both = 0, none = 0;
    for (int seed = 1; seed <= 200; ++seed) {
        RosterRig r(seed);
        r.w.killers[3 * 2 + 1] = 0;
        contact_words(r.w).killer_waves[3 * 2] = 8;
        contact_words(r.w).killer_waves[3 * 2 + 1] = 1;
        r.run();
        Draws d(seed);
        std::vector<int> expected;
        for (int pass = 0; pass < 2 && expected.empty(); ++pass)
            if (d.below(100) < 60) expected.push_back(-2);
        CHECK(r.avengers() == expected);
        CHECK(r.w.pool4 == tanks_from(d));
        ++(expected.empty() ? none : both);
    }
    CHECK(both > 100);
    CHECK(none > 10);
}

TEST_CASE("generator: of two teams that lost as many ships one parity draw keeps or replaces the first [BYTES seg9:0x339b-0x33b2]") {
    int first = 0, second = 0;
    for (int seed = 1; seed <= 100; ++seed) {
        RosterRig r(seed);
        for (int place : {3 * 1, 3 * 1 + 2, 3 * 5, 3 * 5 + 1}) r.w.killers[static_cast<std::size_t>(place)] = 0;
        r.w.killers[3 * 4] = 0;                                  // team 4 lost one ship: no draw for it
        contact_words(r.w).killer_waves[3 * 1] = 3;              // (8 - 3)·10 + 70 + 25: certain
        contact_words(r.w).killer_waves[3 * 5] = 3;
        contact_words(r.w).killer_waves[3 * 4] = 3;
        r.run();
        Draws d(seed);
        const int kept = (d.next() & 1) != 0 ? 5 : 1;
        (void)d.next();  // the first pass's % 100, below 145 whatever it is
        // The second pass meets the other team, which lost two, alone at the top; its chance is
        // (8 - 3 - 3)·10 + 70 + 25 = 115.
        (void)d.next();
        const std::vector<int> expected{-kept, -(6 - kept)};
        CHECK(r.avengers() == expected);
        CHECK(r.w.pool4 == tanks_from(d));
        ++(kept == 5 ? second : first);
    }
    CHECK(first > 20);
    CHECK(second > 20);
}

TEST_CASE("generator: the ship that remembers the player most comes when the draw is below its strength + 40 [BYTES seg9:0x3485-0x3576]") {
    int came = 0, stayed = 0;
    for (int seed = 1; seed <= 100; ++seed) {
        RosterRig r(seed);
        r.remember_player(1, 0, 6);
        r.remember_player(2, 1, 11);
        r.remember_player(2, 4, 9);
        r.remember_player(3, 0, 90);  // the last record is not looked at
        r.run();
        Draws d(seed);
        const std::vector<int> expected = d.below(100) < 11 + 40 ? std::vector<int>{2} : std::vector<int>{};
        CHECK(r.avengers() == expected);
        CHECK(r.w.pool4 == tanks_from(d));
        ++(expected.empty() ? stayed : came);
    }
    CHECK(came > 20);
    CHECK(stayed > 20);
}

TEST_CASE("generator: what is no grudge draws nothing [BYTES seg9:0x34cd-0x350c]") {
    const auto drawn = [](RosterRig& r) {
        r.run();
        Draws d(5);
        CHECK(r.avengers().empty());
        return r.w.pool4 != tanks_from(d);
    };
    RosterRig weak(5);
    weak.remember_player(1, 0, 4);  // strength 4 is not above 4
    CHECK_FALSE(drawn(weak));
    RosterRig friendly(5);
    friendly.remember_player(1, 0, 50, 6);  // kinds 6 and up are friendly
    CHECK_FALSE(drawn(friendly));
    RosterRig other(5);
    other.remember_player(1, 0, 50);
    other.w.roster[1].remembered[0] = 2;  // it remembers another ship
    CHECK_FALSE(drawn(other));
    RosterRig mate(5);
    mate.remember_player(1, 0, 50);
    mate.w.roster[1].team = 0;  // the player's own team
    CHECK_FALSE(drawn(mate));
    // The first record is not looked at either [BYTES seg9:0x347d]. With the player in slot 1 it is
    // a ship of another team.
    RosterRig first(5);
    first.w.player = 1;
    first.w.ship(1) = first.w.ship(0);
    first.remember_player(0, 0, 50);
    CHECK_FALSE(drawn(first));
    // The places of the player's own team in the killers' table count for nothing [BYTES
    // seg9:0x3339-0x3368].
    RosterRig own(5);
    for (std::size_t k = 0; k < 3; ++k) own.w.killers[k] = 0;
    CHECK_FALSE(drawn(own));
}

TEST_CASE("generator: a dead ship forgets the player [BYTES seg9:0x350e-0x3530]") {
    RosterRig r(5);
    r.remember_player(1, 2, 50);
    r.remember_player(2, 0, 50, 6);
    r.w.roster[1].systems[0] = 0;
    r.w.roster[2].systems[0] = 0;
    r.run();
    CHECK(r.avengers().empty());
    CHECK(r.w.roster[1].remembered[2] == 0xff);
    CHECK(r.w.roster[1].revenge[2] == -1);
    // A slot that is no grudge is left as it is.
    CHECK(r.w.roster[2].remembered[0] == 0);
    CHECK(r.w.roster[2].revenge[0] == 50);
}

TEST_CASE("generator: the avengers stop at two thirds of the budget [BYTES seg9:0x331e-0x332d seg9:0x3439-0x3444 seg9:0x346e-0x3479]") {
    const auto setup = [](RosterRig& r) {
        for (int k = 0; k < 3; ++k) r.w.killers[static_cast<std::size_t>(3 * 2 + k)] = 0;
        contact_words(r.w).killer_waves[3 * 2] = 8;  // 0 + 105 + 25: certain
        for (int k = 0; k < 2; ++k) r.w.killers[static_cast<std::size_t>(3 * 1 + k)] = 0;
        contact_words(r.w).killer_waves[3 * 1] = 1;
        r.remember_player(2, 0, 70);  // certain
    };
    RosterRig rich(9);
    setup(rich);
    rich.run();
    CHECK(rich.avengers() == std::vector<int>{-2, -1, 2});
    // `Complex` 0 in wave 1: the budget is 65 + 6 and the limit 47, so 100 + 30 after the first
    // avenger stops the second pass, and 75 + 30 the second block.
    RosterRig poor(9);
    setup(poor);
    poor.w.complex = 0;
    poor.w.wave = 1;
    contact_words(poor.w).killer_waves[3 * 2] = 1;
    poor.run();
    CHECK(poor.avengers() == std::vector<int>{-2});
    // Nothing is left when the last wave's debt already fills the two thirds: (2700 - 1800) / 2 is
    // cut to a quarter of the budget, 450, and a warrant and a wrecked engine add 100 + 49.
    RosterRig in_debt(9);
    setup(in_debt);
    in_debt.w.complex = 0;
    in_debt.w.wave = 1;
    in_debt.w.warrant = 1;
    in_debt.run();
    CHECK(in_debt.avengers().empty());
}

TEST_CASE("generator: a roster number past the roster reads a zeroed record and logs once [DESIGN ADR 0016 decision 2]") {
    std::vector<std::string> log;
    set_guard_todo([&log](const std::string& what, const char* address) { log.push_back(what + " " + address); });
    // DGROUP:0x931c past the roster: the zero record is of team 0, so team 0's own places are
    // skipped and team 2's count.
    for (int run = 0; run < 2; ++run) {
        RosterRig r(5);
        r.w.player_roster = 9;
        for (int team : {0, 2})
            for (int k = 0; k < 3; ++k) r.w.killers[static_cast<std::size_t>(3 * team + k)] = 9;
        r.run();
        CHECK(r.avengers() == std::vector<int>{-2});
    }
    // DGROUP:0x9646, the ship slot 6, as a roster number: again team 0.
    for (int run = 0; run < 2; ++run) {
        RosterRig r(5);
        r.w.player = 6;
        r.w.ship(6) = r.w.ship(0);
        r.remember_player(1, 0, 70);
        r.remember_player(2, 0, 90);
        r.w.roster[2].team = 0;
        r.run();
        CHECK(r.avengers() == std::vector<int>{1});
    }
    set_guard_todo(nullptr);
    const auto logged = [&log](const std::string& address) {
        return std::count_if(log.begin(), log.end(), [&](const std::string& s) { return s.find(address) != std::string::npos; });
    };
    CHECK(logged("seg9:0x3342") == 1);
    CHECK(logged("seg9:0x3502") == 1);
}

namespace {

// A new directory in wave 12 of a game at level 1 with the opening waves spent: before the race
// chance the generator draws the case q of the level's wave with its one to three numbers, and
// the kind (seg9:0x3821-0x391b).
struct RaceRig {
    World w;
    is::shell::Rng rng;
    explicit RaceRig(int seed) {
        power_on(w);
        w.warrant = -1;
        w.teaching_waves.fill(0);
        w.complex = 2;
        w.detail = 1;
        w.wave = 12;
        w.violence_class = 3;  // no draw for the teammates (seg9:0x3900)
        w.rating = 26001;      // level 1
        w.added = 1;
        w.dir();
        w.handover.directory = "D:\\GAMES\\";
        w.program_path = "C:\\SPACE\\";
        w.directory_icons = 24;
        w.ship(0).engine_health = 51;
        w.ship(0).thruster_health = 51;
        rng.srand(static_cast<std::uint16_t>(seed));
    }
};

// The level's wave as the numbers before the chance make it: half the level it leaves
// (seg9:0x3a59-0x3a61), the opponents and whether it is the kind with extra fuel tanks.
struct LevelWave {
    int half_level = 0;
    int opponents = 0;
    bool tank_wave = false;
};
LevelWave level_wave(Draws& d) {
    LevelWave out;
    const int q = d.below(5);
    if (q == 3) {  // only the target
        out.half_level = 3;
        out.opponents = 2;
    } else {
        const int first = d.next();
        out.opponents = q == 1 ? first % 3 : q == 0 ? 2
                                                    : first % 2 + 2;
        out.half_level = q == 4 ? 1 : 0;
    }
    (void)d.next();             // the target
    if (q == 2) (void)d.next();  // the level or a second teammate
    out.tank_wave = d.below(8) - 2 == 4;
    return out;
}

}  // namespace

TEST_CASE("generator: a wave becomes a race with a chance that grows with the waves since the last one [BYTES seg9:0x39fd-0x3b12]") {
    int races = 0;
    for (int seed = 1; seed <= 300; ++seed) {
        RaceRig r(seed);
        r.w.race.last_wave = 3;  // nine waves: (9 - 3)·2 + half the level
        generate(r.w, r.rng);
        Draws d(seed);
        const LevelWave level = level_wave(d);
        const bool race = d.below(100) < (12 - 3 - 3) * 2 + level.half_level;
        INFO("seed ", seed);
        CHECK((r.w.handover.race != 0) == race);
        if (!race) continue;
        ++races;
        const int course = d.below(3);
        const int racers = d.below(3) + 1;
        int laps = ((d.next() & 1) + 1) * 5;
        if (laps == 10 && d.below(5) == 3) laps = 1;
        CHECK(r.w.kind == 6);
        CHECK(r.w.handover.race == 4 * course + racers + 1);
        CHECK(r.w.race.laps == laps);
        CHECK(r.w.race.course == course);
        CHECK(r.w.opponents == racers);
        CHECK(r.w.race.opponent == (r.w.score_level < 5 ? 5 : 4));  // no race won yet, DGROUP:0x967c = 0
        CHECK(r.w.race.difficulty == 0);
    }
    CHECK(races > 20);
    CHECK(races < 80);
}

namespace {

// One draw of the race's tree: the call of rand() and what is left of it, its remainder by the site's
// divisor or its lowest bit.
struct RaceTreeDraw {
    int site = 0, rest = 0;
};
// One way through the tree: the races won, the level, the class of `Complex`, the racers; the draws in
// their order; the opponent and the difficulty.
struct RaceTreeRow {
    std::int16_t won = 0, level = 0, complex_class = 0, racers = 0;
    std::vector<RaceTreeDraw> draws;
    int opponent = 0, difficulty = 0;
};

int race_tree_rest(int site, int value) {
    switch (site) {
    case 0x3b88: return value % 5;
    case 0x3c44: return value & 1;
    default: return value % 6;
    }
}

// The first seed whose numbers go the row's way.
int race_tree_seed(const RaceTreeRow& row) {
    for (int seed = 0; seed < 0x10000; ++seed) {
        is::shell::Rng rng;
        rng.srand(static_cast<std::uint16_t>(seed));
        if (std::all_of(row.draws.begin(), row.draws.end(),
                        [&rng](const RaceTreeDraw& d) { return race_tree_rest(d.site, rng.rand()) == d.rest; }))
            return seed;
    }
    return -1;
}

}  // namespace

TEST_CASE("generator: a race's opponent and difficulty, every way through the tree [BYTES seg9:0x3b15-0x3cba]") {
    // Worked from the bytes: one row for each run of draws and results that the instructions can give, then
    // the levels on both sides of each compare, and three racers, who are never raced at difficulty 2.
    // clang-format off
    const std::vector<RaceTreeRow> rows = {
    {0, 4, 0, 2, {}, 5, 0},
    {0, 4, 2, 2, {}, 4, 0},
    {1, 4, 0, 2, {{0x3b4d, 0}}, 4, 0},
    {1, 4, 2, 2, {{0x3b88, 0}, {0x3c17, 0}}, 2, 0},
    {1, 4, 2, 2, {{0x3b88, 0}, {0x3c17, 3}}, 3, 0},
    {1, 4, 2, 2, {{0x3b88, 1}}, 4, 0},
    {1, 7, 1, 2, {{0x3b4d, 0}, {0x3b88, 0}, {0x3c17, 1}}, 2, 0},
    {1, 7, 1, 2, {{0x3b4d, 0}, {0x3b88, 1}}, 4, 0},
    {1, 7, 1, 2, {{0x3b4d, 0}, {0x3b88, 2}, {0x3c17, 3}}, 3, 0},
    {1, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 0}}, 1, 0},
    {1, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 2}, {0x3c17, 3}}, 3, 0},
    {1, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 5}, {0x3c17, 0}}, 2, 0},
    {2, 4, 0, 2, {{0x3bcc, 0}}, 4, 1},
    {2, 4, 0, 2, {{0x3bcc, 3}}, 4, 0},
    {2, 4, 2, 2, {{0x3b88, 0}, {0x3c17, 0}, {0x3bcc, 0}}, 2, 1},
    {2, 4, 2, 2, {{0x3b88, 0}, {0x3c17, 3}, {0x3bcc, 2}}, 3, 1},
    {2, 4, 2, 2, {{0x3b88, 0}, {0x3c17, 3}, {0x3bcc, 3}}, 3, 0},
    {2, 4, 2, 2, {{0x3b88, 0}, {0x3c17, 0}, {0x3bcc, 5}}, 2, 0},
    {2, 4, 2, 2, {{0x3b88, 1}, {0x3bcc, 0}}, 4, 1},
    {2, 4, 2, 2, {{0x3b88, 1}, {0x3bcc, 3}}, 4, 0},
    {2, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 0}, {0x3bcc, 0}}, 1, 1},
    {2, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 2}, {0x3c17, 2}, {0x3bcc, 5}}, 2, 0},
    {2, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 2}, {0x3c17, 3}, {0x3bcc, 4}}, 3, 0},
    {2, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 3}, {0x3c17, 3}, {0x3bcc, 2}}, 3, 1},
    {2, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 5}, {0x3c17, 0}, {0x3bcc, 2}}, 2, 1},
    {2, 8, 2, 2, {{0x3b88, 0}, {0x3ba7, 0}, {0x3bcc, 5}}, 1, 0},
    {3, 4, 0, 2, {{0x3c56, 0}, {0x3bcc, 0}}, 4, 1},
    {3, 4, 0, 2, {{0x3c56, 0}, {0x3bcc, 3}}, 4, 0},
    {3, 4, 0, 2, {{0x3c56, 2}, {0x3c76, 0}, {0x3bcc, 0}}, 3, 1},
    {3, 4, 0, 2, {{0x3c56, 2}, {0x3c76, 3}, {0x3bcc, 3}}, 2, 0},
    {3, 4, 0, 2, {{0x3c56, 2}, {0x3c76, 3}, {0x3bcc, 2}}, 2, 1},
    {3, 4, 0, 2, {{0x3c56, 2}, {0x3c76, 0}, {0x3bcc, 5}}, 3, 0},
    {3, 4, 2, 2, {{0x3c76, 0}, {0x3bcc, 0}}, 3, 1},
    {3, 4, 2, 2, {{0x3c76, 0}, {0x3bcc, 3}}, 3, 0},
    {3, 4, 2, 2, {{0x3c76, 3}, {0x3bcc, 0}}, 2, 1},
    {3, 4, 2, 2, {{0x3c76, 3}, {0x3bcc, 3}}, 2, 0},
    {3, 8, 2, 2, {{0x3c44, 0}, {0x3bcc, 0}}, 1, 1},
    {3, 8, 2, 2, {{0x3c44, 0}, {0x3bcc, 3}}, 1, 0},
    {3, 8, 2, 2, {{0x3c44, 1}, {0x3c76, 0}, {0x3bcc, 3}}, 3, 0},
    {3, 8, 2, 2, {{0x3c44, 1}, {0x3c76, 3}, {0x3bcc, 0}}, 2, 1},
    {3, 8, 2, 2, {{0x3c44, 1}, {0x3c76, 0}, {0x3bcc, 2}}, 3, 1},
    {3, 8, 2, 2, {{0x3c44, 1}, {0x3c76, 3}, {0x3bcc, 5}}, 2, 0},
    {4, 4, 0, 2, {{0x3bcc, 0}}, 1, 1},
    {4, 4, 0, 2, {{0x3bcc, 3}}, 1, 0},
    {4, 4, 2, 2, {{0x3c9f, 0}, {0x3bcc, 0}}, 0, 0},
    {4, 4, 2, 2, {{0x3c9f, 3}, {0x3bcc, 0}}, 1, 1},
    {4, 4, 2, 2, {{0x3c9f, 3}, {0x3bcc, 3}}, 1, 0},
    {4, 7, 0, 2, {{0x3bcc, 0}, {0x3bfb, 0}}, 1, 2},
    {4, 7, 0, 2, {{0x3bcc, 0}, {0x3bfb, 4}}, 1, 1},
    {4, 7, 2, 2, {{0x3c9f, 3}, {0x3bcc, 0}, {0x3bfb, 3}}, 1, 2},
    {4, 7, 2, 2, {{0x3c9f, 3}, {0x3bcc, 0}, {0x3bfb, 4}}, 1, 1},
    {6, 4, 0, 2, {{0x3bcc, 0}}, 1, 1},
    {6, 4, 0, 2, {{0x3bcc, 3}}, 1, 0},
    {6, 4, 2, 2, {{0x3c9f, 0}, {0x3bcc, 0}}, 0, 0},
    {6, 4, 2, 2, {{0x3c9f, 3}, {0x3bcc, 0}}, 1, 1},
    {6, 4, 2, 2, {{0x3c9f, 3}, {0x3bcc, 3}}, 1, 0},
    {6, 7, 0, 2, {{0x3bcc, 0}, {0x3bfb, 0}}, 1, 2},
    {6, 7, 0, 2, {{0x3bcc, 0}, {0x3bfb, 4}}, 1, 1},
    {6, 7, 2, 2, {{0x3c9f, 3}, {0x3bcc, 0}, {0x3bfb, 2}}, 1, 2},
    {6, 7, 2, 2, {{0x3c9f, 3}, {0x3bcc, 1}, {0x3bfb, 4}}, 1, 1},
    {7, 4, 0, 2, {{0x3c9f, 0}, {0x3bcc, 0}}, 0, 0},
    {7, 4, 0, 2, {{0x3c9f, 3}, {0x3bcc, 0}}, 1, 1},
    {7, 4, 0, 2, {{0x3c9f, 3}, {0x3bcc, 3}}, 1, 0},
    {7, 7, 0, 2, {{0x3c9f, 3}, {0x3bcc, 0}, {0x3bfb, 2}}, 1, 2},
    {7, 7, 0, 2, {{0x3c9f, 3}, {0x3bcc, 2}, {0x3bfb, 4}}, 1, 1},
    {0, 5, 0, 2, {}, 4, 0},
    {0, 4, 1, 2, {}, 5, 0},
    {1, 8, 0, 2, {{0x3b4d, 0}}, 4, 0},
    {1, 9, 0, 2, {{0x3b4d, 0}, {0x3b88, 0}, {0x3c17, 0}}, 2, 0},
    {2, 6, 1, 2, {{0x3bcc, 0}}, 4, 1},
    {2, 7, 1, 2, {{0x3b88, 0}, {0x3c17, 0}, {0x3bcc, 0}}, 2, 1},
    {1, 7, 2, 2, {{0x3b88, 0}, {0x3c17, 0}}, 2, 0},
    {3, 5, 0, 2, {{0x3c56, 0}, {0x3c76, 0}, {0x3bcc, 0}}, 3, 1},
    {3, 7, 2, 2, {{0x3c76, 0}, {0x3bcc, 0}}, 3, 1},
    {3, 9, 0, 1, {{0x3c56, 0}, {0x3c76, 5}, {0x3bcc, 0}}, 2, 1},
    {4, 6, 0, 2, {{0x3bcc, 0}}, 1, 1},
    {4, 7, 0, 3, {{0x3bcc, 0}}, 1, 1},
    {4, 7, 0, 3, {{0x3bcc, 3}}, 1, 0},
    {6, 7, 2, 3, {{0x3c9f, 3}, {0x3bcc, 2}}, 1, 1},
    };
    // clang-format on
    for (std::size_t k = 0; k < rows.size(); ++k) {
        const RaceTreeRow& row = rows[k];
        CAPTURE(k);
        const int seed = race_tree_seed(row);
        REQUIRE(seed != -1);
        is::shell::Rng rng;
        rng.srand(static_cast<std::uint16_t>(seed));
        const RaceDraw drawn = draw_race_opponent(rng, row.won, row.level, row.complex_class, row.racers);
        CHECK(drawn.opponent == row.opponent);
        CHECK(drawn.difficulty == row.difficulty);
        is::shell::Rng after;  // no draw more and none less
        after.srand(static_cast<std::uint16_t>(seed));
        for (std::size_t n = 0; n < row.draws.size(); ++n) (void)after.rand();
        CHECK(rng.state() == after.state());
    }
}

TEST_CASE("generator: the race chance is not drawn too soon, in a built-in level or where the icons are many [BYTES seg9:0x3a18-0x3a30]") {
    // The number after the chance is the fuel tanks', rand() % ((opponents + 1)·4) and at least 3
    // (seg9:0x3e26): the count tells whether the chance was drawn before it.
    using Change = void (*)(World&);
    const Change not_drawn[] = {[](World& w) { w.directory_icons = 25; }, [](World& w) { w.race.last_wave = 8; },
                                [](World& w) { w.handover.directory = "Dodge City"; }};
    const Change drawn_in_vain[] = {[](World& w) { w.ship(0).engine_health = 50; },
                                    [](World& w) { w.ship(0).thruster_health = 50; }};
    const auto tanks = [](int seed, Change change) {
        RaceRig r(seed);
        change(r.w);
        generate(r.w, r.rng);
        CHECK(r.w.handover.race == 0);
        return r.w.pool4;
    };
    int told_apart = 0;
    for (int seed = 1; seed <= 60; ++seed) {
        Draws d(seed);
        const LevelWave level = level_wave(d);
        if (level.tank_wave) continue;
        const int now = std::max(d.below((level.opponents + 1) * 4), 3);
        const int after_one = std::max(d.below((level.opponents + 1) * 4), 3);
        if (now != after_one) ++told_apart;
        INFO("seed ", seed);
        for (const Change change : not_drawn) CHECK(tanks(seed, change) == now);
        for (const Change change : drawn_in_vain) CHECK(tanks(seed, change) == after_one);
    }
    CHECK(told_apart > 20);
}
