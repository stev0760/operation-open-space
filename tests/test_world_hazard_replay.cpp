// The replay of hazards-0002's first waves after a restore (oracle/digests/hazards-0002.md "The
// replay"): the port's state-1 path from the run's seed, the load screen's draws, the first
// generator run on the zero class table (seg10:0xad), the fill seg10:0x2ffa (seg10:0xb4), the
// new-game reset seg9:0xc06 and the counting run of the briefing entry (seg9:0x5d3c), against the
// generator's words in the dump taken after the placement (table-B0.txt). The inputs are the
// Navigation snapshot ish-N.bin (the restored game before Enter) and the words Enter handed over
// (ish-B0.bin). The same replay of hazards-0004's waves above level 0, and the placement
// seg9:0x10d4 run from the orbit position the original's draws reached, against the B0 tables.
// Skipped without work/oracle/hazards-0002 and hazards-0004.
#include <cstdint>
#include <memory>
#include <string>

#include "doctest.h"
#include "hazard_dump.h"
#include "nav/fs.h"
#include "shell/rng.h"
#include "world/hazard_blocks.h"
#include "world/hazard_classes.h"
#include "world/pilot.h"
#include "world/places.h"
#include "world/setup.h"

using namespace is::world;
namespace hd = is::test::hazard_dump;

