// The special places (src/world/places.h; docs/re/hazards.md 3.9, 3.4, 3.5): seg9:0x4896 against
// numbers worked from its listing for fixed rand() states (the expected values come from a
// second, independent model of hazards.md 3.9's pseudo-code, checked by hand on the first
// members), the formation mover seg12:0x7006, the fire permission seg12:0x6ed8, the save and
// the revisit's restore; then against the oracle's dumps of hazards-0002 (b01, b05, c07, t5,
// rv4: the place table and the members after the placement from the runs' seeds; rv1, rv2,
// rv4: the revisits; m1, m2, m3: the formation in motion), skipped without the bulk.
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "doctest.h"
#include "hazard_dump.h"
#include "nav/fs.h"
#include "shell/rng.h"
#include "world/hazard_classes.h"
#include "world/places.h"
#include "world/setup.h"
#include "world/world.h"

using namespace is::world;
namespace nav = is::nav;
namespace hd = is::test::hazard_dump;

namespace {

constexpr int kAngle = 0x2e;  // pool-8 entry +0x2e (DGROUP:0x3d7e)
constexpr int kPlace = 0x32;  // pool-8 entry +0x32 (DGROUP:0x3d82)

struct Inputs {
    std::int16_t gates = 1;
    std::int16_t gate_x = 4000, gate_y = 4000;  // pool-12 record 2i + 1
    std::int16_t blocks = 0;                    // DGROUP:0x933e
    std::array<std::int16_t, 2> guns{};         // DGROUP:0x4ee0 / 0x4ee2
    std::array<std::int16_t, 2> gun_classes{};  // DGROUP:0x4ed4 / 0x4ed6
    std::array<std::int16_t, 2> block_counts{}; // DGROUP:0x4ee4 / 0x4ee6
    std::int16_t level = 0, detail = 3, complex = 2;
    std::int16_t pool8 = 0;                     // DGROUP:0x92fc = DGROUP:0x9416 from the load
};

void prepare(World& w, const Inputs& in) {
    fill_hazard_classes(w.classes);
    w.gates = in.gates;
    w.pools.resize(kPoolGateCentres, static_cast<std::int16_t>(2 * in.gates));
    w.pools.set_in_use(kPoolGateCentres, static_cast<std::int16_t>(2 * in.gates));
    for (int i = 0; i < in.gates; ++i) {
        w.pools.rec(kPoolGateCentres, 2 * i).x = in.gate_x;
        w.pools.rec(kPoolGateCentres, 2 * i).y = static_cast<std::int16_t>(in.gate_y - 150);
        w.pools.rec(kPoolGateCentres, 2 * i + 1).x = in.gate_x;
        w.pools.rec(kPoolGateCentres, 2 * i + 1).y = in.gate_y;
    }
    w.categories[2] = in.blocks;
    w.categories[4] = static_cast<std::int16_t>(in.guns[0] + in.guns[1]);
    w.gun_counts = in.guns;
    w.hazard_class = in.gun_classes;
    w.block_counts = in.block_counts;
    w.score_level = in.level;
    w.detail = in.detail;
    w.complex = in.complex;
    w.pools.resize(kPoolGatePosts, in.pool8);
    w.pools.set_in_use(kPoolGatePosts, in.pool8);
    w.added = 1;
    w.record = 0;
    w.dir();
}

void check_place(const World& w, int p, std::int16_t first, std::int16_t end, std::int16_t radius, std::int16_t icon,
                 std::int16_t type, std::int16_t x, std::int16_t y, std::int16_t rate) {
    const SpecialPlace& e = w.places[static_cast<std::size_t>(p)];
    INFO("place entry " << p);
    CHECK(e.first == first);
    CHECK(e.end == end);
    CHECK(e.radius == radius);
    CHECK(e.icon == icon);
    CHECK(e.type == type);
    CHECK(e.x == x);
    CHECK(e.y == y);
    CHECK(e.rate == rate);
}

struct Member {
    std::int16_t x = 0, y = 0, degrees = 0;
};

void check_members(const World& w, int first_record, const std::vector<Member>& members) {
    for (std::size_t i = 0; i < members.size(); ++i) {
        const int k = first_record + static_cast<int>(i);
        INFO("record " << k);
        CHECK(w.pools.rec(kPoolGatePosts, k).x == members[i].x);
        CHECK(w.pools.rec(kPoolGatePosts, k).y == members[i].y);
        CHECK(w.pool8[static_cast<std::size_t>(k)].at(kAngle) == members[i].degrees * 8);
    }
}

}  // namespace

// ---- seg9:0x4896 against numbers worked from the listing

