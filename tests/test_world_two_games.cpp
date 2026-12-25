// Two Worlds in one process share no state of the modules (src/world/world_parts.h): what one
// writes the other does not see, and a World made afterwards starts from the first values. A World
// and its parts leave no byte unset when they are made on used memory.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "doctest.h"
#include "world/fuel_balls.h"
#include "world/hazard_guns.h"
#include "world/input.h"
#include "world/update.h"
#include "world/world_parts.h"

using namespace is::world;

namespace {

// Whether two parts hold the same bytes. A World makes its parts on zeroed memory, so the padding
// of two unwritten ones is equal too, and a member added later is compared without a line here.
template <class T>
bool same_bytes(const T& a, const T& b) {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::memcmp(&a, &b, sizeof(T)) == 0;
}

// `part` gives a module's words of a World. Every byte of one World's is written.
template <class Part>
void check_apart(Part part) {
    World written;
    World other;
    const World fresh;
    auto& mine = part(written);
    REQUIRE(same_bytes(mine, part(fresh)));
    std::memset(static_cast<void*>(&mine), 1, sizeof mine);
    CHECK_FALSE(same_bytes(mine, part(fresh)));
    CHECK(same_bytes(part(other), part(fresh)));
    const World later;
    CHECK(same_bytes(part(later), part(fresh)));
    // A const World gives the same words.
    CHECK(&part(std::as_const(written)) == &mine);
}

// The same for a part that holds a string, a vector or a map: `write` changes it, `untouched` says
// whether it still has its first value.
template <class Part, class Write, class Untouched>
void check_apart(Part part, Write write, Untouched untouched) {
    World written;
    World other;
    REQUIRE(untouched(part(written)));
    write(part(written));
    CHECK_FALSE(untouched(part(written)));
    CHECK(untouched(part(other)));
    const World later;
    CHECK(untouched(part(later)));
    CHECK(&part(std::as_const(written)) == &part(written));
}

// The ambulance's words one by one: two of them are references into the shop.
template <class Ambulance>
auto words(Ambulance& a) {
    return std::tie(a.lift_step, a.spin, a.frame, a.lift, a.dist, a.cooldown, a.spin_step, a.tick, a.pickup_dist,
                    a.served_alive, a.sold, a.prev_heading, a.busy, a.w9596, a.pickup_size, a.due, a.reentry_due);
}

// The bytes `new T()` leaves as they were, on memory filled with two different values. An optimised
// build may drop the fill as dead, and the count is then 0 whatever T() does; the Debug builds count.
template <class T>
std::size_t unwritten_bytes() {
    struct Raw {
        alignas(T) unsigned char bytes[sizeof(T)];
    };
    const auto a = std::make_unique<Raw>();
    const auto b = std::make_unique<Raw>();
    std::memset(a->bytes, 0xaa, sizeof(T));
    std::memset(b->bytes, 0x55, sizeof(T));
    T* const x = new (a->bytes) T();
    T* const y = new (b->bytes) T();
    std::size_t n = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) n += a->bytes[i] == 0xaa && b->bytes[i] == 0x55;
    x->~T();
    y->~T();
    return n;
}

}  // namespace

