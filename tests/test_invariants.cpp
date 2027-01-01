// The World's invariants (src/world/invariants.h): each one fires on a wave broken by hand in exactly
// its way and names itself, the record and the value; none fires on a wave that is whole, nor on the
// original's own memory as the runs of oracle/digests/setup-0001.md recorded it (skipped without
// work/oracle/setup-0001). The waves that other tests replay from recordings are checked there, at
// every frame they fly (test_world_chain.cpp) and after each load (test_world_hazard_replay.cpp).
// Portable.
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "doctest.h"
#include "hazard_dump.h"
#include "invariant_check.h"
#include "shell/rng.h"
#include "world/callin.h"
#include "world/collide.h"
#include "world/defenders.h"
#include "world/invariants.h"
#include "world/missile.h"
#include "world/world.h"
#include "world_from_dump.h"

using namespace is::world;
namespace fs = std::filesystem;
namespace hd = is::test::hazard_dump;

namespace {

struct Routines {
    std::uint32_t damage = 0, radar = 0, destroy = 0;
};
Routines routines_of(int pool) {
    switch (pool) {
    case kPoolIcons: return {kDamageIcon, kRadarDot, 0};
    case kPoolDefenders: return {kDamagePool2, kRadarSmall, 0};
    case kPoolRocks: return {kDamageRock, kRadarBig, 0};
    case kPool4: return {kDamagePool4, kRadarBig, kDestroyPickup};
    case kPool5: return {kDamagePool5, kRadarSmall, 0};
    case kPool7: return {kDamagePool7, kRadarShip, kDestroyGeneric};
    case kPoolGateCentres: return {};
    case kPoolShips: return {kDamageShip, kRadarShip, kDestroyShip};
    default: return {kDamageGeneric, kRadarSmall, kDestroyGeneric};
    }
}

// A wave with everything in it: eight ships, all pools in use, one tether that holds a fuel tank and
// one whose hook flies, fireballs and smoke, a full roster.
struct FullWave {
    World w;

    FullWave() {
        constexpr std::array<std::int16_t, kStartupPools> kRecords = {8, 4, 16, 60, 17, 3, 4, 1, 40, 9, 3, 3, 8, 0, 8};
        w.pool2_units = 2;
        for (int pool = 0; pool < kStartupPools; ++pool) {
            w.pools.resize(pool, kRecords[is::ix(pool)]);
            w.pools.set_in_use(pool, kRecords[is::ix(pool)]);
            for (int i = 0; i < w.pools.in_use(pool); ++i) {
                ObjectRecord& o = w.pools.rec(pool, i);
                const Routines r = routines_of(pool);
                o.on_damage.set(r.damage);
                o.radar_draw.set(r.radar);
                o.on_destroy.set(r.destroy);
                o.held_pool = o.owner_pool = -1;
                o.mass = 300;
                o.x = static_cast<std::int16_t>(400 * i);
                o.y = 12800;
            }
        }
        w.W = 1000, w.H = 700, w.shift = 3;
        w.play_rect = rect16(68, 78, 932, 600);
        w.last_ship = kShipCount - 1;
        w.roster.resize(is::ix(kRosterMaxIndex + 1));
        for (int i = 0; i < kShipCount; ++i) {
            ShipRecord& s = w.ship(i);
            s.engine_health = s.gun_health = s.thruster_health = s.special_health = 100;
            s.design_index = static_cast<std::int16_t>(i);
            s.roster_index = static_cast<std::int16_t>(i == 7 ? -1 : 5 * i);  // the last one is an Enforcer
            w.ship_object(i).frame = static_cast<std::int16_t>(2 * i);
        }
        w.player = 1;
        w.player_roster = 5;
        tie(0, 1, kPool4, 2);
        tie(1, 2, kPool10, 1);
        clear_effects(w.effects);
        for (const int k : {0, 1, 30}) w.effects[is::ix(k)].frame = 3;
        w.effect_count = 3;
        w.last_effect = 30;
        w.smoke[4].counter = 7;
        w.smoke[19].counter = 0;
        w.smoke_count = 2;
        w.gates = 4;
        w.icons_b = 8;
        w.record = 0;
        w.records.resize(1);
    }
    // Slot k: ship `holder` holds record (pool, rec).
    void tie(int k, int holder, int pool, int rec) {
        LinkSlot& l = w.links[is::ix(k)];
        l.pool_a = static_cast<std::int16_t>(pool);
        l.rec_a = static_cast<std::int16_t>(rec);
        l.pool_b = kPoolShips;
        l.rec_b = static_cast<std::int16_t>(holder);
        w.ship_object(holder).held_pool = l.pool_a;
        w.ship_object(holder).held_rec = l.rec_a;
        ObjectRecord& held = w.pools.rec(pool, rec);
        held.owner_pool = l.pool_b;
        held.owner_rec = l.rec_b;
        held.held_slot = static_cast<std::int8_t>(k);
    }
};

// One way to break the full wave, and what the breach must say.
struct Broken {
    const char* name = "";
    int pool = -1, rec = -1;
    const char* what = "";
    std::function<void(World&)> act;
};

void check_broken(const std::vector<Broken>& ways) {
    for (const Broken& way : ways) {
        INFO(way.name, ": ", way.what);
        FullWave f;
        REQUIRE_FALSE(first_breach(f.w, true));
        way.act(f.w);
        const std::optional<Breach> b = first_breach(f.w, true);
        REQUIRE(b);
        CHECK(std::string(b->name) == way.name);
        CHECK(b->pool == way.pool);
        CHECK(b->rec == way.rec);
        CHECK(b->what == way.what);
    }
}

}  // namespace