TEST_CASE("special places: one 5-member ring at level 0 from seed 9 [BYTES seg9:0x4896-0x5bdd]") {
    // Budget: 9 blocks, factor min(0/2 + 5, 9) = 5, lo16(5·9)/9 = 5. P1 = 68 % 6 + 3 = 5 members, no
    // P2 (5 <= 15), no second ring (L = 0), phase 7 (members at 154 + 72i degrees), R = (25 + 90 +
    // 120)·8 = 1880, rate 5; the centre's first try clears the gate. Member 0: cos128(154) = -116,
    // sin128(154) = 57: x = 5262 + (-116·1880)/128 = 5262 - 1703 = 3559, y = 16249 + 837 = 17086.
    World w;
    prepare(w, Inputs{1, 4000, 4000, 9, {0, 0}, {0, 0}, {9, 0}, 0, 3, 2, 11});
    w.places[3].radius = 400;  // a stale entry past the count keeps its words and is saved
    w.places[3].first = 7;
    is::shell::Rng rng;
    rng.srand(9);
    const PlacesViewCopy view = make_special_places(w, rng);
    CHECK(rng.state() == 0xb821e6ffu);  // P1, P3, P4, P5, C1, C2
    CHECK(w.place_count == 1);
    check_place(w, 0, 2, 7, 1880, 0, kPlaceGuard, 5262, 16249, 5);
    check_place(w, 3, 0, 0, 400, 0, 0, 0, 0, 0);
    check_members(w, 2, {{3559, 17086, 154}, {3941, 14884, 226}, {6157, 14575, 298}, {7112, 16572, 10}, {5526, 18114, 82}});
    CHECK(view.written);
    CHECK(view.x == 5262);
    CHECK(view.y == 16249);
    CHECK(w.categories[2] == 9);
    CHECK(w.pools.allocated(kPoolGatePosts) == 11);
    CHECK(w.pools.in_use(kPoolGatePosts) == 11);
    const DirRecord& d = w.dir();
    CHECK(d.byte(nav::kDirPlaceFirst) == 2);
    CHECK(d.byte(nav::kDirPlaceEnd) == 7);
    CHECK(d.byte(nav::kDirPlaceRadius) == 23);  // 1880 / 80
    CHECK(d.byte(nav::kDirPlaceIcon) == 0);
    CHECK(d.byte(nav::kDirPlaceType) == 0);
    CHECK(d.word(nav::kDirPlaceCentre) == 5262);
    CHECK(d.word(nav::kDirPlaceCentre + 2) == 16249);
    CHECK(d.byte(nav::kDirPlaceRate) == 5);
    CHECK(d.byte(nav::kDirPlaceCount) == 1);
    CHECK(d.byte(nav::kDirPlaceFirst + 3) == 0);
    CHECK(d.byte(nav::kDirPlaceRadius + 3) == 5);  // 400 / 80, the stale radius
}

TEST_CASE("special places: Detail 2 at level 3 makes second rings, Detail 1 never [BYTES seg9:0x4a22-0x4bf8]") {
    // Seed 5, 20 blocks, L = 3 (budget lo16(6·20)/9 = 13), Complex 2. With Detail 2 both places
    // are m = 3 with a second ring of 3: R1 = 3R/4 for the first ring's members while entry +4
    // keeps R (1632), R2 = 2·(3R/4) = 2448; P6, P9 and P10 drawn for each.
    {
        World w;
        prepare(w, Inputs{1, 4000, 4000, 20, {0, 0}, {0, 0}, {20, 0}, 3, 2, 2, 22});
        is::shell::Rng rng;
        rng.srand(5);
        make_special_places(w, rng);
        CHECK(rng.state() == 0xce8b83f7u);
        CHECK(w.place_count == 4);
        check_place(w, 0, 2, 5, 1632, 0, kPlaceGuard, 20097, 9216, -1);
        check_place(w, 1, 5, 8, 2448, 0, kPlaceFaceOut, 20097, 9216, -1);
        check_place(w, 2, 8, 11, 1760, 1, kPlaceGuard, 14603, 22747, 3);
        check_place(w, 3, 11, 14, 2640, 1, kPlaceFaceOut, 14603, 22747, 3);
        check_members(w, 2, {{19677, 10373, 110}, {19304, 8270, 230}, {21301, 9006, 350}, {20766, 6864, 286},
                             {21818, 10994, 46}, {17726, 9808, 166}, {13583, 21892, 220}, {15850, 22294, 340},
                             {14377, 24046, 100}, {16768, 24314, 36}, {12170, 23840, 156}, {14871, 20128, 276}});
    }
    {
        // Detail 1: the test compares m with P6's divisor 3 and fails; P6 is still drawn.
        World w;
        prepare(w, Inputs{1, 4000, 4000, 20, {0, 0}, {0, 0}, {20, 0}, 3, 1, 2, 22});
        is::shell::Rng rng;
        rng.srand(5);
        make_special_places(w, rng);
        CHECK(rng.state() == 0xb0e5e448u);
        CHECK(w.place_count == 3);
        check_place(w, 0, 2, 5, 1632, 0, kPlaceGuard, 10726, 3223, -1);
        check_place(w, 1, 5, 11, 1944, 1, kPlaceGuard, 15477, 19420, 4);
        check_place(w, 2, 11, 14, 1696, 2, kPlaceGuard, 2927, 14213, -3);
    }
}

TEST_CASE("special places: a gun class 1 ring has first = end and its members share one record [BYTES seg9:0x565f seg9:0x56d7]") {
    // Seed 3, no blocks, two stationary gun classes 5 and 7 with counts 2 and 10 (budget
    // lo16(5·12)/9 = 6). Place 0 (3 members) goes to class 0, which it raises to 3; place 1 (5
    // members, its centre on the second try) to class 1, whose cursor never advances: first = end
    // = 2g + 0 + 3 = 5 and record 5 holds the last member. Pool 8 grows to 2 + 3 + 10 = 15.
    World w;
    prepare(w, Inputs{1, 4000, 4000, 0, {2, 10}, {5, 7}, {0, 0}, 0, 3, 2, 14});
    is::shell::Rng rng;
    rng.srand(3);
    make_special_places(w, rng);
    CHECK(rng.state() == 0x43005751u);
    CHECK(w.place_count == 2);
    check_place(w, 0, 2, 5, 1944, 0, kPlaceFaceOut, 8975, 3809, -2);
    check_place(w, 1, 5, 5, 2216, 1, kPlaceFaceOut, 4239, 19368, -5);
    check_members(w, 2, {{8778, 1881, 264}, {10767, 4613, 24}, {7381, 4963, 144}, {3772, 17204, 258}});
    CHECK(w.gun_counts[0] == 3);
    CHECK(w.gun_counts[1] == 10);
    CHECK(w.categories[4] == 13);
    const DirRecord& d = w.dir();
    CHECK(d.byte(nav::kDirGunCount) == 3);
    CHECK(d.byte(nav::kDirGuns) == 13);
    CHECK(w.pools.allocated(kPoolGatePosts) == 15);
    CHECK(w.pools.in_use(kPoolGatePosts) == 15);
    CHECK(w.pools.records(kPoolGatePosts) == 15);
    CHECK(place_of_record(w, 5) == -1);  // the empty range holds no record
    CHECK(place_of_record(w, 4) == 0);
}

