// The hazard class table DGROUP:0x4d90 and its fill seg10:0x2ffa (src/world/hazard_classes.h),
// the generator's class picks seg9:0x41ae-0x43ed (setup.h pick_gun_classes, pick_block_classes),
// the fill's place in the state-1 load and the start counts the revisit guard reads
// (docs/re/hazards.md 3.1, 1.1; work/analysis/m5/s6-places.md 5.2). Numbers are worked from the
// listing; the oracle's dumps check the rows where work/oracle/hazards-0002 is present.
#include <cstdint>
#include <string>

#include "doctest.h"
#include "hazard_dump.h"
#include "nav/fs.h"
#include "shell/rng.h"
#include "world/hazard_classes.h"
#include "world/setup.h"

using namespace is::world;
namespace nav = is::nav;
namespace hd = is::test::hazard_dump;

namespace {

class NoIcons : public IconReader {
public:
    int count(const std::string&) override { return 0; }
    std::optional<is::fmt::IconCell> cell(const std::string&, int) override { return std::nullopt; }
};

// The generator's inputs for a level-0 new directory with no roster and no ship damage.
void level0_world(World& w) {
    power_on(w);
    w.size = 1;
    w.shift = 3;
    w.detail = 3;
    w.complex = 2;
    w.wave = 2;
    w.added = 1;
    w.record = 1;
    w.dir();
    w.handover.directory = "E:\\TOOLS\\";
}

}  // namespace

TEST_CASE("hazard classes: seg10:0x2ffa's rows [BYTES seg10:0x3007-0x31fc]") {
    HazardClassTable t{};
    t[5].cell_side = 40;  // the builder's bytes survive the fill
    t[5].cell_gap = 6;
    fill_hazard_classes(t);
    // Row 0 and the rows past 12 are not written.
    CHECK(t[0].category == kHazardNone);
    CHECK(t[0].name_id == 0);
    // FIRE BLOCK: 0x4da4 = 1, 0x4da7 = 5, 0x4da9 = 3, 0x4daa = 1, 0x4dab = 8, 0x4db6 = 0x87a.
    CHECK(t[kFireBlock].category == kHazardBlock);
    CHECK(t[kFireBlock].weapon == kFireballsWeapon);
    CHECK(t[kFireBlock].level == 3);
    CHECK(t[kFireBlock].unread_06 == 1);
    CHECK(t[kFireBlock].pick_weight == 8);
    CHECK(t[kFireBlock].name_id == 2170);
    CHECK(t[kFireBlock].mass == 0);
    // SNOW BLOCK: weapon 4 (0x4dbb), level 4 (0x4dbd).
    CHECK(t[kSnowBlock].weapon == 4);
    CHECK(t[kSnowBlock].level == 4);
    // The race's rows: weight 1, byte +6 stored as 0 (0x4dd2, 0x4de6).
    CHECK(t[kCourseFlag].pick_weight == 1);
    CHECK(t[kWall].unread_06 == 0);
    CHECK(t[kWall].name_id == 2173);
    // GUN TURRET: 2 3 1 1 1 4 0 6, 900 200 620 610 2174 (0x4dfe, 0x4e00, 0x4e02, 0x4e04, 0x4e06).
    const HazardClass& g = t[kGunTurret];
    CHECK(g.category == kHazardGun);
    CHECK(g.image_key == 3);
    CHECK(g.stationary == 1);
    CHECK(g.weapon == 1);
    CHECK(g.burst == 1);
    CHECK(g.level == 4);
    CHECK(g.pick_weight == 6);
    CHECK(g.mass == 900);
    CHECK(g.max_damage == 200);
    CHECK(g.graphic_a == 620);
    CHECK(g.graphic_b == 610);
    CHECK(g.name_id == 2174);
    CHECK(g.cell_side == 40);
    CHECK(g.cell_gap == 6);
    // The FAN: weapon 0xff (0x4e47), graphic B 0xffff (0x4e54), mass 8000 (0x4e4e), name 0x883;
    // the SNOW BLOWER's row 10 holds 0x882.
    CHECK(t[kFan].weapon == kFanWeapon);
    CHECK(t[kFan].graphic_b == -1);
    CHECK(t[kFan].mass == 8000);
    CHECK(t[kFan].name_id == 2179);
    CHECK(t[kSnowBlower].name_id == 2178);
    CHECK(t[kSnowBlower].graphic_b == 700);
    // FLAME THROWER: graphic B 0x276 (0x4e40), mass 0xfa, level 2, weight 7.
    CHECK(t[kFlameThrower].graphic_b == 630);
    CHECK(t[kFlameThrower].mass == 250);
    CHECK(t[kFlameThrower].level == 2);
    CHECK(t[kFlameThrower].pick_weight == 7);
    // MINE LAYER, MISSILE LAUNCHER, DOUGHNUT LAUNCHER, BATTERY LAUNCHER.
    CHECK(t[kMineLayer].weapon == 10);
    CHECK(t[kMineLayer].max_damage == 60);
    CHECK(t[kMissileLauncher].weapon == 11);
    CHECK(t[kMissileLauncher].mass == 1000);
    CHECK(t[kDoughnutLauncher].weapon == 16);
    CHECK(t[kDoughnutLauncher].image_key == 4);
    CHECK(t[kDoughnutLauncher].mass == 150);
    CHECK(t[kBatteryLauncher].weapon == 14);
    CHECK(t[kBatteryLauncher].level == 7);
    CHECK(t[kBatteryLauncher].mass == 1300);
    CHECK(t[kBatteryLauncher].max_damage == 50);
}