TEST_CASE("invariants: a fresh World and a full wave break none") {
    const World fresh;
    is::test::check_invariants(fresh, false);
    const FullWave full;
    is::test::check_invariants(full.w, true);
    is::test::check_invariants(full.w, false);
}

TEST_CASE("invariants: the pools' counts, roles and storage") {
    check_broken({
        {"pool-storage", -1, -1, "DGROUP:0x92f2 is 61, outside 0 ... 60", [](World& w) { w.pools.set_allocated(kPoolRocks, 61); }},
        {"pool-storage", -1, -1, "DGROUP:0x92fe is -1, outside 0 ... 9", [](World& w) { w.pools.set_allocated(kPool9, -1); }},
        {"pool-storage", -1, -1, "DGROUP:0x92f0 is 24, not 8 x DGROUP:0x932e = 16", [](World& w) { w.pools.set_allocated(kPoolDefenders, 24); }},
        {"pool-in-use", -1, -1, "DGROUP:0x9410 is 4, outside 0 ... 3", [](World& w) { w.pools.set_in_use(kPool5, 4); }},
        {"pool-in-use", -1, -1, "DGROUP:0x9406 is -1, outside 0 ... 8", [](World& w) { w.pools.set_in_use(kPoolIcons, -1); }},
        // Below the block, above the allocated count.
        {"pool-in-use", -1, -1, "DGROUP:0x9416 is 40, outside 0 ... 39", [](World& w) { w.pools.set_allocated(kPoolGatePosts, 39); }},
        {"pool-roles", -1, -1, "DGROUP:0x9324 is 20, outside 14 ... 14", [](World& w) { w.roles = inner_demon_roles(); }},
        {"pool-roles", -1, -1, "DGROUP:0x9326 is 2, outside 0 ... 1", [](World& w) { w.roles.radar_first = 2; }},
        {"pool-roles", -1, -1, "DGROUP:0x9328 is 3, outside 5 ... 5", [](World& w) { w.roles.pool5 = kPoolRocks; }},
        {"pool-roles", -1, -1, "DGROUP:0x934a is 0, outside 3 ... 3", [](World& w) { w.roles.rocks = 0; }},
    });
}