TEST_CASE("special places: the trim drops the last place and the cap leaves pool 8 at 40 [BYTES seg9:0x589b-0x5ad5]") {
    // Seed 4, 70 blocks (60 + 10), L = 8 (budget 70), Complex 4: places of 6, 16, 6, 4 and 4 + 4
    // members; 2 + 44 > 40, so place 4 (two entries) goes. Pool 8 was 72: the cap takes the excess
    // 32 from the blocks (no gun class): DGROUP:0x4ee4 60 -> 28, DGROUP:0x933e 70 -> 38.
    World w;
    prepare(w, Inputs{1, 4000, 4000, 70, {0, 0}, {0, 0}, {60, 10}, 8, 3, 4, 72});
    w.dir().set_byte(nav::kDirBlocks, 70);
    w.dir().set_byte(nav::kDirBlockCount, 60);
    is::shell::Rng rng;
    rng.srand(4);
    make_special_places(w, rng);
    CHECK(rng.state() == 0xee74439bu);
    CHECK(w.place_count == 4);
    check_place(w, 0, 2, 8, 1912, 0, kPlaceGuard, 22727, 22488, -10);
    check_place(w, 1, 8, 24, 3280, 1, kPlaceGuard, 14282, 3977, -3);
    check_place(w, 2, 24, 30, 2216, 2, kPlaceGuard, 13549, 15006, 7);
    check_place(w, 3, 30, 34, 2048, 3, kPlaceGuard, 2835, 17987, 5);
    // The dropped place's entries keep their words and are saved past the count.
    check_place(w, 4, 34, 38, 1592, 4, kPlaceGuard, 3449, 9360, 10);
    check_place(w, 5, 38, 42, 2228, 4, kPlaceFaceOut, 3449, 9360, 10);
    CHECK(w.pools.allocated(kPoolGatePosts) == 40);
    CHECK(w.pools.in_use(kPoolGatePosts) == 40);
    CHECK(w.pools.records(kPoolGatePosts) == 72);  // no GlobalReAlloc
    CHECK(w.categories[2] == 38);
    CHECK(w.block_counts[0] == 28);
    const DirRecord& d = w.dir();
    CHECK(d.byte(nav::kDirBlocks) == 38);
    CHECK(d.byte(nav::kDirBlockCount) == 28);
    CHECK(d.byte(nav::kDirPlaceCount) == 4);
    CHECK(d.byte(nav::kDirPlaceFirst + 4) == 34);
    CHECK(d.byte(nav::kDirPlaceEnd + 5) == 42);
    CHECK(place_of_record(w, 35) == -1);  // the placement makes the dropped members free hazards
}

TEST_CASE("special places: a trimmed gun ring comes off +0xa4 and +0xa7 only [BYTES seg9:0x58d4-0x5a25 seg9:0x5a32-0x5ad5]") {
    // Seed 21, 38 blocks and a stationary GUN TURRET class 0 of 3, L = 8 (budget 41), Complex 4:
    // places of 16, 8, 3 + 3, 4 + 4 members take the blocks; place 4 (8 members) goes to class 0,
    // raised to 8 (+0xa4 = +0xa7 = 8), pool 8 grows to 2 + 38 + 8 = 48. 2 + 46 > 40: the trim drops
    // place 4, one entry, and takes 8 off +0xa4 and +0xa7 (0) but not off DGROUP:0x4ee0 or 0x9342.
    // The cap's excess 8 is not below DGROUP:0x9342 = 8, so the blocks lose it (30) and the gun
    // bytes keep the trim's 0.
    World w;
    prepare(w, Inputs{1, 4000, 4000, 38, {3, 0}, {5, 0}, {38, 0}, 8, 3, 4, 43});
    w.dir().set_byte(nav::kDirBlocks, 38);
    w.dir().set_byte(nav::kDirBlockCount, 38);
    w.dir().set_byte(nav::kDirGuns, 3);
    w.dir().set_byte(nav::kDirGunCount, 3);
    is::shell::Rng rng;
    rng.srand(21);
    make_special_places(w, rng);
    CHECK(rng.state() == 0xb2918800u);
    CHECK(w.place_count == 6);
    check_place(w, 0, 2, 18, 3632, 0, kPlaceGuard, 11823, 7212, 8);
    check_place(w, 1, 18, 26, 2112, 1, kPlaceGuard, 8557, 21685, 2);
    check_place(w, 2, 26, 29, 1416, 2, kPlaceGuard, 19732, 22674, -10);
    check_place(w, 3, 29, 32, 2124, 2, kPlaceFaceOut, 19732, 22674, 10);
    check_place(w, 4, 32, 36, 2120, 3, kPlaceGuard, 18724, 15589, 12);
    check_place(w, 5, 36, 40, 2968, 3, kPlaceFaceOut, 18724, 15589, 12);
    check_place(w, 6, 40, 48, 2264, 4, kPlaceGuard, 5459, 15209, -13);  // dropped, still saved
    CHECK(w.gun_counts[0] == 8);
    CHECK(w.categories[4] == 8);
    CHECK(w.dir().byte(nav::kDirGuns) == 0);
    CHECK(w.dir().byte(nav::kDirGunCount) == 0);
    CHECK(w.categories[2] == 30);
    CHECK(w.block_counts[0] == 30);
    CHECK(w.dir().byte(nav::kDirBlocks) == 30);
    CHECK(w.dir().byte(nav::kDirBlockCount) == 30);
    CHECK(w.pools.allocated(kPoolGatePosts) == 40);
    CHECK(w.pools.records(kPoolGatePosts) == 48);
    CHECK(w.dir().byte(nav::kDirPlaceCount) == 6);
}