namespace {

class NoIcons : public IconReader {
public:
    int count(const std::string&) override { return 0; }
    std::optional<is::fmt::IconCell> cell(const std::string&, int) override { return std::nullopt; }
};

struct Run {
    hd::Dump nav;    // ish-N.bin: the restored game at the Navigation window
    hd::Dump after;  // ish-B0.bin: after the placement
    hd::Table table; // table-B0.txt
    std::vector<std::uint32_t> states;  // ish-chg.txt: DGROUP:0x144c at each change
};

std::optional<Run> load_run(const std::string& name, const std::string& digest = "hazards-0002") {
    const auto dir = hd::run_dir(name, digest);
    if (dir.empty()) return std::nullopt;
    auto n = hd::read_dump(dir / "ish-N.bin");
    auto b = hd::read_dump(dir / "ish-B0.bin");
    auto t = hd::read_table(dir / "table-B0.txt");
    if (!n || !b || !t || n->b.size() != 0x10000 || b->b.size() != 0x10000) return std::nullopt;
    return Run{*n, *b, *t, hd::read_rand_changes(dir / "ish-chg.txt")};
}

// The World as the restored game left it at the Navigation window, with the INI and the words
// Enter hands to the set-up.
void world_from_run(World& w, const Run& r) {
    const hd::Dump& n = r.nav;
    const hd::Dump& b = r.after;
    w.size = static_cast<std::int16_t>(r.table.ini_int("Size", 1));
    w.shift = static_cast<std::int16_t>(4 - w.size);
    w.detail = static_cast<std::int16_t>(r.table.ini_int("Detail", 3));
    w.complex = static_cast<std::int16_t>(r.table.ini_int("Complex", 0));
    w.wave = n.word(0x91f8);
    w.rating = n.dword(0x5078);
    w.score = n.dword(0x1e58);
    w.restored = n.word(0x92e4);
    w.player = n.word(0x9646);
    w.last_ship = n.word(0x9316);
    w.kind = n.word(0x9320);
    w.course = n.word(0x9322);
    w.opponents = n.word(0x9338);
    w.teammates = n.word(0x9336);
    w.budget_spent = n.word(0x992);
    w.warrant = n.word(0x9346);
    w.violence = n.word(0x9432);
    w.crimes_session = n.word(0x964a);
    w.violence_class = n.word(0x9332);
    w.patrol_wanted = n.word(0x932c);
    w.w94ca = n.word(0x94ca);
    w.directory_icons = n.word(0x94a6);
    w.w967c = n.word(0x967c);
    for (std::size_t i = 0; i < w.teaching_waves.size(); ++i) w.teaching_waves[i] = n.word(0x986 + 2 * static_cast<int>(i));
    for (std::size_t c = 0; c < w.class_seen.size(); ++c) w.class_seen[c] = n.byte(0x1822 + static_cast<int>(c));
    for (std::size_t k = 0; k < 2; ++k) {
        const int o = 2 * static_cast<int>(k);
        w.hazard_class[k] = n.word(0x4ed4 + o);
        w.gun_counts[k] = n.word(0x4ee0 + o);
        w.block_counts[k] = n.word(0x4ee4 + o);
        w.block_classes[k] = n.word(0x4ee8 + o);
    }
    constexpr int kStride = static_cast<int>(kShipRecordSize);  // DGROUP:0x7090 + 0x15a·i
    for (int i = 0; i < kShipCount; ++i)
        for (int off = 0; off < kStride; off += 2)
            set_ship_w(w.ships[static_cast<std::size_t>(i)], off, lo16(n.word(0x7090 + kStride * i + off)));
    w.program_path = n.cstr(0x8f7a);
    // What Enter hands over (nav.md "Values handed to the wave set-up").
    w.handover.directory = b.cstr(0x38c8);
    w.handover.race = b.word(0x94e);
    w.handover.duel = b.word(0x950);
    w.handover.difficulty = b.word(0x94a8);
    w.handover.opponent = b.word(0x94aa);
    w.handover.laps = b.word(0x9ea0);
    w.handover.demons_gate = b.word(0x92e8);
    w.added = b.word(0x94b0);
    w.record = b.word(0x94a2);
    w.dir();
}

struct Outcome {
    bool match = false;
    std::string first_difference;
    std::uint32_t state_after_first_run = 0;  // DGROUP:0x144c after seg10:0x0's load
};

// The generator's words after the counting run against the dump after the placement. The
// placement's special places can raise DGROUP:0x933e, 0x9342 and 0x4ee0 / 0x4ee2 (hazards.md
// 3.9 "Raises"), never DGROUP:0x4ee4 / 0x4ee6: so the generator's block count is their sum, and
// the gun counts are at most the dump's, equal in a wave with no place. A wave whose pool 8
// reached the cap of 40 records had a count lowered by the cap (seg9:0x5a32-0x5ad5, places.cpp
// cap_pool8): its gun and block counts are left to the placement test below.
Outcome compare(const World& w, const Run& r) {
    const hd::Dump& b = r.after;
    const auto diff = [](const char* what, int port, int oracle) {
        return Outcome{false, std::string(what) + " port " + std::to_string(port) + " oracle " + std::to_string(oracle)};
    };
    if (w.kind != b.word(0x9320)) return diff("kind DGROUP:0x9320", w.kind, b.word(0x9320));
    if (w.opponents != b.word(0x9338)) return diff("DGROUP:0x9338", w.opponents, b.word(0x9338));
    for (int c : {0, 1, 3})
        if (w.categories[static_cast<std::size_t>(c)] != b.word(0x933a + 2 * c))
            return diff("category", w.categories[static_cast<std::size_t>(c)], b.word(0x933a + 2 * c));
    const bool capped = b.word(0x9416) >= kPool8Cap;  // the pool-8 in-use count DGROUP:0x9416
    for (int k = 0; k < 2; ++k) {
        const std::size_t u = static_cast<std::size_t>(k);
        if (w.hazard_class[u] != b.word(0x4ed4 + 2 * k)) return diff("gun class DGROUP:0x4ed4", w.hazard_class[u], b.word(0x4ed4 + 2 * k));
        if (w.block_classes[u] != b.word(0x4ee8 + 2 * k)) return diff("block class DGROUP:0x4ee8", w.block_classes[u], b.word(0x4ee8 + 2 * k));
        if (capped) continue;
        if (w.block_counts[u] != b.word(0x4ee4 + 2 * k)) return diff("block count DGROUP:0x4ee4", w.block_counts[u], b.word(0x4ee4 + 2 * k));
        const int gun = b.word(0x4ee0 + 2 * k);
        if (b.word(0x9344) == 0 ? w.gun_counts[u] != gun : w.gun_counts[u] > gun) return diff("gun count DGROUP:0x4ee0", w.gun_counts[u], gun);
    }
    if (!capped && w.categories[2] != add16(b.word(0x4ee4), b.word(0x4ee6)))
        return diff("block count DGROUP:0x933e", w.categories[2], add16(b.word(0x4ee4), b.word(0x4ee6)));
    if (!capped && w.categories[4] > b.word(0x9342)) return diff("gun count DGROUP:0x9342", w.categories[4], b.word(0x9342));
    if (w.gates != b.word(0x9318)) return diff("gates DGROUP:0x9318", w.gates, b.word(0x9318));
    if (w.pool4 != b.word(0x92f4)) return diff("pool-4 count DGROUP:0x92f4", w.pool4, b.word(0x92f4));
    for (std::size_t c = 0; c < w.class_seen.size(); ++c)
        if (w.class_seen[c] != b.byte(0x1822 + static_cast<int>(c))) return diff("seen byte DGROUP:0x1822", static_cast<int>(c), b.byte(0x1822 + static_cast<int>(c)));
    for (std::size_t i = 0; i < w.teaching_waves.size(); ++i)
        if (w.teaching_waves[i] != b.word(0x986 + 2 * static_cast<int>(i))) return diff("teaching word DGROUP:0x986", w.teaching_waves[i], b.word(0x986 + 2 * static_cast<int>(i)));
    if (w.violence != b.word(0x9432)) return diff("DGROUP:0x9432", w.violence, b.word(0x9432));
    return Outcome{true, {}};
}

// The gun classes whose pick-weight byte (DGROUP:0x4d90 + 0x14·c, +7) a hazards-0004 run raised
// to 127 once the row was filled: ispoke.exe writes it after the fill seg10:0x2ffa and before the
// counting run (hazards-0004.md "A raised pick weight").
using Poke = std::vector<int>;

// One replay: the seed at Enter (seg2:0x1b6b), `screen_draws` draws of the load screen, the
// state-1 load with its class-table fill, seg9:0xc06 and the briefing entry's load.
Outcome replay(const Run& r, std::uint16_t seed, int screen_draws, bool table_before_first_run = false,
               const Poke& poke = {}) {
    is::nav::MemFs fs;
    is::nav::Walker walker{fs};
    NoIcons icons;
    is::shell::Rng rng;
    World w;
    world_from_run(w, r);
    if (table_before_first_run) fill_hazard_classes(w.classes);  // the order the bytes do not have
    rng.srand(seed);
    for (int i = 0; i < screen_draws; ++i) rng.rand();
    SetupHost h{rng, walker, icons};
    state1_load(w, h);  // seg10:0xad, then seg10:0x2ffa at seg10:0xb4
    const std::uint32_t after_first = rng.state();
    for (int c : poke) w.classes.at(static_cast<std::size_t>(c)).pick_weight = 127;
    new_game(w);        // seg9:0xc06 (seg2:0x1bd5)
    load(w, h);         // seg9:0x5d3c
    Outcome o = compare(w, r);
    o.state_after_first_run = after_first;
    return o;
}

// The replay of run `name` from `seed`: the load screen's draws are searched from 0 to 62 (the
// draws the oracle counted from the seed to the screen state 3, hazards-0002.md "The replay");
// every count that matches is listed, and a neighbouring seed must match none.
int matches(const Run& r, std::uint16_t seed, std::string& counts, std::string& first_difference) {
    int found = 0;
    for (int n = 0; n <= 62; ++n) {
        const Outcome o = replay(r, seed, n);
        if (o.match) {
            ++found;
            counts += (counts.empty() ? "" : ", ") + std::to_string(n);
        } else if (n == 0) {
            first_difference = o.first_difference;
        }
    }
    return found;
}

void check_run(const std::string& name, std::uint16_t seed, bool first_run_has_hazards) {
    const auto r = load_run(name);
    if (!r) {
        const std::string skipped = "work/oracle/hazards-0002/" + name + " absent: skipped";
        MESSAGE(skipped);
        return;
    }
    std::string counts;
    std::string difference;
    const int found = matches(*r, seed, counts, difference);
    const std::string where = name + ": with no load-screen draw the first difference is " + difference;
    INFO(where);
    CHECK(found >= 1);
    const std::string result = name + ": the generator's words match after " + counts + " load-screen draws";
    MESSAGE(result);
    // The first run ends 5 ms after the seed and the load screen's 2 s busy wait follows
    // (seg10:0xb7-0xc6), so the 5 ms log holds the state the first run leaves: the port's first
    // run on the zero class table, with no load-screen draw, ends on it.
    std::size_t at = 0;
    while (at < r->states.size() && r->states[at] != seed) ++at;
    REQUIRE(at + 1 < r->states.size());
    CHECK(replay(*r, seed, 0).state_after_first_run == r->states[at + 1]);
    // In c07 and t5 the first run has blocks and guns: a table filled before it would add the
    // split and pick draws (2 + 16 + 8), and the log's state would not be reached.
    if (first_run_has_hazards) CHECK(replay(*r, seed, 0, true).state_after_first_run != r->states[at + 1]);
    // A control: the next seed replays to other words at every count.
    std::string other_counts;
    std::string other_difference;
    CHECK(matches(*r, static_cast<std::uint16_t>(seed + 1), other_counts, other_difference) == 0);
}

}  // namespace