TEST_CASE("invariants: pool 2's count may stand above its block, for the units that made it [BYTES seg9:0x5e64-0x5ee4]") {
    FullWave f;
    f.w.pool2_units = 5;
    f.w.pools.set_allocated(kPoolDefenders, 40);  // the block holds 16
    is::test::check_invariants(f.w, true);
    f.w.pools.set_in_use(kPoolDefenders, 17);
    const std::optional<Breach> b = first_breach(f.w, true);
    REQUIRE(b);
    CHECK(breach_text(*b) == "pool-in-use: DGROUP:0x940a is 17, outside 0 ... 16");
}

TEST_CASE("invariants: the ships and their records") {
    check_broken({
        {"ship-count", -1, -1, "DGROUP:0x9316 is 8, outside 0 ... 7", [](World& w) { w.last_ship = 8; }},
        {"ship-count", -1, -1, "DGROUP:0x9316 is -1, outside 0 ... 7", [](World& w) { w.last_ship = -1; }},
        {"ship-count", -1, -1, "DGROUP:0x9422 is 8, not DGROUP:0x9316 + 1 = 7", [](World& w) { w.last_ship = 6; }},
        {"ship-count", -1, -1, "DGROUP:0x9646 is 8, outside 0 ... 7", [](World& w) { w.player = 8; }},
        {"ship-systems", kPoolShips, 0, "ship word +0x26 is 102, outside 0 ... 101", [](World& w) { w.ship(0).engine_health = 102; }},
        {"ship-systems", kPoolShips, 7, "ship word +0x28 is -1, outside 0 ... 101", [](World& w) { w.ship(7).gun_health = -1; }},
        {"ship-systems", kPoolShips, 2, "ship word +0x2a is -3, outside 0 ... 101", [](World& w) { w.ship(2).thruster_health = -3; }},
        {"ship-systems", kPoolShips, 3, "ship word +0x2c is 200, outside 0 ... 101", [](World& w) { w.ship(3).special_health = 200; }},
        {"ship-heading", kPoolShips, 4, "object word +0x28 is 16, outside 0 ... 15", [](World& w) { w.ship_object(4).frame = 16; }},
        {"ship-heading", kPoolShips, 5, "object word +0x28 is -1, outside 0 ... 15", [](World& w) { w.ship_object(5).frame = -1; }},
        {"ship-mass", kPoolShips, 6, "object word +0x44 is 0, no mass of a ship", [](World& w) { w.ship_object(6).mass = 0; }},
        {"ship-mass", kPoolShips, 0, "object word +0x44 is -20, no mass of a ship", [](World& w) { w.ship_object(0).mass = -20; }},
        {"ship-indices", kPoolShips, 3, "ship word +0x4e is 8, outside 0 ... 7", [](World& w) { w.ship(3).design_index = 8; }},
        {"ship-indices", kPoolShips, 6, "ship word +0xd6 is 40, outside -1 ... 39", [](World& w) { w.ship(6).roster_index = 40; }},
        {"ship-indices", kPoolShips, 1, "DGROUP:0x931c is 0, the player's ship word +0xd6 5", [](World& w) { w.player_roster = 0; }},
        {"order-word", kPoolShips, 2, "ship word +0x52 is 15, no order", [](World& w) { w.ship(2).order = 0x0f; }},
        {"order-word", kPoolShips, 7, "ship word +0x52 is -2, no order", [](World& w) { w.ship(7).order = -2; }},
        {"order-word", kPoolShips, 0, "ship word +0x52 is 24, no order", [](World& w) { w.ship(0).order = 0x18; }},
        {"roster-size", -1, -1, "DGROUP:0x931a is 40, outside -1 ... 39", [](World& w) { w.roster.emplace_back(); }},
    });
}

TEST_CASE("invariants: what a ship may be") {
    FullWave f;
    World& w = f.w;
    for (const std::int16_t order : {-1, 0, 1, 7, 14, 0x14, 0x17, 0x3e}) {
        CAPTURE(order);
        w.ship(3).order = order;
        is::test::check_invariants(w, true);
    }
    w.ship(4).engine_health = 0;
    w.ship(4).gun_health = 101;                 // the ambulance's repair of an odd value
    w.ship_object(5).state = 1;                 // out of play: its heading and its mass are not read
    w.ship_object(5).mass = 0;
    w.ship_object(5).frame = 99;
    w.player = 7;                               // a perspective shift to a ship without a roster record
    w.player_roster = -1;
    is::test::check_invariants(w, true);
}