TEST_CASE("special places: after a trim the cap's guns branch rewrites +0xa4 and +0xa7 [BYTES seg9:0x5a3b-0x5a9b]") {
    // Seed 4 as above with the blocks a gun class 0 of 70 (stationary turret): the trim takes place
    // 4's 4 + 4 off +0xa4 and +0xa7 (70 - 8 = 62), and the cap's guns branch then sets +0xa4 and
    // +0xa7 from the lowered words: DGROUP:0x9342 70 -> 38, DGROUP:0x4ee0 70 -> 38.
    World w;
    prepare(w, Inputs{1, 4000, 4000, 0, {70, 0}, {5, 7}, {0, 0}, 8, 3, 4, 72});
    w.dir().set_byte(nav::kDirGuns, 70);
    w.dir().set_byte(nav::kDirGunCount, 70);
    w.dir().set_byte(nav::kDirGunCount + 1, 0x55);  // class 1's byte is not touched
    is::shell::Rng rng;
    rng.srand(4);
    make_special_places(w, rng);
    CHECK(w.place_count == 4);
    CHECK(w.categories[4] == 38);
    CHECK(w.gun_counts[0] == 38);
    CHECK(w.dir().byte(nav::kDirGuns) == 38);
    CHECK(w.dir().byte(nav::kDirGunCount) == 38);
    CHECK(w.dir().byte(nav::kDirGunCount + 1) == 0x55);
    // Gun first rings below level 7 with no second ring, level >= 2: type 0; the second ring of a
    // level-8 gun place draws T1.
    CHECK(w.places[0].type == kPlaceGuard);
}

TEST_CASE("special places: the cap's counts can go negative, with no place [BYTES seg9:0x5a32-0x5ad5]") {
    {
        // No blocks, no stationary gun: budget 0, no draw; pool 8 was 50, ex = 10 >= DGROUP:0x9342
        // = 0, so the blocks lose it: DGROUP:0x4ee4 and DGROUP:0x933e = -10, bytes 0xf6.
        World w;
        prepare(w, Inputs{1, 4000, 4000, 0, {0, 0}, {0, 0}, {0, 0}, 0, 3, 2, 50});
        is::shell::Rng rng;
        rng.srand(77);
        make_special_places(w, rng);
        CHECK(rng.state() == 77u);
        CHECK(w.place_count == 0);
        CHECK(w.block_counts[0] == -10);
        CHECK(w.categories[2] == -10);
        CHECK(w.dir().byte(nav::kDirBlockCount) == 0xf6);
        CHECK(w.dir().byte(nav::kDirBlocks) == 0xf6);
        CHECK(w.pools.allocated(kPoolGatePosts) == 40);
        CHECK(w.dir().byte(nav::kDirPlaceCount) == 0);
    }
    {
        // A moving gun class 1 never enters the budget; DGROUP:0x9342 = 20, ex = 10 < 20, and
        // ex >= DGROUP:0x4ee2 = 3, so class 0's count takes it all: 0 - 10.
        World w;
        prepare(w, Inputs{1, 4000, 4000, 0, {0, 3}, {0, 8}, {0, 0}, 0, 3, 2, 50});
        w.categories[4] = 20;
        is::shell::Rng rng;
        rng.srand(77);
        make_special_places(w, rng);
        CHECK(w.categories[4] == 10);
        CHECK(w.dir().byte(nav::kDirGuns) == 10);
        CHECK(w.gun_counts[0] == -10);
        CHECK(w.dir().byte(nav::kDirGunCount) == 0xf6);
        CHECK(w.gun_counts[1] == 3);
    }
    {
        // ex = 7 < DGROUP:0x4ee2 = 45: class 1 loses it.
        World w;
        prepare(w, Inputs{1, 4000, 4000, 0, {0, 45}, {0, 8}, {0, 0}, 0, 3, 2, 47});
        is::shell::Rng rng;
        make_special_places(w, rng);
        CHECK(w.categories[4] == 38);
        CHECK(w.gun_counts[1] == 38);
        CHECK(w.dir().byte(nav::kDirGunCount + 1) == 38);
    }
}

TEST_CASE("special places: H1 is drawn only for a moving gun class 0 [BYTES seg9:0x48ad-0x48ed]") {
    // A moving class 0 (FLAME THROWER, 8) of 9 at level 0: one draw H1, then the places when it
    // is below 2. A stationary class 0 (GUN TURRET, 5) adds with no draw.
    for (std::uint16_t seed = 1; seed < 40; ++seed) {
        is::shell::Rng probe;
        probe.srand(seed);
        const int h1 = probe.rand() % 3;
        World w;
        prepare(w, Inputs{1, 4000, 4000, 0, {9, 0}, {8, 0}, {0, 0}, 0, 3, 2, 11});
        is::shell::Rng rng;
        rng.srand(seed);
        make_special_places(w, rng);
        INFO("seed " << seed);
        if (h1 < 2) {
            CHECK(w.place_count >= 1);
        } else {
            CHECK(w.place_count == 0);
            is::shell::Rng one;
            one.srand(seed);
            one.rand();
            CHECK(rng.state() == one.state());
        }
    }
}

// ---- the save and the revisit's restore