TEST_CASE("hazard classes: a class outside the rows reads a zero row [DESIGN ADR 0016 decision 2]") {
    HazardClassTable t{};
    fill_hazard_classes(t);
    CHECK(hazard_class_row(t, -1).category == kHazardNone);
    CHECK(hazard_class_row(t, -1).level == 0);
    CHECK(hazard_class_row(t, 13).name_id == 0);
    CHECK(hazard_class_row(t, kGunTurret).name_id == 2174);
}

TEST_CASE("hazard classes: the rows equal the oracle's dumps [ORACLE hazards-0002]") {
    const auto dir = hd::run_dir("b01");
    if (dir.empty()) {
        MESSAGE("work/oracle/hazards-0002 absent: skipped");
        return;
    }
    const auto t = hd::read_table(dir / "table-B0.txt");
    REQUIRE(t);
    HazardClassTable c{};
    fill_hazard_classes(c);
    for (int r = 0; r < kHazardClassRows; ++r) {
        const HazardClass& h = c[static_cast<std::size_t>(r)];
        CAPTURE(r);
        CHECK(t->class_row_byte(r, 0x00) == h.category);
        CHECK(static_cast<std::int8_t>(t->class_row_byte(r, 0x01)) == h.image_key);
        CHECK(t->class_row_byte(r, 0x02) == h.stationary);
        CHECK(static_cast<std::int8_t>(t->class_row_byte(r, 0x03)) == h.weapon);
        CHECK(static_cast<std::int8_t>(t->class_row_byte(r, 0x04)) == h.burst);
        CHECK(static_cast<std::int8_t>(t->class_row_byte(r, 0x05)) == h.level);
        CHECK(t->class_row_byte(r, 0x06) == h.unread_06);
        CHECK(static_cast<std::int8_t>(t->class_row_byte(r, 0x07)) == h.pick_weight);
        // +0x08/+0x09 hold the builder's bytes, or a handle in the dump's word (the digest).
        CHECK(static_cast<std::int16_t>(t->class_rows[static_cast<std::size_t>(r)][5]) == h.mass);
        CHECK(static_cast<std::int16_t>(t->class_rows[static_cast<std::size_t>(r)][6]) == h.max_damage);
        CHECK(static_cast<std::int16_t>(t->class_rows[static_cast<std::size_t>(r)][7]) == h.graphic_a);
        CHECK(static_cast<std::int16_t>(t->class_rows[static_cast<std::size_t>(r)][8]) == h.graphic_b);
        CHECK(static_cast<std::int16_t>(t->class_rows[static_cast<std::size_t>(r)][9]) == h.name_id);
    }
    // The Navigation snapshot, before the first state-1 load of the process: all zero (BSS).
    const auto n = hd::read_table(dir / "table-N.txt");
    REQUIRE(n);
    for (int r = 0; r < 16; ++r)
        for (int k = 0; k < 10; ++k) CHECK(n->class_rows[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)] == 0);
}