TEST_CASE("invariants: the tethers") {
    check_broken({
        {"link-slots", kPool10, 0, "DGROUP:0x65cc is -1 and DGROUP:0x65d0 is 14, one end free and one taken", [](World& w) { w.links[0].pool_a = -1; }},
        {"link-slots", kPool10, 2, "DGROUP:0x660c is 3 and DGROUP:0x6610 is -1, one end free and one taken", [](World& w) { w.links[2].pool_a = 3; }},
        {"link-slots", kPool10, 1, "the hook in flight of slot 1 is record 0", [](World& w) { w.links[1].rec_a = 0; }},
        {"link-slots", kPool10, 1, "DGROUP:0x65f0 names the holder (14, 8), which no pool has", [](World& w) { w.links[1].rec_b = 8; }},
        {"link-slots", kPool10, 0, "DGROUP:0x65d0 names the holder (21, 1), which no pool has", [](World& w) { w.links[0].pool_b = 21; }},
        {"link-slots", kPoolShips, 1, "the holder of slot 0 holds (-1, 2) in object word +0x36, the slot (4, 2)", [](World& w) { w.ship_object(1).held_pool = -1; }},
        {"link-slots", kPoolShips, 2, "the holder of slot 1 holds (10, 2) in object word +0x36, the slot (10, 1)", [](World& w) { w.ship_object(2).held_rec = 2; }},
        // A second slot with the holder of the first.
        {"link-slots", kPoolShips, 1, "the holder of slot 2 holds (4, 2) in object word +0x36, the slot (3, 9)", [](World& w) {
             w.links[2].pool_a = 3;
             w.links[2].rec_a = 9;
             w.links[2].pool_b = kPoolShips;
             w.links[2].rec_b = 1;
         }},
    });
}

TEST_CASE("invariants: the tethers from the held object's side") {
    check_broken({
        {"held-ends", kPool4, 2, "the object that slot 0 holds has the holder (-1, 1) in object word +0x32, the slot (14, 1)", [](World& w) { w.pools.rec(kPool4, 2).owner_pool = -1; }},
        {"held-ends", kPool10, 1, "the object that slot 1 holds has the holder (14, 5) in object word +0x32, the slot (14, 2)", [](World& w) { w.pools.rec(kPool10, 1).owner_rec = 5; }},
        {"held-ends", kPool10, 0, "DGROUP:0x65cc names the held object (4, 40), which no pool has", [](World& w) { w.links[0].rec_a = w.ship_object(1).held_rec = 40; }},
        {"held-ends", kPool4, 2, "held by (14, 1) in slot 2, which does not hold it", [](World& w) { w.pools.rec(kPool4, 2).held_slot = 2; }},
        {"held-ends", kPool4, 2, "held by (14, 1) in slot -1, which does not hold it", [](World& w) { w.pools.rec(kPool4, 2).held_slot = -1; }},
        // Towed by a rope that nobody holds: a ship that was never set up, whose words are 0.
        {"held-ends", kPoolShips, 4, "held by (0, 0) in slot 0, which does not hold it", [](World& w) {
             w.ship_object(4) = ObjectRecord{};
             w.ship_object(4).held_pool = -1;
         }},
        {"held-ends", kPool10, 2, "held by (14, 3) in slot 2, which does not hold it", [](World& w) {
             w.pools.rec(kPool10, 2).owner_pool = kPoolShips;
             w.pools.rec(kPool10, 2).owner_rec = 3;
         }},
    });
    FullWave f;
    f.w.pools.rec(kPool10, 2).owner_pool = kPoolShips;  // a hook that has missed keeps its words
    f.w.pools.rec(kPool10, 2).state = 1;
    is::test::check_invariants(f.w, true);
}