TEST_CASE("special places: save and restore round the radius down to 80 and keep the rest [BYTES seg9:0x5ad8-0x5bd2 seg9:0x45a3-0x4677]") {
    World w;
    w.pools.set_allocated(kPoolGatePosts, 30);
    w.places[0] = SpecialPlace{2, 8, 1856, 0, 0, 3000, 25000, -7};
    w.places[1] = SpecialPlace{8, 12, 2120, 1, 2, 12000, 400, 6};
    w.places[2] = SpecialPlace{40, 44, 1999, 2, 1, 1, 2, 3};  // first above the count: emptied
    save_places(w, 3);
    CHECK(w.place_count == 3);
    w.places = {};
    restore_places(w);
    CHECK(w.place_count == 3);
    check_place(w, 0, 2, 8, 1840, 0, 0, 3000, 25000, -7);
    check_place(w, 1, 8, 12, 2080, 1, 2, 12000, 400, 6);
    check_place(w, 2, 0, 0, 1920, 2, 1, 1, 2, 3);
    CHECK(w.dir().byte(nav::kDirPlaceFirst + 2) == 0);  // for good, end byte first [BYTES seg9:0x45b0 seg9:0x45ce]
    CHECK(w.dir().byte(nav::kDirPlaceEnd + 2) == 0);
    // A second round keeps the multiple of 80.
    save_places(w, 3);
    restore_places(w);
    CHECK(w.places[0].radius == 1840);
    // Before a process's first load the allocated count is 0: every place is emptied.
    World fresh;
    fresh.dir() = w.dir();
    restore_places(fresh);
    CHECK(fresh.places[0].first == 0);
    CHECK(fresh.places[0].end == 0);
    CHECK(fresh.places[1].end == 0);
    // Bytes come back sign-extended; a first byte of 200 is above the count as zero-extended.
    World s;
    s.pools.set_allocated(kPoolGatePosts, 30);
    s.dir().set_byte(nav::kDirPlaceFirst, 200);
    s.dir().set_byte(nav::kDirPlaceEnd, 210);
    s.dir().set_byte(nav::kDirPlaceRate, 0xfe);
    s.dir().set_byte(nav::kDirPlaceRadius, 0xff);
    s.dir().set_byte(nav::kDirPlaceCount, 0xff);
    restore_places(s);
    CHECK(s.places[0].first == 0);
    CHECK(s.places[0].end == 0);
    CHECK(s.places[0].rate == -2);
    CHECK(s.places[0].radius == -80);
    CHECK(s.place_count == -1);
}

// ---- seg12:0x7006

TEST_CASE("formation mover: angle, position and velocity worked from the listing [BYTES seg12:0x7006-0x7255]") {
    World w;
    w.pools.resize(kPoolGatePosts, 6);
    w.pools.set_in_use(kPoolGatePosts, 1);  // the mover does not look at it
    w.place_count = 3;
    w.places[0] = SpecialPlace{0, 1, 1000, 0, 0, 10000, 10000, 5};
    w.places[1] = SpecialPlace{1, 3, 2000, 1, 0, 100, 5, -5};
    w.places[2] = SpecialPlace{5, 5, 1000, 2, 0, 0, 0, 7};  // first = end: nobody moves
    w.pool8[0].at(kAngle) = 0;
    w.pool8[1].at(kAngle) = 2;
    w.pool8[2].at(kAngle) = 2878;
    w.pools.rec(kPoolGatePosts, 2).state = 1;  // moved whatever its state
    w.pools.rec(kPoolGatePosts, 5).x = 77;
    move_places(w);
    // Record 0: a8 = 5, d = 0, f = 5: s = 0 + (5·(2 - 0))/8 = 1, c = 128 + (5·0)/8 = 128;
    // x = 128000/128 + 10000, y = 1000/128 + 10000; vx = (5000·1)/-82000 = 0, vy = 640000/82000 = 7.
    CHECK(w.pool8[0].at(kAngle) == 5);
    CHECK(w.pools.rec(kPoolGatePosts, 0).x == 11000);
    CHECK(w.pools.rec(kPoolGatePosts, 0).y == 10007);
    CHECK(w.pools.rec(kPoolGatePosts, 0).vx == 0);
    CHECK(w.pools.rec(kPoolGatePosts, 0).vy == 7);
    // Record 1: 2 - 5 = -3 -> 2877 (`jns`), d = 359, f = 5: s = -2 + (5·2)/8 = -1, c = 128;
    // x = 2000 + 100, y = -15 + 5 = -10 -> 25590; vx = ((2000·-5)·-1)/-82000 = 0,
    // vy = ((128·2000)·-5)/82000 = -15.
    CHECK(w.pool8[1].at(kAngle) == 2877);
    CHECK(w.pools.rec(kPoolGatePosts, 1).x == 2100);
    CHECK(w.pools.rec(kPoolGatePosts, 1).y == 25590);
    CHECK(w.pools.rec(kPoolGatePosts, 1).vx == 0);
    CHECK(w.pools.rec(kPoolGatePosts, 1).vy == -15);
    // Record 2: 2878 - 5 = 2873, no wrap.
    CHECK(w.pool8[2].at(kAngle) == 2873);
    CHECK(w.pools.rec(kPoolGatePosts, 5).x == 77);
    // 2878 + 5 = 2883 -> 3; 2880 itself stays.
    w.place_count = 1;
    w.pool8[0].at(kAngle) = 2878;
    move_places(w);
    CHECK(w.pool8[0].at(kAngle) == 3);
    w.pool8[0].at(kAngle) = 2875;
    move_places(w);
    CHECK(w.pool8[0].at(kAngle) == 2880);
}

TEST_CASE("formation mover: the first call moves a shrunk first ring out to the entry's radius [BYTES seg12:0x713e seg9:0x4a00]") {
    World w;
    prepare(w, Inputs{1, 4000, 4000, 20, {0, 0}, {0, 0}, {20, 0}, 3, 2, 2, 22});
    is::shell::Rng rng;
    rng.srand(5);
    make_special_places(w, rng);
    REQUIRE(w.places[0].radius == 1632);
    const auto radius_of = [&w](int k) {
        const int dx = w.pools.rec(kPoolGatePosts, k).x - w.places[0].x;
        const int dy = w.pools.rec(kPoolGatePosts, k).y - w.places[0].y;
        int r = 0;
        while ((r + 1) * (r + 1) <= dx * dx + dy * dy) ++r;
        return r;
    };
    CHECK(radius_of(2) < 1300);  // 3R/4 = 1224 at the placement
    w.places[0].rate = 0;
    move_places(w);
    CHECK(radius_of(2) > 1600);
}

// ---- seg12:0x6ed8