TEST_CASE("two Worlds: the words of the modules are each World's own") {
    SUBCASE("the shop") { check_apart([](auto& w) -> auto& { return shop(w); }); }
    SUBCASE("the contact words") { check_apart([](auto& w) -> auto& { return contact_words(w); }); }
    SUBCASE("the law words") { check_apart([](auto& w) -> auto& { return law_words(w); }); }
    SUBCASE("the steer words") { check_apart([](auto& w) -> auto& { return steer_state(w); }); }
    SUBCASE("the viruses' clock") { check_apart([](auto& w) -> auto& { return virus_state(w); }); }
    SUBCASE("the defender mover's words") { check_apart([](auto& w) -> auto& { return defender_mover_state(w); }); }
    SUBCASE("the defender table") { check_apart([](auto& w) -> auto& { return defender_table(w); }); }
    SUBCASE("the cheat words") { check_apart([](auto& w) -> auto& { return cheat_state(w); }); }
    SUBCASE("the command words") { check_apart([](auto& w) -> auto& { return command_words(w); }); }
    SUBCASE("the weapon table") { check_apart([](auto& w) -> auto& { return missile_state(w); }); }
    SUBCASE("the effects") { check_apart([](auto& w) -> auto& { return effect_state(w); }); }
    SUBCASE("the shots") { check_apart([](auto& w) -> auto& { return shot_state(w); }); }
    SUBCASE("the tethers") { check_apart([](auto& w) -> auto& { return tether_state(w); }); }
    SUBCASE("the player's tick") { check_apart([](auto& w) -> auto& { return player_tick_state(w); }); }
    SUBCASE("the roster words") { check_apart([](auto& w) -> auto& { return roster_words(w); }); }
    SUBCASE("the shift words") { check_apart([](auto& w) -> auto& { return shift_words(w); }); }
    SUBCASE("the shield's direction") { check_apart([](auto& w) -> auto& { return shield_direction(w); }); }
    SUBCASE("the session words") { check_apart([](auto& w) -> auto& { return size_session(w); }); }
    SUBCASE("the relations at the wave start") {
        check_apart([](auto& w) -> auto& { return is::briefing::relations_snapshot(w); });
    }
    SUBCASE("the design words") { check_apart([](auto& w) -> auto& { return design_store(w); }); }
    SUBCASE("the bolt") {
        check_apart([](auto& w) -> auto& { return bolt_state(w); },
                    [](BoltState& b) { b.pending = 1, b.flashed = 1, b.src_pool = 9, b.src_rec = 2, b.shape.branches.resize(3); },
                    [](const BoltState& b) {
                        return b.pending == 0 && b.flashed == 0 && b.src_pool == 0 && b.src_rec == 0 && b.shape.branches.empty();
                    });
    }
    SUBCASE("the visit") {
        check_apart([](auto& w) -> auto& { return visit_state(w); },
                    [](VisitState& v) { v.phase = 48, v.weapon = 5, v.speed = 9, v.text = "X", v.lay.W = 640; },
                    [](const VisitState& v) {
                        return v.phase == 0 && v.weapon == 1 && v.speed == 150 && v.text.empty() && v.lay.W == VisitLayout{}.W;
                    });
    }
    SUBCASE("the roster bytes outside the block") {
        check_apart([](auto& w) -> auto& { return roster_side(w); }, [](RosterSide& m) { m[{200, 0x7a}] = 33; },
                    [](const RosterSide& m) { return m.empty(); });
    }
}

TEST_CASE("two Worlds: a routine reads and writes the words of the World it is given") {
    World a;
    World b;
    missile_state(a).words.set_word(8, ww::kKind, 1);
    missile_state(a).words.set_word(8, ww::kEnd, 6);
    CHECK(weapon_word(a, 8, ww::kEnd) == 6);
    CHECK(weapon_word(b, 8, ww::kEnd) == 0);

    set_design_words(a, 2, [] {
        DesignWordSet d;
        d.cell_side = 33;
        return d;
    }());
    set_design_body(a, 2, 10, 4, 6);
    design_band_recompute(a, 2, 1);
    design_band_recompute(b, 2, 1);  // no body bytes there: nothing
    CHECK(design_words(a, 2).cell_side == 33);
    CHECK(design_words(a, 2).wing_band == 5);
    CHECK(design_from_world(a, 2).cell_side == 33);
    CHECK(design_body(a, 2).known);
    CHECK(design_words(b, 2).cell_side == 0);
    CHECK(design_words(b, 2).wing_band == 0);
    CHECK_FALSE(design_body(b, 2).known);

    team_word(a, 7, 1) = -40;
    CHECK(team_word(std::as_const(a), 7, 1) == -40);
    CHECK(roster_words(a).team_table[8 * 7 + 1] == -40);
    CHECK(team_word(b, 7, 1) == 0);
    roster_words(a).enforcer_shp[2] = 81;
    CHECK(enforcer_shp_word(a, 2) == 81);
    CHECK(enforcer_shp_word(b, 2) == 0);

    pod_record(a, 1).kind = 2;
    CHECK(effect_state(a).pods[1].kind == 2);
    CHECK(pod_record(b, 1).kind == 0);

    load_quick(a, 2);
    CHECK(quick_word(a) == 2);
    CHECK(quick_word(b) == 0);
    CHECK(size_from_ini(a, 3, "test") == 1);
    CHECK(size_session(a).refused);
    CHECK_FALSE(size_session(b).refused);

    WorldPurchaseHost host_a(a), host_b(b);
    host_a.set_roster_byte(200, 0x7a, 33);  // an index the block does not hold
    CHECK(host_a.roster_byte(200, 0x7a) == 33);
    CHECK(host_b.roster_byte(200, 0x7a) == 0);
}

TEST_CASE("two Worlds: a word outside the team table reads 0, is not kept and is logged once") {
    std::vector<std::string> log;
    set_guard_todo([&log](const std::string& what, const char*) { log.push_back(what); });
    World w;
    team_word(w, 8, 0) = 5;
    CHECK(team_word(w, 8, 0) == 0);
    CHECK(team_word(std::as_const(w), 0, -1) == 0);
    set_guard_todo(nullptr);
    CHECK(log.size() <= 1);  // none when a test before this one has used the flag up
    for (const std::int16_t v : roster_words(w).team_table) CHECK(v == 0);
}