TEST_CASE(
    "invariants: a call-in into a full wave brings the last ship in again, whose rope keeps its slot [BYTES "
    "seg14:0x797-0x79b seg14:0xb66-0xb73 seg13:0xb498 seg13:0xb4a7]") {
    struct FullWaveHost final : CallInHost {  // seg14:0x0 adds no ship: build_roster leaves the count
        is::shell::Rng numbers;
        is::shell::Rng& rng() override { return numbers; }
        std::int16_t team(int design) override { return static_cast<std::int16_t>(design == 0 ? 2 : 1); }
    };
    constexpr int kLast = kShipCount - 1;
    for (const bool holds : {true, false}) {  // the last ship holds a rock, or ship 3 has it in tow
        CAPTURE(holds);
        FullWave f;
        f.w.detail = 5;  // the call-in's limit: Detail + 3 ships besides the first [BYTES seg13:0xaeae-0xaeb8]
        f.w.ship(0).called_for = -1;
        if (holds)
            f.tie(2, kLast, kPoolRocks, 9);
        else
            f.tie(2, 3, kPoolShips, kLast);
        is::test::check_invariants(f.w, true);
        const LinkSlot before = f.w.links[2];
        FullWaveHost host;
        REQUIRE(call_in_request(f.w, host, 0, kCallInHelp, -1) == 2);
        CHECK(f.w.last_ship == kLast);
        CHECK(f.w.ship_object(kLast).held_pool == -1);
        CHECK(f.w.ship_object(kLast).owner_pool == -1);
        CHECK(f.w.links[2].pool_a == before.pool_a);
        CHECK(f.w.links[2].pool_b == before.pool_b);
        is::test::check_invariants(f.w, true);
    }
}

TEST_CASE("invariants: the objects' routines") {
    check_broken({
        {"callbacks", kPoolRocks, 59, "object word +0x5e is seg0:0x0, no routine of that slot", [](World& w) { w.pools.rec(kPoolRocks, 59).on_damage.set(0); }},
        {"callbacks", kPoolIcons, 0, "object word +0x5e is seg12:0x274a, no routine of that slot", [](World& w) { w.pools.rec(kPoolIcons, 0).on_damage.set(kDestroyGeneric); }},
        {"callbacks", kPoolMissiles, 3, "object word +0x62 is seg0:0x0, no routine of that slot", [](World& w) { w.pools.rec(kPoolMissiles, 3).radar_draw.set(0); }},
        {"callbacks", kPoolShips, 2, "object word +0x66 is seg65535:0xffff, no routine of that slot", [](World& w) { w.pools.rec(kPoolShips, 2).on_destroy.set(0xffffffffu); }},
    });
    FullWave f;
    ObjectRecord& spent = f.w.pools.rec(kPoolMissiles, 1);
    spent = ObjectRecord{};
    spent.state = 1;  // out of play: nothing calls its routines
    is::test::check_invariants(f.w, true);
}

TEST_CASE("invariants: a rock or a virus that no longer wraps") {
    check_broken({
        {"positions", kPoolRocks, 7, "object word +0x4 is 27649, outside -10240 ... 27648", [](World& w) { w.pools.rec(kPoolRocks, 7).x = 27649; }},
        {"positions", kPoolRocks, 8, "object word +0x6 is -10241, outside -10240 ... 27648", [](World& w) { w.pools.rec(kPoolRocks, 8).y = -10241; }},
        {"positions", kPool9, 8, "object word +0x4 is -32768, outside -10240 ... 27648", [](World& w) { w.pools.rec(kPool9, 8).x = -32768; }},
    });
    FullWave f;
    World& w = f.w;
    w.pools.rec(kPoolRocks, 7).x = -1700;  // put back to a contact point over the edge, and not moved since
    is::test::check_invariants(w, true);
    // Put back to a contact at the parked screen point (-1000, -1000): the view's origin y 866, the point
    // y -979 at Size 2.
    w.pools.rec(kPoolRocks, 7).y = 866 - 979 * 4;
    is::test::check_invariants(w, true);
    w.pools.rec(kPoolRocks, 7).x = 30000;
    w.kind = kRaceWave;
    is::test::check_invariants(w, true);
    w.kind = 0;
    w.inner_demon = 1;
    is::test::check_invariants(w, true);
}