TEST_CASE("hazard replay: hazards-0002 b01, a kind-3 wave of fire blocks [ORACLE hazards-0002]") {
    check_run("b01", 0x181a, false);  // the first run: kind 2, 9 viruses (ish-chg.txt)
}

TEST_CASE("hazard replay: hazards-0002 c07, a duel with fire and snow blocks and two gun classes [ORACLE hazards-0002]") {
    check_run("c07", 0x239f, true);  // the first run: 8 blocks, 8 guns
}

TEST_CASE("hazard replay: hazards-0002 t5, a duel with three places [ORACLE hazards-0002]") {
    check_run("t5", 0x9359, true);  // the first run: 8 blocks, 8 guns
}

namespace {

// hazards-0004's waves above level 0 (oracle/digests/hazards-0004.md "Waves"): the same replay
// from each run's Enter seed, with the pick weights the run raised.
void check_run_0004(const std::string& name, std::uint16_t seed, const Poke& poke = {}) {
    const auto r = load_run(name, "hazards-0004");
    if (!r) {
        const std::string skipped = "work/oracle/hazards-0004/" + name + " absent: skipped";
        MESSAGE(skipped);
        return;
    }
    // The first run follows the seed with no load-screen draw (rng.md "Seeds"), so the count is 0;
    // on a difference the counts up to 62 are searched for the message.
    const Outcome o = replay(*r, seed, 0, false, poke);
    std::string counts;
    if (!o.match) {
        for (int n = 1; n <= 62; ++n) {
            if (replay(*r, seed, n, false, poke).match) counts += (counts.empty() ? "" : ", ") + std::to_string(n);
        }
    }
    const std::string where = name + ": with no load-screen draw the first difference is " + o.first_difference +
                              "; counts that match: " + (counts.empty() ? "none" : counts);
    INFO(where);
    CHECK(o.match);
}

}  // namespace

