// The damage drop of the cloak and of the shield in the ship mover, seg13:0x3e3-0x4a9 (src/world/flight.cpp
// drop_systems_and_think): on a think frame a ship whose fourth system w is below 50 loses the
// one that is up when rand() % (2w + 1) is 0. The numbers are worked from the listing.
#include <cstdint>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/flight.h"
#include "world/input.h"

using namespace is::world;

namespace {

struct DropHost final : FlightHost {
    std::vector<int> cloaks, shields, thinks;
    std::vector<std::uint32_t> notices;
    std::int16_t toggled = 1;  // what seg11:0x4c72 and seg11:0x4b00 return
    std::int16_t cloak_toggle(int ship) override { return cloaks.push_back(ship), toggled; }
    std::int16_t shield_toggle(int ship) override { return shields.push_back(ship), toggled; }
    void strategy_notice(std::uint32_t ids) override { notices.push_back(ids); }
    void think(int ship) override { thinks.push_back(ship); }
};

// The player's ship alone on the screen in Action mode, at rest and whole but for its fourth system, at
// Detail 0, where it thinks on every fifth step of the cycle DGROUP:0x134e.
struct Rig {
    Pools pools;
    ShipTable ships{};
    WaveGlobals g;
    KeyLatch keys;
    DropHost host;
    is::shell::Rng rng;
    PlayMode play_mode = PlayMode::kAction;
    RaceState race;
    FlightCtx c{pools, ships, g, keys, host, rng, play_mode, race};

    explicit Rig(std::int16_t special_health) {
        rng.set_state(12345);
        g.now = 100000;
        g.player = 0;
        g.last_ship = 0;
        g.detail = 0;
        ShipRecord& s = ships[0];
        s.alive = 1;
        s.engine_health = 100;
        s.gun_health = 100;
        s.thruster_health = 100;
        s.special_health = special_health;
        s.roster_index = -1;
        s.thrust_mult = 1;
        s.has_flame = 1;
        s.has_cloak = 1;
        s.has_shield = 1;
        ObjectRecord& o = pools.rec(kPoolShips, 0);
        o.mass = 50;
        o.on_screen = 1;
    }
    ShipRecord& s() { return ships[0]; }
    // One frame of the mover at step `cycle` of DGROUP:0x134e; how many numbers it drew.
    int frame(std::int16_t cycle = 5) {
        const std::uint32_t before = rng.state();
        g.think_cycle = static_cast<std::int16_t>(cycle - 1);  // the mover adds 1 first
        move_ships(c);
        is::shell::Rng r;
        r.set_state(before);
        int n = 0;
        while (r.state() != rng.state() && n < 100) ++n, r.rand();
        return n;
    }
};

}  // namespace

TEST_CASE("damage drop: a dead fourth system drops the cloak at the first think frame, with one rand()") {
    Rig r(0);
    r.s().cloaked = 1;
    CHECK(r.frame() == 1);  // rand() % 1 = 0 [BYTES seg13:0x449-0x45a]
    CHECK(r.host.cloaks == std::vector<int>{0});
    CHECK(r.host.shields.empty());
    // Strings 1033 and 1047, "Uncloaking " and "Due To System Damage." [BYTES seg13:0x4a3].
    CHECK(r.host.notices == std::vector<std::uint32_t>{0x04090417u});
}

TEST_CASE("damage drop: the shield's drop prints the cloak's notice, as the original does") {
    Rig r(0);
    r.s().shielded = 1;
    CHECK(r.frame() == 1);
    CHECK(r.host.shields == std::vector<int>{0});
    CHECK(r.host.cloaks.empty());
    CHECK(r.host.notices == std::vector<std::uint32_t>{0x04090417u});
}

TEST_CASE("damage drop: with both up only the cloak is asked") {
    Rig r(0);
    r.s().cloaked = 1;
    r.s().shielded = 1;
    CHECK(r.frame() == 1);  // [BYTES seg13:0x439-0x43e seg13:0x464]
    CHECK(r.host.cloaks.size() == 1);
    CHECK(r.host.shields.empty());
}

TEST_CASE("damage drop: a system at 50, a ship with neither up and a frame between two thinks draw nothing") {
    Rig whole(50);  // `jge` [BYTES seg13:0x440-0x445]
    whole.s().cloaked = 1;
    CHECK(whole.frame() == 0);
    whole.s().cloaked = 0;
    whole.s().shielded = 1;
    CHECK(whole.frame() == 0);
    CHECK(whole.host.cloaks.empty());
    CHECK(whole.host.shields.empty());
    Rig bare(0);
    CHECK(bare.frame() == 0);
    Rig between(0);
    between.s().cloaked = 1;
    CHECK(between.frame(6) == 0);  // 6 % 5 and 6 % 18 [BYTES seg13:0x3e3-0x429]
    CHECK(between.host.cloaks.empty());
}

TEST_CASE("damage drop: at 49 it is one frame in 99") {
    Rig r(49);
    r.s().cloaked = 1;
    int drops = 0;
    is::shell::Rng same;
    same.set_state(12345);
    for (int k = 0; k < 2000; ++k) {
        CHECK(r.frame() == 1);
        if (same.rand() % 99 == 0) ++drops;
    }
    CHECK(drops > 0);
    CHECK(static_cast<int>(r.host.cloaks.size()) == drops);
}

TEST_CASE("damage drop: a refused toggle and another ship's give no notice") {
    Rig refused(0);
    refused.s().cloaked = 1;
    refused.host.toggled = 0;  // seg11:0x4c72 returned 0 [BYTES seg13:0x497-0x499]
    CHECK(refused.frame() == 1);
    CHECK(refused.host.cloaks.size() == 1);
    CHECK(refused.host.notices.empty());
    Rig other(0);
    other.g.player = 1;  // ship 0 is a computer ship [BYTES seg13:0x49b-0x4a1]
    other.s().cloaked = 1;
    CHECK(other.frame() == 1);
    CHECK(other.host.cloaks == std::vector<int>{0});
    CHECK(other.host.notices.empty());
    CHECK(other.host.thinks == std::vector<int>{0});  // and it thinks right after [BYTES seg13:0x4d0-0x4d3]
}