TEST_CASE("invariants: the single words and the counts of the tables") {
    check_broken({
        {"play-mode", -1, -1, "DGROUP:0x9134 is 5, outside 0 ... 4", [](World& w) { w.play_mode = play_mode_from_int(5); }},
        {"play-mode", -1, -1, "DGROUP:0x9134 is -1, outside 0 ... 4", [](World& w) { w.play_mode = play_mode_from_int(-1); }},
        // 1000 x 700 pixels, all of them the view at a shift of 3
        {"play-rectangle", -1, -1, "DGROUP:0x1d30 is -1, outside 0 ... 1000", [](World& w) { w.play_rect.l = -1; }},
        {"play-rectangle", -1, -1, "DGROUP:0x1d32 is 701, outside 0 ... 700", [](World& w) { w.play_rect.t = 701; }},
        {"play-rectangle", -1, -1, "DGROUP:0x1d34 is 1001, outside 0 ... 1000", [](World& w) { w.play_rect.r = 1001; }},
        {"play-rectangle", -1, -1, "DGROUP:0x1d36 is 701, outside 0 ... 700", [](World& w) { w.play_rect.b = 701; }},
        // 1920 x 1800 pixels at Size 0, of which the view is 1600 x 1600, with the rectangle of the whole area
        {"play-rectangle", -1, -1, "DGROUP:0x1d30 is 52, outside 160 ... 1760", [](World& w) {
             w.W = 1920, w.H = 1800, w.shift = 4;
             w.play_rect = rect16(52, 98, 1868, 1700);
         }},
        {"play-rectangle", -1, -1, "DGROUP:0x1d32 is 98, outside 100 ... 1700", [](World& w) {
             w.W = 1920, w.H = 1800, w.shift = 4;
             w.play_rect = rect16(212, 98, 1708, 1700);
         }},
        {"ambulance", -1, -1, "DGROUP:0x9e49 is 11, outside 0 ... 10", [](World& w) { w.amb_state = 11; }},
        {"ambulance", -1, -1, "DGROUP:0x952e is 8, outside -1 ... 7", [](World& w) { w.served_ship = 8; }},
        {"counts", -1, -1, "DGROUP:0x91fc is 9, outside 0 ... 8", [](World& w) { w.icons_b = 9; }},
        {"counts", -1, -1, "DGROUP:0x9434 is 45, outside 0 ... 44", [](World& w) { w.last_effect = 45; }},
        {"counts", -1, -1, "DGROUP:0x9318 is 5, outside 0 ... 4", [](World& w) { w.gates = 5; }},
        {"counts", -1, -1, "DGROUP:0x9416 is 81, outside 0 ... 80", [](World& w) {
             w.pools.resize(kPoolGatePosts, 81);
             w.pools.set_in_use(kPoolGatePosts, 81);
             for (int i = 0; i < 81; ++i) w.pools.rec(kPoolGatePosts, i) = w.pools.rec(kPoolGatePosts, 0);
         }},
        {"counts", -1, -1, "DGROUP:0x9412 is 11, outside 0 ... 10", [](World& w) {
             w.pools.resize(kPoolMissiles, 11);
             w.pools.set_in_use(kPoolMissiles, 11);
             for (int i = 0; i < 11; ++i) w.pools.rec(kPoolMissiles, i) = w.pools.rec(kPoolMissiles, 0);
         }},
        {"effect-count", -1, -1, "DGROUP:0x9430 is 2, below the 3 live entries of DGROUP:0x1e90", [](World& w) { w.effect_count = 2; }},
        {"smoke-count", -1, -1, "DGROUP:0x9456 is 3, not the 2 live records of DGROUP:0x58bc", [](World& w) { w.smoke_count = 3; }},
        {"smoke-count", -1, -1, "DGROUP:0x9456 is 2, not the 1 live records of DGROUP:0x58bc", [](World& w) { w.smoke[4].counter = -1; }},
        {"directory", -1, -1, "DGROUP:0x94a2 is 1, outside 0 ... 0", [](World& w) { w.record = 1; }},
        {"directory", -1, -1, "DGROUP:0x94a2 is 0, outside 0 ... -1", [](World& w) { w.records.clear(); }},
    });
}