TEST_CASE("generator picks: the zero table draws nothing and stores -1 [BYTES seg9:0x41ae-0x43ed]") {
    World w;
    level0_world(w);
    is::shell::Rng rng;
    rng.srand(77);
    // Guns: a count above 5 draws its split; no gun row: both picks -1, which merge (DGROUP:0x4ed6
    // = 0, DGROUP:0x4ee0 += DGROUP:0x4ee2) [BYTES seg9:0x42d1-0x42e6].
    w.categories[4] = 9;
    w.gun_counts = {0, 0};
    is::shell::Rng c = rng;
    const int split = c.rand() % 9 + 1;
    pick_gun_classes(w, rng);
    CHECK(rng.state() == c.state());
    CHECK(w.hazard_class[0] == -1);
    CHECK(w.hazard_class[1] == 0);
    CHECK(w.gun_counts[0] == 9);
    CHECK(w.gun_counts[1] == 0);
    CHECK(w.categories[4] == 9);
    CHECK(split >= 1);
    // The seen bytes stay: the store at DGROUP:0x1821 is dropped [DESIGN ADR 0016 decision 3].
    for (std::uint8_t b : w.class_seen) CHECK(b == 0);
    // Blocks: 5 or fewer, no split draw; no block row: both -1.
    w.categories[2] = 4;
    w.block_counts = {0, 0};
    c = rng;
    pick_block_classes(w, rng);
    CHECK(rng.state() == c.state());
    CHECK(w.block_counts[0] == 4);
    CHECK(w.block_counts[1] == 0);
    CHECK(w.block_classes[0] == -1);
    CHECK(w.block_classes[1] == -1);
}

TEST_CASE("generator picks: the gun scores at level 0 [BYTES seg9:0x41eb-0x4253]") {
    World w;
    level0_world(w);
    fill_hazard_classes(w.classes);
    w.kind = 4;
    w.categories[4] = 3;
    w.gun_counts = {0, 0};
    w.class_seen[kGunTurret] = 1;  // the turret was picked before: no +50
    is::shell::Rng rng;
    rng.srand(4242);
    is::shell::Rng c = rng;
    // The eight gun rows in order 5 ... 12, one draw each per pick. At level 0 the score is
    // r % 90 + 50, +50 unless seen, -20·level when the level byte is above 5 (6, 9: -120; 12:
    // -140), +5·weight, +35 for the FLAME THROWER (weapon 5) in a kind-4 wave.
    const int unseen[13] = {0, 0, 0, 0, 0, 0, 50, 50, 50, 50, 50, 50, 50};
    const int level_term[13] = {0, 0, 0, 0, 0, 0, -120, 0, 0, -120, 0, 0, -140};
    const int weight_term[13] = {0, 0, 0, 0, 0, 30, 40, 25, 35, 50, 20, 40, 30};
    const int fire_term[13] = {0, 0, 0, 0, 0, 0, 0, 0, 35, 0, 0, 0, 0};
    int expect[2] = {-1, -1};
    for (int k = 0; k < 2; ++k) {
        int best = -1000;
        for (int cls = 5; cls <= 12; ++cls) {
            const int r = c.rand();
            int seen_term = unseen[cls];
            if (k == 1 && cls == expect[0]) seen_term = 0;  // the first pick marked it seen
            const int v = r % 90 + 50 + seen_term + level_term[cls] + weight_term[cls] + fire_term[cls];
            if (best < v) {
                best = v;
                expect[k] = cls;
            }
        }
    }
    pick_gun_classes(w, rng);
    CHECK(rng.state() == c.state());
    if (expect[0] == expect[1]) {
        CHECK(w.hazard_class[0] == expect[0]);
        CHECK(w.hazard_class[1] == 0);
        CHECK(w.gun_counts[0] == 3);
    } else {
        CHECK(w.hazard_class[0] == expect[0]);
        CHECK(w.hazard_class[1] == expect[1]);
    }
    CHECK(w.class_seen[static_cast<std::size_t>(expect[0])] == 1);
    CHECK(w.categories[4] == 3);
}

