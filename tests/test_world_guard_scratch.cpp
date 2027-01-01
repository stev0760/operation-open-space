// The scratch records the guards give out for an index outside a table (src/world/guard_scratch.h,
// ADR 0016 decision 2): every routine has its own, in the World it is given, and zeroes it at each
// such access, so that a read gives 0 and a write is lost.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>

#include "doctest.h"
#include "pool_counts.h"
#include "roster_fakes.h"
#include "shell/rng.h"
#include "world/ambulance.h"
#include "world/collide.h"
#include "world/command_ship.h"
#include "world/damage.h"
#include "world/defenders.h"
#include "world/effects.h"
#include "world/guard_scratch.h"
#include "world/icon_effects.h"
#include "world/icon_mover.h"
#include "world/pilot_guards.h"
#include "world/pilot_orders.h"
#include "world/pilot_think.h"
#include "world/pilot_think_internal.h"
#include "world/pilot_tick.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/shots.h"
#include "world/tether.h"
#include "world/update.h"

using namespace is::world;

namespace {

constexpr unsigned char kFill = 0x11;

// How many bytes of the record hold `value`.
template <class T>
std::size_t count_bytes(const T& v, unsigned char value) {
    static_assert(std::has_unique_object_representations_v<T>, "padding would hide a byte");
    std::array<unsigned char, sizeof(T)> bytes{};
    std::memcpy(bytes.data(), &v, sizeof v);
    return static_cast<std::size_t>(std::count(bytes.begin(), bytes.end(), value));
}

// A record as an earlier access may have left it: nothing in it is 0.
template <class T>
void fill(T& v) {
    std::memset(static_cast<void*>(&v), kFill, sizeof v);
}
// Whether the record still holds the fill, in all of it or in none.
enum class Fill { kAll,
                  kNone,
                  kPart };
template <class T>
Fill fill_left(const T& v) {
    const std::size_t n = count_bytes(v, kFill);
    return n == sizeof v ? Fill::kAll : n == 0 ? Fill::kNone
                                               : Fill::kPart;
}
// An icon record holds a string, so its fields are written one by one.
void fill(IconRecord& v) {
    v.effect_countdown = v.flame_frame = v.number = v.shattered = kFill;
    v.killer_pool = v.killer_rec = kFill;
    v.name = "ICON.EXE";
    v.fragment.fill(kFill);
    v.burn_until = kFill;
}
Fill fill_left(const IconRecord& v) {
    const std::array<bool, 9> kept = {
        v.effect_countdown == kFill, v.flame_frame == kFill, v.number == kFill, v.shattered == kFill, v.killer_pool == kFill,
        v.killer_rec == kFill, v.name == "ICON.EXE", v.burn_until == kFill,
        std::find(v.fragment.begin(), v.fragment.end(), kFill) != v.fragment.end()};
    const auto n = std::count(kept.begin(), kept.end(), true);
    return n == 9 ? Fill::kAll : n == 0 ? Fill::kNone
                                        : Fill::kPart;
}

// Calls `f` with the name and the record of every member. A member added later does not compile
// until it is named here.
template <class F>
void each_record(GuardScratch& s, F f) {
    auto& [ambulance_object, ambulance_ship, contact_object, contact_ship, command, damage_icon, defender_object,
           defender_ship, pod, effect_icon, mover_icon, think_ship, orders_ship, tick_ship, pilot_object, team,
           roster_record, avenger, link] = s;
    f("ambulance_object", ambulance_object);
    f("ambulance_ship", ambulance_ship);
    f("contact_object", contact_object);
    f("contact_ship", contact_ship);
    f("command_ship", command);
    f("damage_icon", damage_icon);
    f("defender_object", defender_object);
    f("defender_ship", defender_ship);
    f("pod", pod);
    f("effect_icon", effect_icon);
    f("mover_icon", mover_icon);
    f("pilot_think_ship", think_ship);
    f("pilot_orders_ship", orders_ship);
    f("pilot_tick_ship", tick_ship);
    f("pilot_object", pilot_object);
    f("team_word", team);
    f("roster_record", roster_record);
    f("avenger", avenger);
    f("link", link);
}

// The records a routine has reached: nothing of the fill is left in them, since the routine zeroes
// the whole record before it writes any of it. "(not zeroed)" marks one that keeps a part.
std::string touched(World& w) {
    std::string names;
    each_record(guard_scratch(w), [&](const char* name, const auto& v) {
        const Fill left = fill_left(v);
        if (left == Fill::kAll) return;
        names += (names.empty() ? "" : " ") + std::string(name) + (left == Fill::kPart ? "(not zeroed)" : "");
    });
    return names;
}

class NoAmbulance : public AmbulanceHost {};
class NoDefenders : public DefenderHost {
public:
    void gate_exit(int, int) override {}
};

// A World with the start-up records and the contexts of its routines. Every scratch record holds
// the fill, as if the last access had written all of it.
struct Rig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    UpdateHost frame_host;
    is::shell::Rng rng;
    JoyState joy;
    JoyButtons buttons;
    UpdateCtx update{FlightCtx{w.pools, w.ships, g, keys, frame_host, rng, w.play_mode, w.race}, f, view, frame_host, joy, buttons};
    PilotHost pilot_host;
    PilotCtx pilot{w.pools, w.ships, g, w, w.pilot, rng, pilot_host};
    CommandHost command_host;
    CommandCtx command{pilot, command_host, command_words(w)};
    NoAmbulance ambulance_host;
    AmbulanceCtx ambulance{w, ambulance_state(w), 1000, ambulance_host};
    NoDefenders defender_host;
    DefenderCtx defenders{w, defender_table(w), defender_host, 1000};
    TetherHost tether_host;
    TetherCtx tether{w, g, tether_host, 640, 400, tether_state(w)};
    is::test::FakeHost roster_host;