TEST_CASE("invariants: an effect overwritten with no entry free leaves the count above the entries [BYTES seg7:0x2f6f]") {
    FullWave f;
    for (EffectEntry& e : f.w.effects) e.frame = 1;
    f.w.effect_count = 47;
    f.w.last_effect = 44;
    is::test::check_invariants(f.w, true);
}

TEST_CASE("invariants: outside a wave the conditions on its objects are left out") {
    FullWave f;
    World& w = f.w;
    w.last_ship = 20;
    w.links[0].pool_a = -1;
    w.pools.rec(kPoolRocks, 0).on_damage.set(0);
    w.ship(0).engine_health = -5;
    w.ship_object(0).frame = 40;
    w.roster.clear();
    w.pools.rec(kPoolRocks, 1).x = 32000;
    w.effect_count = w.smoke_count = 0;
    w.ship(1).order = 99;
    w.records.clear();
    CHECK(first_breach(w, true));
    is::test::check_invariants(w, false);
    w.play_mode = play_mode_from_int(9);
    const std::optional<Breach> b = first_breach(w, false);
    REQUIRE(b);
    CHECK(std::string(b->name) == "play-mode");
}

TEST_CASE("invariants: of two breaches the first of the list is told, as one line") {
    FullWave f;
    f.w.ship(2).thruster_health = -3;
    f.w.ship(2).order = 99;
    f.w.play_mode = play_mode_from_int(7);
    std::optional<Breach> b = first_breach(f.w, true);
    REQUIRE(b);
    CHECK(breach_text(*b) == "ship-systems: pool 14 record 2: ship word +0x2a is -3, outside 0 ... 101");
    f.w.ship(2).thruster_health = 0;
    b = first_breach(f.w, true);
    REQUIRE(b);
    CHECK(breach_text(*b) == "play-mode: DGROUP:0x9134 is 7, outside 0 ... 4");
}

// ---------------------------------------------------------------- the original's memory