TEST_CASE("hazard replay: hazards-0004 above level 0 [ORACLE hazards-0004]") {
    check_run_0004("L8a", 0x68f3);
    check_run_0004("h01", 0x35cc);
    check_run_0004("h02", 0xb69c);
    check_run_0004("h03", 0x3aeb);
    check_run_0004("h04", 0x5cd5);
    check_run_0004("h05", 0x1676);  // the digest's 5b49 is the wave's seed: see hazards-0004.md "Waves"
    check_run_0004("h06", 0x9808);
    check_run_0004("h07", 0x1722);
    check_run_0004("h08", 0x25db);
    check_run_0004("h09", 0x44e2);
    check_run_0004("h10", 0x68fe);
    check_run_0004("h11", 0xc744);
    check_run_0004("h12", 0x45e0);
    check_run_0004("pb_1", 0xf515, {12});
    check_run_0004("pbd_1", 0xce45, {12});
    check_run_0004("pf_1", 0xd180, {9});
    check_run_0004("pfb_1r2", 0xce31, {9, 12});
    check_run_0004("pfd_1", 0xddad, {9});
}

namespace {

// The placement seg9:0x10d4 (the gate posts, the special places seg9:0x4896 and the hazard
// records) run from the position of the seed's orbit where the original's draws reached it,
// against the B0 dump. The draws between the generator's end and that position (the briefing
// entry's icon fill seg9:0xb2a, the rocks, pool 9 and pool 4) depend on the run's directory
// files, which these replays do not hold, so the start is the position found once by running
// the placement from every position after the generator's end: one position reproduces the whole
// table in each wave. Two inputs stand in for what a run has: the objects of pools 0 ... 13 but 8
// and 12 are taken out (none of them made the original's gate redraw its position in these
// waves, so the gates draw two words each), and the class table's bytes +8/+9 are the dump's (the
// image builder seg10:0x18b0 writes them before the size stores; the test has no drawing side).
struct OrbitStart {
    const char* digest = nullptr;
    const char* name = nullptr;
    std::uint16_t seed = 0;
    int start = 0;  // draws from the seed to the placement's first draw
    Poke poke;
};

std::unique_ptr<World> placement_from(const Run& r, const OrbitStart& s, int start) {
    is::nav::MemFs fs;
    is::nav::Walker walker{fs};
    NoIcons icons;
    is::shell::Rng rng;
    auto w = std::make_unique<World>();
    world_from_run(*w, r);
    rng.srand(s.seed);
    SetupHost h{rng, walker, icons};
    state1_load(*w, h);
    for (int c : s.poke) w->classes.at(static_cast<std::size_t>(c)).pick_weight = 127;
    new_game(*w);
    load(*w, h);
    for (int pool = 0; pool < 14; ++pool)
        if (pool != kPoolGatePosts && pool != kPoolGateCentres) w->pools.set_in_use(pool, 0);
    for (std::size_t c = 0; c < w->classes.size(); ++c) {
        w->classes[c].cell_side = static_cast<std::int8_t>(r.table.class_row_byte(static_cast<int>(c), 8));
        w->classes[c].cell_gap = static_cast<std::int8_t>(r.table.class_row_byte(static_cast<int>(c), 9));
    }
    is::shell::Rng at;
    at.srand(s.seed);
    for (int i = 0; i < start; ++i) at.rand();
    SetupHost hp{at, walker, icons};
    place_gates(*w, hp);
    return w;
}

// The first difference between the port's placement and the B0 dump, or "" when none.
std::string placement_difference(const World& w, const Run& r) {
    const hd::Table& t = r.table;
    if (w.place_count != t.word(0x9344)) return "the place count DGROUP:0x9344";
    for (std::size_t q = 0; q < w.places.size(); ++q) {
        const SpecialPlace& e = w.places[q];
        const hd::Place& o = t.places[q];
        if (!(e.first == o.first && e.end == o.end && e.radius == o.radius && e.icon == o.icon && e.type == o.type &&
              e.x == o.cx && e.y == o.cy && e.rate == o.rate))
            return "place entry " + std::to_string(q);
    }
    if (w.pools.in_use(kPoolGatePosts) != t.in_use[kPoolGatePosts]) return "the pool-8 in-use count";
    for (const hd::Entry& e : t.entries) {
        if (e.k < 0 || e.k >= w.pools.in_use(kPoolGatePosts)) continue;
        const HazardEntryView pe = hazard_entry(w, e.k);
        const ObjectRecord& o = w.pools.rec(kPoolGatePosts, e.k);
        const std::string at = "pool-8 record " + std::to_string(e.k);
        if (pe.kind() != e.kind) return at + ": the kind";
        if (pe.class_id() != e.cls) return at + ": the class";
        if (pe.place() != e.place) return at + ": the place";
        if (pe.angle() != e.angle) return at + ": the angle";
        if (pe.weapon() != e.tab_word(0x0a)) return at + ": the weapon";
        if (o.x != e.x || o.y != e.y) return at + ": the position";
    }
    return {};
}

void check_placement(const OrbitStart& s) {
    const auto r = load_run(s.name, s.digest);
    if (!r) {
        const std::string skipped = std::string(s.digest) + "/" + s.name + " absent: skipped";
        MESSAGE(skipped);
        return;
    }
    const std::string where = std::string(s.digest) + "/" + s.name;
    INFO(where);
    CHECK(placement_difference(*placement_from(*r, s, s.start), *r).empty());
    // A control: one draw earlier reproduces nothing of the kind.
    CHECK_FALSE(placement_difference(*placement_from(*r, s, s.start - 1), *r).empty());
}

}  // namespace