TEST_CASE("generator picks: the gun scores above level 0 and the block scores [BYTES seg9:0x41eb-0x4203 seg9:0x4342-0x43ce]") {
    World w;
    level0_world(w);
    fill_hazard_classes(w.classes);
    w.score_level = 2;
    w.kind = 3;
    w.categories[4] = 2;
    w.categories[2] = 7;
    w.gun_counts = {0, 0};
    w.block_counts = {0, 0};
    is::shell::Rng rng;
    rng.srand(901);
    is::shell::Rng c = rng;
    // Above level 0: -35·(level byte - level) when the byte is above it; no seen term.
    const int lv[13] = {0, 3, 4, 0, 0, 4, 6, 5, 2, 6, 3, 4, 7};
    const int wt[13] = {0, 8, 8, 1, 1, 6, 8, 5, 7, 10, 4, 8, 6};
    int expect_gun[2] = {-1, -1};
    for (int k = 0; k < 2; ++k) {
        int best = -1000;
        for (int cls = 5; cls <= 12; ++cls) {
            const int r = c.rand();
            int v = r % 90 + 50;
            if (lv[cls] > 2) v -= 35 * (lv[cls] - 2);
            v += 5 * wt[cls];
            if (best < v) {
                best = v;
                expect_gun[k] = cls;
            }
        }
    }
    // Blocks: split rand() % 7 + 1, then per pick rows 1 ... 4 with rand() % 50 + 40, -20·(level
    // byte - level) above it, rows 3 and 4 forced to -1500 after their draw.
    const int part = c.rand() % 7 + 1;
    int expect_block[2] = {-1, -1};
    for (int k = 0; k < 2; ++k) {
        int best = -1000;
        for (int cls = 1; cls <= 4; ++cls) {
            const int r = c.rand();
            int v = r % 50 + 40;
            if (lv[cls] > 2) v -= 20 * (lv[cls] - 2);
            if (cls >= 3) v = -1500;
            if (best < v) {
                best = v;
                expect_block[k] = cls;
            }
        }
    }
    pick_gun_classes(w, rng);
    pick_block_classes(w, rng);
    CHECK(rng.state() == c.state());
    CHECK(w.hazard_class[0] == expect_gun[0]);
    if (expect_gun[0] != expect_gun[1]) CHECK(w.hazard_class[1] == expect_gun[1]);
    CHECK(w.block_counts[0] == part);
    CHECK(w.block_counts[1] == 7 - part);
    CHECK(w.block_classes[0] == expect_block[0]);
    CHECK(w.block_classes[1] == expect_block[1]);
    // A race takes COURSE FLAG and WALL with no draw [BYTES seg9:0x43db-0x43e4].
    w.kind = 6;
    w.course_flags = 3;
    w.course_blocks = 2;
    c = rng;
    pick_block_classes(w, rng);
    CHECK(rng.state() == c.state());
    CHECK(w.block_counts[0] == 3);
    CHECK(w.block_counts[1] == 2);
    CHECK(w.block_classes[0] == kCourseFlag);
    CHECK(w.block_classes[1] == kWall);
}

TEST_CASE("state-1 load: the class table is filled after the load's generator run [BYTES seg10:0xad-0xb4]") {
    is::nav::MemFs fs;
    is::nav::Walker walker{fs};
    NoIcons icons;
    is::shell::Rng rng;
    rng.srand(5);
    World w;
    level0_world(w);
    w.wave = 0;
    SetupHost h{rng, walker, icons};
    CHECK(w.classes[kGunTurret].category == kHazardNone);
    state1_load(w, h);
    CHECK(w.classes[kGunTurret].category == kHazardGun);
    CHECK(w.classes[kFan].weapon == kFanWeapon);
    CHECK(w.classes[kFireBlock].name_id == 2170);
}

TEST_CASE("revisit guard: a process's first load sees pool-8 count 0 and empties every place [BYTES seg9:0x45a3-0x45ce]") {
    World w;
    level0_world(w);
    fill_hazard_classes(w.classes);
    // The start-up blocks hold ten records with every count 0 (records.h Pools).
    CHECK(w.pools.allocated(kPoolGatePosts) == 0);
    CHECK(w.pools.records(kPoolGatePosts) == 10);
    // A saved directory with two places, first indices 2 and 5 (both above 0).
    w.added = 0;
    DirRecord& d = w.dir();
    d.set_byte(nav::kDirGates, 1);   // one gate
    d.set_byte(nav::kDirPlaceCount, 2);  // two places
    d.set_byte(nav::kDirPlaceFirst, 2), d.set_byte(nav::kDirPlaceEnd, 7);
    d.set_byte(nav::kDirPlaceFirst + 1, 5), d.set_byte(nav::kDirPlaceEnd + 1, 9);
    is::shell::Rng rng;
    rng.srand(11);
    generate(w, rng);
    CHECK(w.places[0].first == 0);
    CHECK(w.places[0].end == 0);
    CHECK(w.places[1].first == 0);
    CHECK(w.places[1].end == 0);
    CHECK(w.dir().byte(nav::kDirPlaceFirst) == 0);  // for good: the record is saved with the game
    CHECK(w.dir().byte(nav::kDirPlaceEnd + 1) == 0);
    // After a load whose pool 8 held 9 records, a place at 2 ... 7 survives the next revisit.
    w.pools.set_allocated(kPoolGatePosts, 9);
    w.dir().set_byte(nav::kDirPlaceFirst, 2), w.dir().set_byte(nav::kDirPlaceEnd, 7);
    generate(w, rng);
    CHECK(w.places[0].first == 2);
    CHECK(w.places[0].end == 7);
}