namespace {

// The port's constant for a routine whose far pointer the original's record holds: the offsets tell
// them apart, and the selector is the process's. 0 for none; an unknown offset stays as it is.
std::uint32_t ported_routine(std::uint32_t far_pointer) {
    constexpr std::array<std::uint32_t, 16> kRoutines = {
        kDamageIcon, kDamageGeneric, kDamageRock, kDamagePool2, kDamagePool4, kDamagePool5, kDamagePool7, kDamageShip,
        kRadarDot, kRadarSmall, kRadarBig, kRadarShip, kDestroyGeneric, kDestroyPickup, kDestroyPool11, kDestroyShip};
    const auto* const known = std::find_if(kRoutines.begin(), kRoutines.end(), [far_pointer](std::uint32_t id) {
        return (id & 0xffffu) == (far_pointer & 0xffffu);
    });
    return known == kRoutines.end() ? far_pointer : *known;
}

// The parts of the World that the invariants read, from the DGROUP snapshot `ish-<tag>.bin` and the
// blocks recorded with it.
void world_from_snapshot(World& w, const hd::Dump& g, const fs::path& dir, const std::string& tag) {
    is::test::game_words_from(w, g);
    w.roles = PoolRoles{g.word(0x9324), g.word(0x9326), g.word(0x9328), g.word(0x934a)};
    w.pool2_units = g.word(0x932e);
    for (int pool = 0; pool < kStartupPools; ++pool) {
        const auto records = is::test::records_from<ObjectRecord>(
            is::test::file_bytes(dir / ("ish-" + tag + "-pool" + std::to_string(pool) + ".bin")));
        w.pools.resize(pool, g.word(0x92ec + 2 * pool));
        w.pools.set_in_use(pool, g.word(0x9406 + 2 * pool));
        for (int i = 0; i < w.pools.records(pool) && i < static_cast<int>(records.size()); ++i) {
            ObjectRecord& o = w.pools.rec(pool, i);
            o = records[is::ix(i)];
            for (FarPtr* routine : {&o.on_damage, &o.radar_draw, &o.on_destroy}) routine->set(ported_routine(routine->get()));
        }
    }
    for (int k = 0; k < kLinkSlots; ++k) {
        LinkSlot& l = w.links[is::ix(k)];
        const int at = 0x65cc + 0x20 * k;
        l.pool_a = g.word(at), l.rec_a = g.word(at + 2), l.pool_b = g.word(at + 4), l.rec_b = g.word(at + 6);
    }
    w.roster.resize(is::ix(g.word(0x931a) + 1));
    w.play_mode = play_mode_from_int(g.word(0x9134));
    w.W = g.word(0x90ea), w.H = g.word(0x90ec), w.shift = g.word(0x9150);
    w.play_rect = rect16(g.word(0x1d30), g.word(0x1d32), g.word(0x1d34), g.word(0x1d36));
    w.inner_demon = g.word(0x9130);
    w.amb_state = g.word(0x9e49);
    w.served_ship = g.word(0x952e);
    w.icons_b = g.word(0x91fc);
    w.gates = g.word(0x9318);
    w.effect_count = g.word(0x9430);
    w.last_effect = g.word(0x9434);
    for (int k = 0; k < kEffectCount; ++k) w.effects[is::ix(k)].frame = g.uword(0x1e90 + 0x14 * k);
    w.smoke_count = g.word(0x9456);
    for (int k = 0; k < kSmokeRecords; ++k) w.smoke[is::ix(k)].counter = g.word(0x58cc + 0x14 * k);
    w.record = g.word(0x94a2);
    w.records.resize(is::ix(g.word(0x94a4)));
}

}  // namespace

TEST_CASE("invariants: the original's own memory breaks none, from the first load on [ORACLE setup-0001]") {
    const fs::path runs = hd::run_dir("", "setup-0001");
    if (runs.empty()) {
        MESSAGE("work/oracle/setup-0001 absent: skipped");
        return;
    }
    int snapshots = 0, in_wave = 0;
    for (const fs::directory_entry& run : fs::directory_iterator(runs)) {
        if (!run.is_directory()) continue;
        for (const fs::directory_entry& file : fs::directory_iterator(run.path())) {
            const std::string name = file.path().filename().string();
            const std::string ending = "-pool14.bin";
            if (name.rfind("ish-", 0) != 0 || name.size() <= 4 + ending.size() ||
                name.compare(name.size() - ending.size(), ending.size(), ending) != 0)
                continue;
            const std::string tag = name.substr(4, name.size() - 4 - ending.size());
            const std::optional<hd::Dump> g = hd::read_dump(run.path() / ("ish-" + tag + ".bin"));
            // Before the first load the roles are 0: the program file has no words for them.
            if (!g || g->b.size() != 0x10000 || g->word(0x9324) == 0) continue;
            CAPTURE(run.path().filename().string());
            CAPTURE(tag);
            World w;
            world_from_snapshot(w, *g, run.path(), tag);
            const int state = g->word(0x90f4);
            const bool wave = state == 1 || state == 6 || state == 7;
            is::test::check_invariants(w, wave);
            ++snapshots;
            in_wave += wave ? 1 : 0;
        }
    }
    const std::string said = std::to_string(snapshots) + " snapshots of the original, " + std::to_string(in_wave) + " in a wave";
    MESSAGE(said);
    CHECK(snapshots > 100);
    CHECK(in_wave > 40);
}