    Rig() {
        is::test::counts_as_loaded(w.pools);
        frame_host.world = &w;
        g.now = 1000;
        g.ship_pool = kPoolShips;
        w.roster.resize(1);
        is::fmt::ShipRecord a, b;
        a.name = "FIRST";
        b.name = "SECOND", b.team = 2;
        roster_host.shp.records = {a, b};
        each_record(guard_scratch(w), [](const char*, auto& v) { fill(v); });
    }
};

// A routine with an index its table does not hold, and the scratch records it reaches.
struct Site {
    const char* reached = nullptr;
    void (*run)(Rig&) = nullptr;
};
const Site kSites[] = {
    {"ambulance_object",  // the served ship's object
     [](Rig& r) { r.w.served_ship = 50, ambulance_reentry(r.ambulance); }},
    {"ambulance_object ambulance_ship",  // the approach to a served ship past the eight
     [](Rig& r) { r.w.served_ship = 50, r.w.amb_state = 0, ambulance_move(r.update, r.ambulance); }},
    {"ambulance_object ambulance_ship",  // no ship served: the mover reads neither
     [](Rig& r) { r.w.served_ship = -1, r.w.amb_state = 10, ambulance_move(r.update, r.ambulance); }},
    {"contact_object", [](Rig& r) { obj(r.w, kPoolRocks, 99); }},
    {"contact_ship", [](Rig& r) { ship_at(r.w, kShipCount); }},
    {"command_ship", [](Rig& r) { ship_alive(r.command, kShipCount); }},
    {"damage_icon",  // pool 0 has ten records at the start-up, the icon table eight
     [](Rig& r) {
         CollideCtx x = frame_collide_ctx(r.update, r.w);
         icon_damage(x, kPoolIcons, kIconRecords, 5);
     }},
    {"defender_object", [](Rig& r) { defender_on_damage(r.defenders, kPoolDefenders, 99, 5); }},
    {"defender_ship",
     [](Rig& r) {
         r.w.pools.set_in_use(kPoolDefenders, 1);
         Defender& e = defender_table(r.w).at(0);
         e.owner_pool = kPoolShips, e.owner_rec = 50;
         ship_defenders_tick(r.w, defender_table(r.w), {});
     }},
    {"pod", [](Rig& r) { pod_record(r.w, kPodRecords); }},
    {"effect_icon", [](Rig& r) { icon_ignite(r.update, r.w, kIconRecords); }},
    {"mover_icon",
     [](Rig& r) {
         for (int i = 0; i < kIconRecords; ++i) r.w.pools.rec(kPoolIcons, i).state = 1;
         r.w.icons_a = kIconRecords + 1;
         move_icons(r.update, r.w);
     }},
    {"pilot_think_ship", [](Rig& r) { r.g.player = kShipCount, greed_level(r.pilot); }},
    {"pilot_orders_ship",  // order 0x0e after a ship past the eight
     [](Rig& r) {
         Pilot P = pilot(r.w.ships, 1);
         P.order(0x0e), P.order_pool(kPoolShips), P.order_rec(kShipCount);
         order_executor(r.pilot, 1);
     }},
    {"pilot_tick_ship", [](Rig& r) { r.g.player = kShipCount, claim_reset(r.pilot); }},
    {"pilot_object", [](Rig& r) { r.pilot.obj(kPoolRocks, 99); }},
    {"team_word", [](Rig& r) { team_word(r.w, 8, 0); }},
    {"roster_record", [](Rig& r) { r.w.ships[0].roster_index = 50, ship_place(r.w, r.roster_host, 0); }},
    {"avenger", [](Rig& r) { r.w.avenger_count = 9, pick_design(r.w, r.roster_host, 4, 1); }},
    {"link", [](Rig& r) { hook_meets(r.tether, kPoolHooks, 0, kLinkSlots); }},
};