TEST_CASE("two Worlds: a host's defaults read the World they are given") {
    World a;
    World b;
    missile_state(a).words.set_word(8, ww::kKind, 1);
    missile_state(a).words.set_word(8, ww::kEnd, 6);
    shot_state(a).mx(3, 21) = 17;
    shot_state(a).my(3, 21) = -9;
    shot_state(a).word(2, shot::kVx) = 7;
    defender_table(a).at(4).state = 15;

    CHECK(CollideHost{}.weapon_end(a, 8) == 6);
    CHECK(CollideHost{}.weapon_end(b, 8) == 0);
    CHECK(CollideHost{}.shot(a, 2).vx == 7);
    CHECK(CollideHost{}.shot(b, 2).vx == 0);
    CHECK(SteerHost{}.weapon_word(a, 8, ww::kEnd) == 6);
    CHECK(SteerHost{}.weapon_word(b, 8, ww::kEnd) == 0);
    CHECK(TetherHost{}.weapon_word(a, 8, ww::kEnd) == 6);
    CHECK(TetherHost{}.weapon_word(b, 8, ww::kEnd) == 0);
    CHECK(TetherHost{}.muzzle(a, 3, 21, 0) == 17);
    CHECK(TetherHost{}.muzzle(b, 3, 21, 0) == 0);
    CHECK(MissileHost{}.muzzle(a, 3, 21).y == -9);
    CHECK(MissileHost{}.muzzle(b, 3, 21).y == 0);
    CHECK(GunHost{}.launched(a, 8));
    CHECK_FALSE(GunHost{}.launched(b, 8));
    CHECK(PilotHost{}.defender_word(a, 4, defw::kState) == 15);
    CHECK(PilotHost{}.defender_word(b, 4, defw::kState) == 0);
    CHECK(CommandHost{}.defenders(a) == &defender_table(a));
    CHECK(CommandHost{}.defenders(b) == &defender_table(b));
    CHECK(&VirusHost{}.bolt(a) == &bolt_state(a));
    CHECK(&VirusHost{}.bolt(b) == &bolt_state(b));
    SoundFuelHost balls(nullptr);
    CHECK(balls.weapon_word(a, 8, ww::kEnd) == 6);
    CHECK(balls.weapon_word(b, 8, ww::kEnd) == 0);

    CollideHost{}.defender_target_change(b, 4, 10, 14, 2);
    CHECK(defender_table(b).at(4).target_rec == 2);
    CHECK(defender_table(a).at(4).target_rec == 0);
}

TEST_CASE("two Worlds: the ambulance's words are each World's own, two of them its shop's") {
    World written;
    World other;
    const World fresh;
    std::apply([](auto&... word) { ((word = 7), ...); }, words(ambulance_state(written)));
    CHECK(words(ambulance_state(written)) != words(ambulance_state(fresh)));
    CHECK(words(ambulance_state(other)) == words(ambulance_state(fresh)));
    const World later;
    CHECK(words(ambulance_state(later)) == words(ambulance_state(fresh)));
    CHECK(&ambulance_state(std::as_const(written)) == &ambulance_state(written));

    CHECK(shop(written).alive == 7);
    CHECK(shop(written).sold_total == 7);
    CHECK(shop(other).alive == 1);  // DGROUP:0x9e5b's first value (purchases.h)
    CHECK(shop(other).sold_total == 0);
    CHECK(&ambulance_state(other).served_alive == &shop(other).alive);
    CHECK(&ambulance_state(other).sold == &shop(other).sold_total);
}

TEST_CASE("two Worlds: a host answers for the World it was given") {
    World a;
    World b;
    UpdateHost host;
    CHECK(host.frame_world(a.pools) == nullptr);
    host.world = &a;
    CHECK(host.frame_world(a.pools) == &a);
    CHECK(host.frame_world(b.pools) == nullptr);
    UpdateHost second;
    second.world = &b;
    CHECK(second.frame_world(b.pools) == &b);
    CHECK(host.frame_world(a.pools) == &a);

    missile_state(a).words.set_word(8, ww::kEnd, 6);
    missile_state(a).words.set_word(8, ww::kLifetime, 50);
    CHECK(host.weapon_word(8, ww::kEnd) == 6);
    CHECK(host.weapon_word(8, ww::kLifetime) == 50);
    CHECK(second.weapon_word(8, ww::kLifetime) == 0);
    CHECK(&host.shots() == &shot_state(a));
    CHECK(&second.shots() == &shot_state(b));
    // Without a World: shot slots of the host's own and no weapon words.
    UpdateHost none;
    CHECK(none.weapon_word(8, ww::kEnd) == 0);
    CHECK(none.weapon_word(8, ww::kLifetime) == 0);
    none.shots().substep = 5;
    CHECK(none.shots().substep == 5);
    CHECK(shot_state(a).substep == 0);
    CHECK(shot_state(b).substep == 0);
}

TEST_CASE("a World and its parts leave no byte unset on used memory") {
    CHECK(unwritten_bytes<World>() == 0);
    CHECK(unwritten_bytes<WorldParts>() == 0);
}