TEST_CASE("hazard replay: the placement seg9:0x10d4 from the orbit reproduces the B0 tables [ORACLE hazards-0002] [ORACLE hazards-0004]") {
    const OrbitStart starts[] = {
        {"hazards-0002", "b01", 0x181a, 95, {}},
        {"hazards-0002", "b05", 0xc0a9, 104, {}},
        {"hazards-0002", "c07", 0x239f, 248, {}},
        {"hazards-0002", "t5", 0x9359, 424, {}},
        {"hazards-0004", "L8a", 0x68f3, 255, {}},
        {"hazards-0004", "h01", 0x35cc, 243, {}},
        {"hazards-0004", "h02", 0xb69c, 92, {}},
        {"hazards-0004", "h04", 0x5cd5, 208, {}},
        {"hazards-0004", "h05", 0x1676, 146, {}},
        {"hazards-0004", "h06", 0x9808, 212, {}},
        {"hazards-0004", "h07", 0x1722, 168, {}},
        {"hazards-0004", "h10", 0x68fe, 438, {}},
        {"hazards-0004", "h11", 0xc744, 215, {}},
        {"hazards-0004", "h12", 0x45e0, 341, {}},
        {"hazards-0004", "pb_1", 0xf515, 197, {12}},  // six places: two second rings at level 6
        {"hazards-0004", "pbd_1", 0xce45, 113, {12}},
        {"hazards-0004", "pf_1", 0xd180, 260, {9}},
        {"hazards-0004", "pfb_1r2", 0xce31, 174, {9, 12}},
        {"hazards-0004", "pfd_1", 0xddad, 225, {9}},
    };
    for (const OrbitStart& s : starts) check_placement(s);
}

TEST_CASE("hazard replay: a kind-0 draw loop that never ends in the original ends in the port [DESIGN ADR 0016 decision 4]") {
    // pb_1's seed with 38 draws before the first run reaches a kind-0 wave at level 6 with a target
    // of 141 whose categories 0 and 1 reach 57 + 64 = 121: every later accepted category is 2, 3
    // or 4, which kind 0 takes back, so S stays 121 and seg9:0x3efa-0x4079 never ends. The port
    // ends the loop after 10 000 such draws (setup_generate.cpp kCategoryTries) and goes on.
    const auto r = load_run("pb_1", "hazards-0004");
    if (!r) {
        MESSAGE("work/oracle/hazards-0004/pb_1 absent: skipped");
        return;
    }
    const Outcome o = replay(*r, 0xf515, 38, false, {12});
    CHECK_FALSE(o.match);  // it ends, with other words than the run's
}