// `give` returns a reference for an index outside the table: all 0 at each access, whatever was
// written through the last one, and the same record each time.
template <class Give>
void check_zeroed(Give give) {
    Rig r;
    auto& first = give(r);
    CHECK(count_bytes(first, 0) == sizeof first);
    fill(first);
    auto& second = give(r);
    CHECK(&second == &first);
    CHECK(count_bytes(second, 0) == sizeof second);
}

}  // namespace

TEST_CASE("guard scratch: a routine zeroes its own record of its own World and no other") {
    for (const Site& s : kSites) {
        CAPTURE(s.reached);
        Rig other;
        Rig r;
        s.run(r);
        CHECK(touched(r.w) == s.reached);
        CHECK(touched(other.w) == "");
    }
    // Every record stands in the table above.
    std::string all;
    for (const Site& s : kSites) all += std::string(s.reached) + " ";
    GuardScratch names;
    each_record(names, [&all](const char* name, const auto&) {
        CHECK_MESSAGE(all.find(std::string(name) + " ") != std::string::npos, name);
    });
}

TEST_CASE("guard scratch: a reference reads 0 at each access and loses what was written") {
    is::base::LogOnce once;
    check_zeroed([](Rig& r) -> auto& { return obj(r.w, kPoolCount, 0); });
    check_zeroed([](Rig& r) -> auto& { return ship_at(r.w, -1); });
    check_zeroed([](Rig& r) -> auto& { return command_ship(r.command, -1, "a test"); });
    check_zeroed([](Rig& r) -> auto& { return pod_record(r.w, -1); });
    check_zeroed([&](Rig& r) -> auto& { return ship_or_zero<ThinkScratch>(r.pilot, -1, once, "a test"); });
    check_zeroed([](Rig& r) -> auto& { return r.pilot.obj(-1, 0); });
    check_zeroed([](Rig& r) -> auto& { return team_word(r.w, 0, -1); });
}

TEST_CASE("guard scratch: a World that is only read gives 0 for an index outside and is not written") {
    Rig r;
    const World& w = r.w;
    CHECK(count_bytes(ship_at(w, kShipCount), 0) == sizeof(ShipRecord));
    CHECK(count_bytes(obj(w, kPoolRocks, 99), 0) == sizeof(ObjectRecord));
    // The routines that read a World by these.
    r.w.ships[0].attitude[1] = 40;
    r.w.last_ship = 9;
    CHECK(ship_team(w, 9) == design_team(w, 0));
    (void)relation(w, 9, 0);
    (void)relation(w, 0, 9);
    CHECK(strength_ratio(w, 9, 9) == 0);
    CHECK(ShotHost{}.design_mass(w, kPoolRocks, 99) == 0);
    CHECK(touched(r.w) == "");
    // An index inside is the World's own record.
    CHECK(&ship_at(w, 3) == &r.w.ships[3]);
    CHECK(&obj(w, kPoolShips, 3) == &r.w.pools.rec(kPoolShips, 3));
}