TEST_CASE("fire permission: the place's type, the icon and the heading [BYTES seg12:0x6ed8-0x7005]") {
    World w;
    w.pools.resize(kPoolGatePosts, 4);
    w.pools.resize(kPoolIcons, 8);
    w.place_count = 1;
    w.places[0] = SpecialPlace{0, 4, 1000, 0, kPlaceGuard, 800, 400, 1};
    const ToScreen screen = [](std::int16_t x, std::int16_t y) { return Point16{static_cast<std::int16_t>(x / 8), static_cast<std::int16_t>(y / 8)}; };
    // The centre is at (100, 50) on screen; record 0 heads east (frame 4: (16, 0)).
    ObjectRecord& r = w.pools.rec(kPoolGatePosts, 0);
    r.frame = 4;
    w.pool8[0].at(kPlace) = 0;
    is::shell::Rng rng;
    rng.srand(1);
    const std::uint32_t before = rng.state();
    r.scr_x = 90;  // the centre is ahead: dot = 16·10 > 0
    r.scr_y = 50;
    CHECK_FALSE(may_fire(w, 0, rng, screen));
    r.scr_x = 110;  // behind: dot < 0, refused while the icon lives
    CHECK_FALSE(may_fire(w, 0, rng, screen));
    r.scr_x = 100;  // tangent: dot = 0
    r.scr_y = 60;
    CHECK(may_fire(w, 0, rng, screen));
    CHECK(rng.state() == before);  // no draw while the icon lives
    // The icon gone: type 0 draws one rand() and fires either way.
    w.pools.rec(kPoolIcons, 0).state = 1;
    r.scr_x = 90;
    r.scr_y = 50;
    CHECK(may_fire(w, 0, rng, screen));
    is::shell::Rng one;
    one.srand(1);
    one.rand();
    CHECK(rng.state() == one.state());
    // Type 1: the same without the draw.
    w.places[0].type = kPlaceGuardQuiet;
    CHECK(may_fire(w, 0, rng, screen));
    CHECK(rng.state() == one.state());
    // Type 2: never towards the centre, whatever the icon.
    w.places[0].type = kPlaceFaceOut;
    CHECK_FALSE(may_fire(w, 0, rng, screen));
    r.scr_x = 110;
    CHECK(may_fire(w, 0, rng, screen));
    w.pools.rec(kPoolIcons, 0).state = 0;
    CHECK(may_fire(w, 0, rng, screen));
    r.scr_x = 90;
    CHECK_FALSE(may_fire(w, 0, rng, screen));
    // An icon index outside 0 ... 7 is never alive.
    w.places[0].type = kPlaceGuardQuiet;
    w.places[0].icon = 8;
    CHECK(may_fire(w, 0, rng, screen));
    // Outside a place: always, with no draw.
    w.pool8[0].at(kPlace) = -1;
    const std::uint32_t s = rng.state();
    CHECK(may_fire(w, 0, rng, screen));
    CHECK(rng.state() == s);
}

// ---- the oracle: hazards-0002

namespace {

void note_skipped(const std::string& name) {
    const std::string m = "work/oracle/hazards-0002/" + name + " absent: skipped";
    MESSAGE(m);
}

// One run's first wave: the inputs seg9:0x4896 found, from the dump after the placement (B0).
// The block count it met is DGROUP:0x4ee4 + 0x4ee6 (the routine raises DGROUP:0x933e, never
// those); the gun counts are B0's in the runs used here, whose rings are all blocks.
void world_from_b0(World& w, const hd::Table& t) {
    fill_hazard_classes(w.classes);
    w.gates = t.word(0x9318);
    w.score_level = static_cast<std::int16_t>(t.header.at(0x9334));
    w.detail = static_cast<std::int16_t>(t.header.at(0x9208));
    w.complex = static_cast<std::int16_t>(t.header.at(0x8ff8));
    w.hazard_class = {t.picks[0], t.picks[1]};
    w.gun_counts = {t.picks[6], t.picks[7]};
    w.block_counts = {t.picks[8], t.picks[9]};
    w.block_classes = {t.picks[10], t.picks[11]};
    w.categories[2] = static_cast<std::int16_t>(t.picks[8] + t.picks[9]);
    w.categories[4] = static_cast<std::int16_t>(t.picks[6] + t.picks[7]);
    const auto n8 = static_cast<std::int16_t>(2 * w.gates + w.categories[2] + w.categories[4]);
    w.pools.resize(kPoolGatePosts, n8);
    w.pools.set_in_use(kPoolGatePosts, n8);
    const auto n12 = static_cast<std::int16_t>(t.obj12.size());
    w.pools.resize(kPoolGateCentres, n12);
    for (const hd::ObjLine& o : t.obj12) {
        w.pools.rec(kPoolGateCentres, o.k).x = static_cast<std::int16_t>(o.x);
        w.pools.rec(kPoolGateCentres, o.k).y = static_cast<std::int16_t>(o.y);
    }
    w.added = 1;
    w.record = 0;
    w.dir();
}

// The routine's result against B0: the place table and count, the members' position (B0's
// is after the placement's corner shift of -extent/2) and angle, the pool-8 counts, the raised
// block count and the directory bytes of the table.
bool matches_b0(const World& w, const hd::Table& t, std::string& why) {
    const auto fail = [&why](const std::string& what) {
        why = what;
        return false;
    };
    if (w.place_count != t.word(0x9344)) return fail("count");
    for (std::size_t p = 0; p < 10; ++p) {
        const SpecialPlace& e = w.places[p];
        const hd::Place& o = t.places[p];
        if (e.first != o.first || e.end != o.end || e.radius != o.radius || e.icon != o.icon || e.type != o.type ||
            e.x != o.cx || e.y != o.cy || e.rate != o.rate)
            return fail("place " + std::to_string(p));
    }
    for (const hd::Entry& e : t.entries) {
        if (e.kind == 3 || e.place < 0) continue;  // gate posts (their +0x32 is never written) and free hazards
        const ObjectRecord& r = w.pools.rec(kPoolGatePosts, e.k);
        const int shift = e.extent / 2;
        if (r.x - shift != e.x || r.y - shift != e.y || w.pool8[static_cast<std::size_t>(e.k)].at(kAngle) != e.angle)
            return fail("member " + std::to_string(e.k));
    }
    if (w.categories[2] != t.word(0x933e)) return fail("blocks");
    // A raise writes the directory's block bytes (c07 and t5): +0xa2 and +0xa5 = the raised count.
    const DirRecord& d = w.records.front();
    if (w.categories[2] != t.picks[8] + t.picks[9] && (d.byte(nav::kDirBlocks) != t.dir[0xa2] || d.byte(nav::kDirBlockCount) != t.dir[0xa5]))
        return fail("raised block bytes");
    if (w.pools.allocated(kPoolGatePosts) != t.alloc[8] || w.pools.in_use(kPoolGatePosts) != t.in_use[8])
        return fail("pool 8");
    for (std::size_t off = 0x232; off <= 0x26e; ++off)
        if (off < t.dir.size() && w.records.front().byte(off) != t.dir[off]) return fail("directory byte " + std::to_string(off));
    return true;
}

// The places from every state the run's stream passes through between its seed and the end of
// the set-up: the one where seg9:0x4896 started must give B0's table.
void check_oracle_run(const std::string& name, std::uint16_t seed, int draws) {
    const auto dir = hd::run_dir(name);
    const auto t = dir.empty() ? std::nullopt : hd::read_table(dir / "table-B0.txt");
    if (!t) {
        note_skipped(name);
        return;
    }
    for (const hd::Entry& e : t->entries) REQUIRE((e.kind == 3 || e.place < 0 || e.kind == 1));  // block rings only
    is::shell::Rng stream;
    stream.srand(seed);
    std::vector<int> found;
    std::string why_first;
    for (int n = 0; n <= draws; ++n) {
        World w;
        world_from_b0(w, *t);
        is::shell::Rng rng;
        rng.set_state(stream.state());
        make_special_places(w, rng);
        std::string why;
        if (matches_b0(w, *t, why)) found.push_back(n);
        else if (n == 0) why_first = why;
        stream.rand();
    }
    INFO(name << ": from the seed itself the first difference is " << why_first);
    CHECK(found.size() == 1);
    if (!found.empty()) {
        const std::string where = name + ": B0's places come from the state " + std::to_string(found.front()) + " draws after the seed";
        MESSAGE(where);
    }
}

}  // namespace

