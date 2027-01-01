// The three marks of a design (src/world/design_marks.h), by which a race's and a duel's computer ships are picked:
// against the values worked from the listing for five designs of the game and their range over all of them (skipped
// without the game's files), and with the divisors a Ship Factory design can make 0. Portable.
#include "world/design_marks.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "doctest.h"
#include "formats/ships.h"
#include "roster_fakes.h"

using namespace is::world;
using namespace is::test;

namespace {

is::fmt::ShipRecord a_design(int fuel, int thruster, int armor) {
    is::fmt::ShipRecord s;
    s.fuel_tank = static_cast<std::uint8_t>(fuel);
    s.thruster = static_cast<std::uint8_t>(thruster);
    s.armor = static_cast<std::uint8_t>(armor);
    return s;
}

is::fmt::BodyRecord a_body(int strength, int drag) {
    is::fmt::BodyRecord b;
    b.strength_base = static_cast<std::int8_t>(strength);
    b.byte_1c = static_cast<std::int8_t>(drag);
    return b;
}

}  // namespace

TEST_CASE("design marks: the arithmetic [BYTES seg14:0x26f6-0x278d seg14:0x28d1-0x29c5]") {
    // mass = 10·24·(34/4 + 100)/100 = 259; (10·40 - 25)·10/(259 + 2·30) = 11; 5·40·345/25 = 2760; 259·34/360 = 24.
    const DesignMarks m = design_marks(a_design(30, 40, 34), a_body(24, 25));
    CHECK(m.acceleration == 11);
    CHECK(m.top_speed == 2760);
    CHECK(m.toughness == 24);
    // A design that hardly moves and breaks at once: the race reads the 0, the other two are 1 at least.
    const DesignMarks slow = design_marks(a_design(100, 0, 0), a_body(10, 20));
    CHECK(slow.acceleration == 0);  // -200/300
    CHECK(slow.top_speed == 1);
    CHECK(slow.toughness == 1);
}

TEST_CASE("design marks: a divisor of 0 [DESIGN ADR 0016 decision 4]") {
    const DesignMarks m = design_marks(a_design(0, 40, 34), a_body(0, 0));
    CHECK(m.acceleration == 0);
    CHECK(m.top_speed == 1);
    CHECK(m.toughness == 1);
}

TEST_CASE("design marks: the game's designs") {
    FakeHost h;
    if (!load_master(h)) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    const auto marks = [&h](std::size_t v) {
        const is::fmt::ShipRecord& s = h.shp.records.at(v);
        return design_marks(s, h.bod.records.at(s.body));
    };
    struct Known {
        std::size_t design = 0;
        const char* name = nullptr;
        int acceleration = 0, top_speed = 0, toughness = 0;
    };
    for (const Known& k : {Known{1, "TRANSFORMER", 11, 2829, 24}, Known{8, "EAGLE", 9, 1791, 10}, Known{45, "VIPER", 14, 4504, 24},
                           Known{59, "SKY TALON", 14, 3967, 24}, Known{109, "BLUE SHARK", 12, 3375, 24}}) {
        INFO(k.name);
        REQUIRE(h.shp.records.at(k.design).name == k.name);
        const DesignMarks m = marks(k.design);
        CHECK(m.acceleration == k.acceleration);
        CHECK(m.top_speed == k.top_speed);
        CHECK(m.toughness == k.toughness);
    }
    DesignMarks least = marks(1), most = marks(1);
    for (std::size_t v = 0; v < h.shp.records.size(); ++v) {
        if (h.shp.records[v].name.empty()) continue;
        const DesignMarks m = marks(v);
        least.acceleration = std::min(least.acceleration, m.acceleration), most.acceleration = std::max(most.acceleration, m.acceleration);
        least.top_speed = std::min(least.top_speed, m.top_speed), most.top_speed = std::max(most.top_speed, m.top_speed);
        least.toughness = std::min(least.toughness, m.toughness), most.toughness = std::max(most.toughness, m.toughness);
    }
    CHECK(least.acceleration == 4);
    CHECK(most.acceleration == 28);
    CHECK(least.top_speed == 958);
    CHECK(most.top_speed == 5175);
    CHECK(least.toughness == 5);
    CHECK(most.toughness == 77);
}