TEST_CASE("special places against hazards-0002: b01, b05, c07, t5, rv4 from their seeds [ORACLE hazards-0002]") {
    check_oracle_run("b01", 0x181a, 372);  // one place of 5
    check_oracle_run("b05", 0xc0a9, 385);  // two places, two gates
    check_oracle_run("c07", 0x239f, 479);  // two places, blocks raised 10 -> 12
    check_oracle_run("t5", 0x9359, 682);   // three places, blocks raised 13 -> 15
    check_oracle_run("rv4", 0x704e, 821);  // 36 records, four gate posts
}

namespace {

// The place table of a dump saved and restored as a revisit does it.
void check_revisit(const std::string& name) {
    const auto dir = hd::run_dir(name);
    const auto b0 = dir.empty() ? std::nullopt : hd::read_table(dir / "table-B0.txt");
    const auto r1 = dir.empty() ? std::nullopt : hd::read_table(dir / "table-R1-B0.txt");
    const auto r2 = dir.empty() ? std::nullopt : hd::read_table(dir / "table-R2-B0.txt");
    if (!b0 || !r1 || !r2) {
        note_skipped(name);
        return;
    }
    INFO(name);
    World w;
    w.pools.set_allocated(kPoolGatePosts, b0->alloc[8]);
    for (std::size_t p = 0; p < 10; ++p) {
        const hd::Place& o = b0->places[p];
        w.places[p] = SpecialPlace{o.first, o.end, o.radius, o.icon, o.type, o.cx, o.cy, o.rate};
    }
    for (const hd::Table* next : {&*r1, &*r2}) {
        save_places(w, b0->word(0x9344));
        w.places = {};
        restore_places(w);
        CHECK(w.place_count == next->word(0x9344));
        for (std::size_t p = 0; p < 10; ++p) {
            const hd::Place& o = next->places[p];
            check_place(w, static_cast<int>(p), o.first, o.end, o.radius, o.icon, o.type, o.cx, o.cy, o.rate);
            CHECK(o.radius % 80 == 0);
        }
    }
}

}  // namespace

TEST_CASE("special places against hazards-0002: revisits round the radii down to 80 once [ORACLE hazards-0002]") {
    check_revisit("rv1");  // 1856 -> 1840, 2120 -> 2080
    check_revisit("rv2");  // 2168 -> 2160, 2264 -> 2240
    check_revisit("rv4");  // 2536 -> 2480
}

namespace {

class NoIcons : public IconReader {
public:
    int count(const std::string&) override { return 0; }
    std::optional<is::fmt::IconCell> cell(const std::string&, int) override { return std::nullopt; }
};

// The revisit's placement seg9:0x10d4 (setup.h place_gates) from the directory record the wave
// left (D): every record past the gate posts moves by -extent/2 on each axis from where the
// first placement left it, the gate posts stay [BYTES seg9:0x1813-0x1829 seg9:0x1d48-0x1d8c].
void check_corner_shift(const std::string& name) {
    const auto dir = hd::run_dir(name);
    const auto b0 = dir.empty() ? std::nullopt : hd::read_table(dir / "table-B0.txt");
    const auto d = dir.empty() ? std::nullopt : hd::read_table(dir / "table-D.txt");
    const auto r1 = dir.empty() ? std::nullopt : hd::read_table(dir / "table-R1-B0.txt");
    if (!b0 || !d || !r1 || d->dir.size() != kDirRecordSize) {
        note_skipped(name);
        return;
    }
    INFO(name);
    World w;
    fill_hazard_classes(w.classes);
    for (int c = 0; c < 13; ++c) {  // the cell sizes the image builder wrote (+8, +9)
        w.classes[static_cast<std::size_t>(c)].cell_side = static_cast<std::int8_t>(r1->class_row_byte(c, 8));
        w.classes[static_cast<std::size_t>(c)].cell_gap = static_cast<std::int8_t>(r1->class_row_byte(c, 9));
    }
    w.added = 0;
    w.kind = r1->word(0x9320);
    w.gates = r1->word(0x9318);
    w.hazard_class = {r1->picks[0], r1->picks[1]};
    w.gun_counts = {r1->picks[6], r1->picks[7]};
    w.block_counts = {r1->picks[8], r1->picks[9]};
    w.block_classes = {r1->picks[10], r1->picks[11]};
    w.categories[2] = r1->word(0x933e);
    w.categories[4] = r1->word(0x9342);
    w.pools.resize(kPoolGatePosts, b0->alloc[8]);
    w.pools.set_in_use(kPoolGatePosts, r1->in_use[8]);
    w.pools.resize(kPoolGateCentres, static_cast<std::int16_t>(2 * w.gates));
    w.pools.resize(kPoolIcons, 8);
    w.record = 0;
    std::copy(d->dir.begin(), d->dir.end(), w.dir().b.begin());
    restore_places(w);
    is::nav::MemFs fs;
    is::nav::Walker walker{fs};
    NoIcons icons;
    is::shell::Rng rng;
    SetupHost h{rng, walker, icons};
    place_gates(w, h);
    int moved = 0;
    for (const hd::Entry& e : r1->entries) {
        const hd::Entry* first = nullptr;
        for (const hd::Entry& f : b0->entries)
            if (f.k == e.k) first = &f;
        REQUIRE(first != nullptr);
        const ObjectRecord& r = w.pools.rec(kPoolGatePosts, e.k);
        INFO("record " << e.k);
        CHECK(r.x == e.x);
        CHECK(r.y == e.y);
        if (e.kind != 3) {
            CHECK(e.x == first->x - e.extent / 2);
            ++moved;
        }
    }
    CHECK(moved > 0);
    for (std::size_t off = 0; off < 4 * r1->entries.size(); ++off) CHECK(w.dir().byte(off) == r1->dir[off]);
}

}  // namespace

TEST_CASE("the revisit's placement moves every hazard by -extent/2 [ORACLE hazards-0002]") {
    check_corner_shift("rv1");  // -136 for 26 records
    check_corner_shift("rv2");
    check_corner_shift("rv4");  // the gun turret -104
}

namespace {

struct Sample {
    int member = 0, x = 0, y = 0;
};

std::vector<Sample> read_formation(const std::filesystem::path& csv) {
    std::vector<Sample> out;
    std::ifstream f(csv);
    std::string line;
    std::getline(f, line);  // header
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string t, place, member, x, y;
        if (!std::getline(in, t, ',') || !std::getline(in, place, ',') || !std::getline(in, member, ',') ||
            !std::getline(in, x, ',') || !std::getline(in, y, ','))
            continue;
        out.push_back(Sample{std::atoi(member.c_str()), std::atoi(x.c_str()), std::atoi(y.c_str())});
    }
    return out;
}

// From B0 (angles as placed), each mover call gives the members' next positions; every change
// the 20 ms watchers saw must appear in that sequence, in order (hazards-0002 "The formation in
// motion": a position every 40 ms, 20 angle units a second per rate unit).
void check_formation(const std::string& name) {
    const auto dir = hd::run_dir(name);
    const auto b0 = dir.empty() ? std::nullopt : hd::read_table(dir / "table-B0.txt");
    if (!b0) {
        note_skipped(name);
        return;
    }
    const std::vector<Sample> seen = read_formation(dir / "formation.csv");
    REQUIRE(!seen.empty());
    INFO(name);
    World w;
    w.place_count = b0->word(0x9344);
    for (std::size_t p = 0; p < 10; ++p) {
        const hd::Place& o = b0->places[p];
        w.places[p] = SpecialPlace{o.first, o.end, o.radius, o.icon, o.type, o.cx, o.cy, o.rate};
    }
    w.pools.resize(kPoolGatePosts, b0->alloc[8]);
    std::vector<std::vector<std::pair<int, int>>> path(static_cast<std::size_t>(kPool8Max));
    for (const hd::Entry& e : b0->entries) {  // the positions as placed, before the first call
        w.pool8[static_cast<std::size_t>(e.k)].at(kAngle) = static_cast<std::int16_t>(e.angle);
        w.pools.rec(kPoolGatePosts, e.k).x = static_cast<std::int16_t>(e.x);
        w.pools.rec(kPoolGatePosts, e.k).y = static_cast<std::int16_t>(e.y);
        path[static_cast<std::size_t>(e.k)].emplace_back(e.x, e.y);
    }
    constexpr int kCalls = 1700;  // 68 s of calls every 40 ms
    for (int call = 0; call < kCalls; ++call) {
        move_places(w);
        for (int k = 0; k < w.pools.records(kPoolGatePosts) && k < kPool8Max; ++k) {
            const ObjectRecord& r = w.pools.rec(kPoolGatePosts, k);
            auto& p = path[static_cast<std::size_t>(k)];
            if (p.empty() || p.back() != std::make_pair(static_cast<int>(r.x), static_cast<int>(r.y))) p.emplace_back(r.x, r.y);
        }
    }
    std::vector<std::size_t> at(static_cast<std::size_t>(kPool8Max), 0);
    int matched = 0;
    for (const Sample& s : seen) {
        REQUIRE(s.member >= 0);
        REQUIRE(s.member < kPool8Max);
        const auto& p = path[static_cast<std::size_t>(s.member)];
        std::size_t& i = at[static_cast<std::size_t>(s.member)];
        while (i < p.size() && p[i] != std::make_pair(s.x, s.y)) ++i;
        if (i == p.size()) break;
        ++matched;
    }
    const std::string result = name + ": " + std::to_string(matched) + " of " + std::to_string(seen.size()) + " watched positions in the port's sequence";
    MESSAGE(result);
    CHECK(matched == static_cast<int>(seen.size()));
}

}  // namespace

TEST_CASE("formation mover against hazards-0002: m1, m2, m3 in motion [ORACLE hazards-0002]") {
    check_formation("m1");  // rate -2
    check_formation("m2");  // rate -5
    check_formation("m3");  // rate 6
}
