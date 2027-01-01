// The touch routine seg13:0x16ac and its helpers (src/world/capture.h) and the icon mover
// seg7:0x309c's touch path (src/world/icon_mover.h), against the oracle's four
// captures of core-0002 and the listings' arithmetic (work/analysis/m4/s2-capture.md with
// s2-capture-verify.md).
#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/capture.h"
#include "world/collide.h"
#include "world/effects.h"
#include "world/hazard_blocks.h"
#include "world/icon_mover.h"
#include "world/race.h"
#include "world/update.h"

using namespace is::world;
namespace nav = is::nav;

namespace {

struct Sound {
    int id = 0, pool = 0, rec = 0, mode = 0;
    bool operator==(const Sound& o) const {
        return id == o.id && pool == o.pool && rec == o.rec && mode == o.mode;
    }
};
struct Msg {
    int ship = 0, pool = 0, rec = 0, code = 0;
    bool operator==(const Msg& o) const {
        return ship == o.ship && pool == o.pool && rec == o.rec && code == o.code;
    }
};

class RecCaptureHost : public CaptureHost {
public:
    std::vector<Sound> sounds;
    std::vector<int> plays;
    std::vector<Msg> msgs;
    std::vector<int> dissolves;
    int erases = 0;
    std::int16_t tumbles = 0, end_kind = 0;
    void erase(int, int, int, int) override { ++erases; }
    void dissolve(int rec) override { dissolves.push_back(rec); }
    void sound(int id, int pool, int rec, int mode) override { sounds.push_back({id, pool, rec, mode}); }
    void play(int id) override { plays.push_back(id); }
    void message(int ship, int pool, int rec, int code) override { msgs.push_back({ship, pool, rec, code}); }
    std::string lang(int id) override {
        return id == 1700 ? "Out Of Control. That" : id == 1701 ? "Icon Didn't Taste So Good!"
                                                                : "";
    }
    std::int16_t weapon_word(const World&, int, int off) override { return off == ww::kTumbles ? tumbles : off == ww::kEnd ? end_kind
                                                                                                                           : 0; }
};

class RecCollideHost : public CollideHost {
public:
    std::vector<std::pair<int, int>> destroyed;
    void destroy(int pool, int rec) override { destroyed.emplace_back(pool, rec); }
};

class NullFlightHost : public FlightHost {
public:
    int sprites = 0;
    void player_sprite() override { ++sprites; }
};

// A wave with the player (ship 0, a capturing design) and eight icons; icon 1 is the target.
struct Rig {
    World w;
    WaveGlobals g;
    CollideGlobals cg;
    RecCollideHost ch;
    ViewState view;
    is::shell::Rng rng;
    std::int16_t a = 0, b = 0, h = 0;
    KeyLatch keys;
    NullFlightHost fh;
    RecCaptureHost cap;
    CollideCtx x{w, g, cg, ch, view, nullptr, rng, a, b, h};
    FlightCtx f{w.pools, w.ships, g, keys, fh, rng, w.play_mode, w.race};
    CaptureCtx c{x, f, cap};

    Rig() {
        g.now = 100000;
        g.player = 0;
        g.ship_pool = kPoolShips;
        g.player_game = 1;
        w.player_game = 1;
        w.pools.set_in_use(kPoolShips, 1);
        w.pools.set_in_use(kPoolIcons, 8);
        w.icons_a = 8;
        w.design_ratings[0].captures = 1;
        w.design_ratings[0].tank = 1000;
        ShipRecord& s = w.ships[0];
        s.alive = 1;
        ObjectRecord& p = w.pools.rec(kPoolShips, 0);
        p.size = 33, p.scr_x = 500, p.scr_y = 300;
        for (int i = 0; i < 8; ++i) {
            ObjectRecord& o = w.pools.rec(kPoolIcons, i);
            o.size = 32, o.scr_x = 520, o.scr_y = 300, o.capturable = 1;
            w.icons[static_cast<std::size_t>(i)].number = static_cast<std::int16_t>(10 + i);
        }
        count_icons(w);
    }
    ObjectRecord& icon(int i) { return w.pools.rec(kPoolIcons, i); }
};

}  // namespace

TEST_CASE("capture: the icon's value from its damage, 16-bit [BYTES seg13:0x1ae7-0x1af2]") {
    CHECK(capture_value(0) == 100);
    // core-0002's 79 and 34: the damage moves in steps of 3 (seg7:0x2375), and only 51 and 156
    // among the multiples of 3 give them [ORACLE core-0002].
    CHECK(capture_value(48) == 80);
    CHECK(capture_value(51) == 79);
    CHECK(capture_value(54) == 77);
    CHECK(capture_value(153) == 35);
    CHECK(capture_value(156) == 34);
    CHECK(capture_value(159) == 32);
    CHECK(capture_value(211) == 10);  // the cap of seg7:0x2386
}

TEST_CASE("capture: core-0002's four captures [ORACLE core-0002]") {
    // (damage, resources before, captured before, score before) -> value, as the watch logs read.
    const std::vector<std::tuple<int, int, int, unsigned, int>> runs = {
        {0, 0, 0, 0u, 100},       // capture cap2
        {51, 0, 0, 0u, 79},       // capture-b cap1
        {0, 79, 1, 4000u, 100},   // capture-b cap2
        {156, 0, 0, 1800u, 34},   // gun2
    };
    for (const auto& [damage, res, cap, score, value] : runs) {
        Rig r;
        ShipRecord& s = r.w.ships[0];
        s.resources = static_cast<std::int16_t>(res);
        s.captured = lo16(cap);
        r.w.score = score;
        r.w.rating = score;
        r.icon(1).damage = static_cast<std::int16_t>(damage);
        touch(r.c, 0, pool_rec(kPoolIcons, 1));
        CHECK(r.w.capture_value == value);
        CHECK(s.resources == res + value);
        CHECK(s.captured == cap + 1);
        CHECK(r.w.score == score + 4000u);
        CHECK(r.w.rating == score + 4000u);
        // One sound, 0x23 from the icon; the message 0x55 to the capturer from the ambulance.
        CHECK(r.cap.sounds == std::vector<Sound>{{0x23, 0, 1, 1}});
        CHECK(r.cap.plays.empty());
        CHECK(r.cap.msgs == std::vector<Msg>{{0, 7, 0, 0x55}});
        // The icon: state 1, dissolve counter 11, +0x48 = the capturing ship, the first step at once.
        CHECK(r.icon(1).state == 1);
        CHECK(r.icon(1).race_status == 11);
        CHECK(r.icon(1).blast_size == 0);
        CHECK(r.cap.dissolves == std::vector<int>{1});
        CHECK(r.cap.erases == 1);
        CHECK(r.w.icons_b == 7);
        CHECK(s.w82 == 35);  // seg13:0x4eec(ship, 35) from 0
    }
}

TEST_CASE("capture: an icon taken in a race by another ship than its winner is crime 8 [BYTES seg13:0x1863-0x18a5]") {
    class RaceHost : public RecCaptureHost {
    public:
        std::vector<std::pair<int, int>> crimes;
        void crime_report(int ship, int code) override { crimes.emplace_back(ship, code); }
    };
    // The crimes that `ship` is charged with for the icon 1 of a race of two ships.
    const auto charged = [](int ship, const std::function<void(World&)>& change) {
        Rig r;
        r.g.wave_kind = 6;
        r.w.last_ship = 1;
        r.w.pools.set_in_use(kPoolShips, 2);
        r.w.ships[1].design_index = 1;
        r.w.ships[1].alive = 1;
        r.w.design_ratings[1].captures = 1;
        change(r.w);
        RaceHost rh;
        CaptureCtx c{r.x, r.f, rh};
        touch(c, ship, pool_rec(kPoolIcons, 1));
        CHECK(r.icon(1).race_status == 11);  // the capture itself stands
        return rh.crimes;
    };
    using Crimes = std::vector<std::pair<int, int>>;
    // Before anybody has finished the winner reads 0, the player [DESIGN ADR 0016 decision 1].
    const auto nobody = [](World&) {};
    CHECK(charged(0, nobody) == Crimes{});
    CHECK(charged(1, nobody) == Crimes{{1, 8}});
    const auto computer_won = [](World& w) {
        w.pools.rec(kPoolShips, 1).race_status = kFinished;
        w.race.start[1] = 2400;
    };
    CHECK(charged(0, computer_won) == Crimes{{0, 8}});
    CHECK(charged(1, computer_won) == Crimes{});
    const auto player_won = [](World& w) {
        w.pools.rec(kPoolShips, 0).race_status = kFinished;
        w.race.start[0] = 2400;
    };
    CHECK(charged(0, player_won) == Crimes{});
    CHECK(charged(1, player_won) == Crimes{{1, 8}});
}

TEST_CASE("capture: the sound choice [BYTES seg13:0x1bba-0x1c04]") {
    CHECK(capture_sound(0, 0, 0) == 0x23);
    CHECK(capture_sound(0, 1, 0) == 0x26);  // a `fixed` icon without defenders
    CHECK(capture_sound(1, 0, 0) == 0x26);
    CHECK(capture_sound(2, 0, 0) == 0x66);
    CHECK(capture_sound(5, 1, 6) == 0x23);  // a race
    CHECK(capture_sound(0, 1, 6) == 0x23);
}

TEST_CASE("capture: defenders change hands, sound 0x69 first, score (n + 4)·1000 [BYTES seg13:0x1b5c-0x1c3e]") {
    Rig r;
    r.w.pools.set_in_use(2, 3);  // pool-2 records 0 ... 2 in play (state 0)
    DefenderTable& t = defender_table(r.w);
    t.at(0).owner_pool = 0, t.at(0).owner_rec = 1;  // the icon's
    t.at(1).owner_pool = 0, t.at(1).owner_rec = 2;  // another icon's
    t.at(2).owner_pool = 0, t.at(2).owner_rec = 1;
    touch(r.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(r.w.capture_defenders == 2);
    CHECK(t.at(0).owner_pool == kPoolShips);
    CHECK(t.at(1).owner_pool == 0);
    CHECK(t.at(2).owner_rec == 0);
    CHECK(r.cap.plays == std::vector<int>{0x69});
    CHECK(r.cap.sounds == std::vector<Sound>{{0x66, 0, 1, 1}});
    CHECK(r.w.score == 6000u);
}

TEST_CASE("capture: the counters, DGROUP:0x91fc and the directory record [BYTES seg7:0x5a46 seg7:0x5ae8]") {
    Rig r;
    CHECK(r.w.icons_b == 8);
    touch(r.c, 0, pool_rec(kPoolIcons, 3));
    // The capture recounts while the icon dissolves: 7 live icons.
    CHECK(r.w.icons_b == 7);
    CHECK(r.w.icons_captured == 1);
    CHECK(r.w.dir().word(nav::kDirCaptured) == 1);
    CHECK(r.w.dir().icon_taken(13));
    CHECK_FALSE(r.w.dir().icon_taken(12));
    CHECK(r.w.dir().byte(nav::kDirState) == 0);
    // The other seven: the last one completes the record.
    for (int i : {0, 1, 2, 4, 5, 6, 7}) touch(r.c, 0, pool_rec(kPoolIcons, i));
    CHECK(r.w.icons_b == 0);
    CHECK(r.w.dir().word(nav::kDirCaptured) == 8);
    CHECK(r.w.dir().byte(nav::kDirState) == 2);
    // A destroyed icon counts to its killer ship.
    Rig d;
    d.w.icons[2].killer_pool = kPoolShips;
    d.w.icons[2].killer_rec = 0;
    d.icon(2).state = 1;
    icon_counted(d.w, 2, 0, kPoolShips);
    CHECK(d.w.icons_destroyed == 1);
    CHECK(d.w.dir().word(nav::kDirDestroyed) == 1);
    CHECK(d.w.ships[0].destroyed == 1);
}

TEST_CASE("capture: the dissolve step and its length per Detail [BYTES seg6:0xdaa seg7:0x3a63]") {
    CHECK(dissolve_step_for(0, 0) == 3);
    CHECK(dissolve_step_for(1, 0) == 2);
    CHECK(dissolve_step_for(2, 0) == 1);
    CHECK(dissolve_step_for(3, 0) == 1);
    CHECK(dissolve_step_for(4, 2) == 2);  // no write for other values
    // seg7:0x3a42's calls from 11 (the touch's first, then one per frame while +0x51 != 0): the
    // byte minus the step, floored at 0 (s2-capture.md 2e).
    const int expected[4] = {4, 6, 11, 11};
    for (int detail = 0; detail < 4; ++detail) {
        const std::uint8_t step = static_cast<std::uint8_t>(dissolve_step_for(static_cast<std::int16_t>(detail), 0));
        std::uint8_t b = 11;
        int calls = 0;
        do {
            ++calls;
            b = static_cast<std::uint8_t>(b - step);
            if (static_cast<std::int8_t>(b) < 0) b = 0;
        } while (b != 0);
        CHECK(calls == expected[detail]);
    }
}

TEST_CASE("capture: a dead ship's touch explodes it only when the caller is not itself [BYTES seg13:0x16fc-0x1726 seg8:0x461b]") {
    // From the ship mover: DGROUP:0x943a / 0x943c = the ship itself, no explosion.
    {
        Rig r;
        r.w.ships[0].alive = 0;
        r.w.ships[0].lockout.set(r.g.now);  // past +0x84 - 5500
        r.a = kPoolShips;
        r.b = 0;
        touch(r.c, 0, pool_rec(kPoolIcons, 1));
        CHECK(r.ch.destroyed.empty());
        CHECK(r.icon(1).state == 0);
        CHECK(r.cap.erases == 0);
    }
    // From the icon mover: DGROUP:0x943a = 0, the dead ship explodes.
    {
        Rig r;
        r.w.ships[0].alive = 0;
        r.w.ships[0].lockout.set(r.g.now);
        r.a = 0;
        r.b = 1;
        touch(r.c, 0, pool_rec(kPoolIcons, 1));
        CHECK(r.ch.destroyed == std::vector<std::pair<int, int>>{{kPoolShips, 0}});
        CHECK(r.icon(1).state == 0);
    }
}

TEST_CASE("capture: the early exits [BYTES seg13:0x16d7-0x1752]") {
    Rig r;
    r.icon(1).capturable = 0;
    touch(r.c, 0, pool_rec(kPoolIcons, 1));
    r.icon(1).capturable = 1;
    r.w.ships[0].shielded = 1;
    touch(r.c, 0, pool_rec(kPoolIcons, 1));
    r.w.ships[0].shielded = 0;
    r.icon(1).flame = 0xfe;  // a frozen icon
    touch(r.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(r.cap.erases == 0);
    CHECK(r.icon(1).state == 0);
    // A non-capturing design: the PatBlt, the push and the player's +0x156, but no capture.
    r.icon(1).flame = 0;
    r.w.design_ratings[0].captures = 0;
    touch(r.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(r.cap.erases == 1);
    CHECK(r.icon(1).state == 0);
    CHECK(r.fh.sprites == 1);  // seg13:0x6716 for the player
    CHECK(r.w.ships[0].refresh_at.get() == r.g.now - 1u);
}

TEST_CASE("capture: a virused icon [BYTES seg13:0x18d7-0x1ad6]") {
    Rig r;
    r.w.ships[0].resources = 150;
    r.icon(1).capturable = 2;
    r.w.play_mode = PlayMode::kAction;
    // A gate post's beam (pool 8, side kind 2) is the nearest goal.
    r.w.pools.set_in_use(8, 1);
    r.w.pool8[0].at(HazardEntryLayout::kKind) = 2;
    r.w.pools.rec(8, 0).x = 800;
    touch(r.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(r.w.ships[0].resources == 50);
    CHECK(r.cap.msgs == std::vector<Msg>{{0, 7, 0, 0x48}});
    CHECK(r.cap.sounds.empty());
    CHECK(r.w.score == 0u);
    CHECK(r.w.play_mode == PlayMode::kVirusedAction);
    CHECK(r.g.player_game == 0);
    CHECK(r.w.player_game == 0);  // DGROUP:0x95bc is the World's too
    CHECK(r.w.command_line.empty());  // PlayMode 2: no strings
    CHECK(r.w.ships[0].goal_pool == 8);
    CHECK(r.w.ships[0].goal_rec == 0);
    CHECK(r.w.ships[0].goal_app == 2);
    CHECK(r.w.ships[0].replan_at.get() == r.g.now + 15000u);
    CHECK(r.w.strategy_replan_at == r.g.now + 7500u);
    // From PlayMode 1: 3, with strings 1700 + 1701.
    Rig q;
    q.icon(1).capturable = 2;
    q.w.play_mode = PlayMode::kCommand;
    touch(q.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(q.w.play_mode == PlayMode::kVirusedCommand);
    CHECK(q.w.command_line == "Out Of Control. ThatIcon Didn't Taste So Good!");
    CHECK(q.w.command_line_changed == 1);
    CHECK(q.w.ships[0].resources == 0);
    // The tail is skipped: +0x52 stays.
    CHECK(q.w.ships[0].order == 0);
}

TEST_CASE("capture: the tail sets +0x52 = 7 for the player when PlayMode != 0 [BYTES seg13:0x1f98-0x1fb2]") {
    Rig r;
    r.w.play_mode = PlayMode::kCommand;
    touch(r.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(r.w.ships[0].order == 7);
    Rig q;
    touch(q.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(q.w.ships[0].order == 0);
    // The demo's ship keeps its order [BYTES seg13:0x1f9e-0x1fa7].
    Rig demo;
    demo.w.play_mode = PlayMode::kCommand;
    demo.g.player_game = 0;
    touch(demo.c, 0, pool_rec(kPoolIcons, 1));
    CHECK(demo.w.ships[0].order == 0);
}

TEST_CASE("capture: the fuel tank [BYTES seg13:0x1c42-0x1ce8]") {
    Rig r;
    r.w.pools.set_in_use(4, 1);
    ObjectRecord& t = r.w.pools.rec(4, 0);
    t.capturable = 1;
    t.size = 20;
    r.w.ships[0].fuel = 900;
    touch(r.c, 0, pool_rec(4, 0));
    CHECK(r.w.ships[0].fuel == 1000);  // min(tank, fuel + 250)
    CHECK(t.state == 1);
    CHECK(t.race_status == 10);
    CHECK(t.blast_size == 0);
    CHECK(r.cap.sounds == std::vector<Sound>{{0x71, kPoolShips, 0, 1}});
    CHECK(r.w.tank_respawn_due == r.g.now + 10000u);
    CHECK(r.w.ships[0].w82 == 30);
}

namespace {

// The pod's calls beside the capture's.
class PodHost final : public RecCaptureHost {
public:
    std::vector<std::pair<int, int>> crimes, dissolved;
    int team_of_design = 0;
    std::int16_t team(int) override { return static_cast<std::int16_t>(team_of_design); }
    void crime_report(int ship, int code) override { crimes.emplace_back(ship, code); }
    void pod_dissolve(int pool, int rec) override { dissolved.emplace_back(pool, rec); }
};

constexpr int kPodPool = 11;

// The player touches pod 0, which ship 1 left: 325 hundredths, 30 HEAT-SEEKERS (6) and 7 of weapon 9. He has
// 80 HEAT-SEEKERS in slot 1 and no other weapon.
struct PodRig : Rig {
    PodHost pod_host;
    CaptureCtx pc{x, f, pod_host};
    PodRig() {
        w.pools.set_in_use(kPodPool, 1);
        ObjectRecord& o = w.pools.rec(kPodPool, 0);
        o.capturable = 1;
        o.size = 20;
        PodRecord& p = pod_record(w, 0);
        p.kind = 1;
        p.resources = 325;
        p.pool = kPoolShips;
        p.rec = 1;
        p.weapon.fill(-1);
        p.count.fill(-1);
        p.weapon[0] = 1;  // slot 0, the gun, is never handed over
        p.count[0] = 50;
        p.weapon[1] = 6;
        p.count[1] = 30;
        p.weapon[4] = 9;
        p.count[4] = 7;
        w.ships[0].slots = 2;
        w.ships[0].weapon[1] = 6;
        w.ships[0].weapon_count[1] = 80;
        w.ships[0].resources = 1000;
    }
    const ShipRecord& taker() const { return w.ships[0]; }
    void take() { touch(pc, 0, pool_rec(kPodPool, 0)); }
};

}  // namespace

TEST_CASE("capture: a resource pod's resources and weapons [BYTES seg13:0x1d50-0x1f90]") {
    PodRig r;
    r.take();
    const ObjectRecord& o = r.w.pools.rec(kPodPool, 0);
    CHECK(o.state == 1);
    CHECK(o.race_status == 10);  // its dissolve
    CHECK(o.blast_size == 0);    // the ship that took it
    CHECK(r.taker().resources == 1325);
    CHECK(r.w.capture_value == 325);  // for the message
    // The HEAT-SEEKERS join slot 1, at most 100; weapon 9 takes a new slot with its count.
    CHECK(r.taker().weapon_count[1] == 100);
    CHECK(r.taker().slots == 3);
    CHECK(r.taker().weapon[2] == 9);
    CHECK(r.taker().weapon_count[2] == 7);
    CHECK(pod_record(r.w, 0).weapon[1] == -1);
    CHECK(r.pod_host.msgs == std::vector<Msg>{{0, 7, 0, 0x56}});
    CHECK(r.pod_host.sounds == std::vector<Sound>{{0x26, kPodPool, 0, 1}});
    CHECK(r.pod_host.dissolved == std::vector<std::pair<int, int>>{{kPodPool, 0}});
    CHECK(r.pod_host.crimes == std::vector<std::pair<int, int>>{{0, 2}});  // crime 2
    CHECK(r.taker().w82 == 50);
    // A pod that dissolves already gives nothing more [BYTES seg13:0x1d1a].
    r.take();
    CHECK(r.taker().resources == 1325);
    CHECK(r.pod_host.msgs.size() == 1u);
}

TEST_CASE("capture: who may take a pod, and the pod of Demon's Gate [BYTES seg13:0x1d70-0x1dad seg13:0x1f6c-0x1f89]") {
    PodRig officer;  // an Enforcer's taking is no crime
    officer.pod_host.team_of_design = 7;
    officer.take();
    CHECK(officer.taker().resources == 1325);
    CHECK(officer.pod_host.crimes.empty());
    PodRig gate;  // nor is it in Demon's Gate
    gate.g.demons_gate = 1;
    gate.take();
    CHECK(gate.taker().resources == 1325);
    CHECK(gate.pod_host.crimes.empty());
    // The pod of kind 2 holds no resources: it ends the wave of the gate.
    PodRig demon;
    pod_record(demon.w, 0).kind = 2;
    demon.w.w94b2 = 1;
    demon.w.pools.rec(kPoolShips, 0).fixed = 1;
    demon.take();
    CHECK(demon.taker().resources == 1000);
    CHECK(demon.taker().slots == 2);
    CHECK(demon.w.w1318 == 1);
    CHECK(demon.w.wave_event_pending == 1);
    CHECK(demon.w.pools.rec(kPoolShips, 0).fixed == 0);
    CHECK(demon.pod_host.msgs == std::vector<Msg>{{0, 7, 0, 0xb5}});
    CHECK(demon.pod_host.crimes.empty());
    // A shielded ship takes none [BYTES seg13:0x172e-0x173c].
    PodRig shield;
    shield.w.ships[0].shielded = 1;
    shield.take();
    CHECK(shield.taker().resources == 1000);
    CHECK(shield.w.pools.rec(kPodPool, 0).state == 0);
}

TEST_CASE("capture: a pool-6 record, the writes behind W(w)+0x42, the sound with DGROUP:0x9324 [BYTES seg13:0x1e8d-0x1f32]") {
    Rig r;
    r.g.ship_pool = 20;  // the seg18 roles: the sounds pass DGROUP:0x9324 (verified claim 30)
    r.w.pools.resize(20, 1);
    r.w.pools.set_in_use(20, 1);
    r.w.pools.rec(20, 0) = r.w.pools.rec(kPoolShips, 0);
    r.w.pools.set_in_use(6, 1);
    ObjectRecord& m = r.w.pools.rec(6, 0);
    m.capturable = 1;
    r.w.pools.missile(0).weapon = 4;
    r.cap.end_kind = 6;
    r.w.ships[0].fuel = 100;
    touch(r.c, 0, pool_rec(6, 0));
    CHECK(r.cap.sounds == std::vector<Sound>{{0x23, 20, 0, 1}});
    CHECK(r.w.ships[0].fuel == 100);  // W(w)+0x42 = 0: none of the three writes
    CHECK(r.w.ships[0].tumbling == 0);
    CHECK(m.state == 1);
    CHECK(m.race_status == 10);
    CHECK(r.w.ships[0].w82 == 50);
    Rig q;
    q.w.pools.set_in_use(6, 1);
    q.w.pools.rec(6, 0).capturable = 1;
    q.cap.tumbles = 1;
    q.w.ships[0].fuel = 100;
    touch(q.c, 0, pool_rec(6, 0));
    CHECK(q.w.ships[0].fuel == 120);
    CHECK(q.w.ships[0].tumbling == 1);
    CHECK(q.w.ships[0].lockout.get() == q.g.now + 1200u);
    CHECK(q.w.pools.rec(kPoolShips, 0).angle == 1);
    CHECK(q.cap.sounds == std::vector<Sound>{{0x71, kPoolShips, 0, 1}});
}

TEST_CASE("capture: seg8:0x7d70 pushes the object off the ship [BYTES seg8:0x7d70-0x8046]") {
    ObjectRecord s{}, o{};
    s.size = 32, s.scr_x = 100, s.scr_y = 100;
    o.size = 32, o.scr_x = 120, o.scr_y = 100;
    // Slow pair: v = ship v - 15·dx/d = -15; then px = (-dx + R)·100/|ux| = 12 beats py = 3200.
    push_out(s, o);
    CHECK(o.vx == -15);
    CHECK(o.vy == 0);
    CHECK(o.scr_x == 132);
    CHECK(o.scr_y == 100);
    CHECK(s.scr_x == 100);
    // Moving away fast: q = 100 > 15, nothing moves.
    ObjectRecord p{};
    p.size = 32, p.scr_x = 120, p.scr_y = 100, p.vx = 20;
    push_out(s, p);
    CHECK(p.vx == 20);
    CHECK(p.scr_x == 120);
}

TEST_CASE("capture: seg13:0x4eec, signed products, ldiv [BYTES seg13:0x4ef7-0x4f41]") {
    ShipRecord s{};
    s.w82 = 500;
    seg13_4eec(s, 35);
    CHECK(s.w82 == 517);
    s.w82 = 100;
    seg13_4eec(s, -10);
    CHECK(s.w82 == 90);
}

namespace {

// The icon mover with a pair finder that answers the player for icon 1.
class IconHost : public UpdateHost {
public:
    std::vector<std::int16_t> asked;
    std::vector<std::tuple<std::int16_t, int>> drawn;
    std::vector<Sound> sounds;
    RecCaptureHost cap;
    std::uint16_t collide(std::int16_t pr) override {
        asked.push_back(pr);
        return pr == pool_rec(kPoolIcons, 1) ? static_cast<std::uint16_t>(pool_rec(kPoolShips, 0)) : 0xffffu;
    }
    void draw_sprite(std::int16_t pr, int, int slot, int) override { drawn.emplace_back(pr, slot); }
    CaptureHost& capture_host() override { return cap; }
    Blitter* blitter() override { return nullptr; }
};

}  // namespace

TEST_CASE("icon mover: the player captures through seg7:0x309c and seg7:0x4a38 [BYTES seg7:0x3143-0x3177 seg7:0x4a7f]") {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    JoyState joy;
    JoyButtons jb;
    is::shell::Rng rng;
    IconHost host;
    host.world = &w;
    g.now = 50000;
    g.player = 0;
    w.pools.set_in_use(kPoolShips, 1);
    w.pools.set_in_use(kPoolIcons, 3);
    w.icons_a = 3;
    w.design_ratings[0].captures = 1;
    w.ships[0].alive = 1;
    w.pools.rec(kPoolShips, 0).size = 33;
    w.pools.rec(kPoolShips, 0).mass = 160;
    for (int i = 0; i < 3; ++i) {
        ObjectRecord& o = w.pools.rec(kPoolIcons, i);
        o.size = 32, o.gap = 6, o.capturable = 1, o.on_screen = 1, o.mass = 100;
    }
    w.pools.rec(kPoolIcons, 2).on_screen = 0;
    // seg7:0x5a46 counts records 0 ... 7 whatever the in-use count: the unused ones are state 1.
    for (int i = 3; i < 8; ++i) w.pools.rec(kPoolIcons, i).state = 1;
    count_icons(w);
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};
    move_icons(c, w);
    // Icons 0 and 1 drawn from the strip (slot 13) at their cells; icon 2 off screen is not drawn.
    CHECK(host.drawn.size() == 2);
    CHECK(std::get<1>(host.drawn[0]) == kIconStripSlot);
    CHECK(w.pools.rec(kPoolIcons, 1).src_x == 44);  // (6 + 32)·1 + 6
    CHECK(host.asked == std::vector<std::int16_t>{pool_rec(kPoolIcons, 0), pool_rec(kPoolIcons, 1)});
    CHECK(f.collider_pool == 0);
    CHECK(f.collider_rec == 1);
    // The capture: state 1, the score, the value and the counters.
    CHECK(w.pools.rec(kPoolIcons, 1).state == 1);
    CHECK(w.pools.rec(kPoolIcons, 1).race_status == 11);
    CHECK(w.score == 4000u);
    CHECK(w.ships[0].resources == 100);
    CHECK(w.icons_b == 2);
    CHECK(host.cap.sounds == std::vector<Sound>{{0x23, 0, 1, 1}});
    // A ship whose design does not capture only bounces.
    World w2;
    w2.pools.set_in_use(kPoolShips, 1);
    w2.pools.set_in_use(kPoolIcons, 2);
    w2.icons_a = 2;
    w2.ships[0].alive = 1;
    for (int i = 0; i < 2; ++i) {
        ObjectRecord& o = w2.pools.rec(kPoolIcons, i);
        o.size = 32, o.capturable = 1, o.on_screen = 1, o.mass = 100;
    }
    IconHost h2;
    h2.world = &w2;
    UpdateCtx c2{FlightCtx{w2.pools, w2.ships, g, keys, h2, rng, w2.play_mode, w2.race}, f, view, h2, joy, jb};
    move_icons(c2, w2);
    CHECK(w2.pools.rec(kPoolIcons, 1).state == 0);
    CHECK(w2.score == 0u);
}

TEST_CASE("icon mover: an off-screen icon steps every third frame, a negative heat rises every 30th [BYTES seg7:0x317f seg7:0x3193-0x31c0]") {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    JoyState joy;
    JoyButtons jb;
    is::shell::Rng rng;
    IconHost host;
    host.world = &w;
    w.pools.set_in_use(kPoolIcons, 1);
    w.icons_a = 1;
    ObjectRecord& o = w.pools.rec(kPoolIcons, 0);
    o.vx = 4;
    o.x = 1000;
    o.flame = 0xff;  // heat -1
    o.capturable = 0;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};
    f.frame_cycle = 30;  // % 3 = 0 and % 30 = 0
    move_icons(c, w);
    CHECK(o.x == 1012);  // seg8:0x1b54(3, i)
    CHECK(o.flame == 0);
    CHECK(o.capturable == 1);
    f.frame_cycle = 31;
    move_icons(c, w);
    CHECK(o.x == 1012);
}

namespace {

class TailHost : public UpdateHost {
public:
    int n551a = 0, n59ec = 0;
    std::uint16_t collide(std::int16_t) override { return 0xffffu; }
    void seg18_551a(int, int) override { ++n551a; }
    void seg18_59ec(int, int) override { ++n59ec; }
};

}  // namespace

TEST_CASE("ship mover: the weapon tail runs without a hit; an off-screen ship skips it [BYTES seg13:0xb69 seg13:0xc95-0xcf6]") {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    JoyState joy;
    JoyButtons jb;
    is::shell::Rng rng;
    TailHost host;
    host.world = &w;
    w.pools.set_in_use(kPoolShips, 1);
    w.ships[0].weapon_slot = 1;
    w.ships[0].weapon[1] = 0x1a;
    w.pools.rec(kPoolShips, 0).on_screen = 1;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};
    host.frame_ctx = &c;
    g.game_frames = 8;
    host.ship_collide(0);
    CHECK(host.n551a == 1);
    CHECK(host.n59ec == 0);  // no key down
    keys.key_down('Z', false);
    host.ship_collide(0);
    CHECK(host.n59ec == 1);
    g.game_frames = 9;
    host.ship_collide(0);
    CHECK(host.n59ec == 1);
    w.pools.rec(kPoolShips, 0).on_screen = 0;
    host.ship_collide(0);
    CHECK(host.n551a == 3);
    host.frame_ctx = nullptr;
}

TEST_CASE("capture: a rich computer ship's capture calls a Pirate for each ship that counts, a ship that enters among them [BYTES seg13:0x3219-0x32f5]") {
    // Ship 1 (team 0) holds 1200 of resources: c = (1200 - 200)/50 + 0/-100 - 2/2 + 10/2 + 2 = 26.
    struct Called {
        int ship = 0, kind = 0, msg = 0;
    };
    class CallHost : public RecCaptureHost {
    public:
        World* w = nullptr;
        std::vector<Called> calls;
        std::array<std::int16_t, 8> teams{};
        std::int16_t team(int design) override { return teams[static_cast<std::size_t>(design)]; }
        void call_in(int ship, int kind, int msg) override {
            calls.push_back({ship, kind, msg});
            // The first call builds a ship, called in for ship 0, behind the loop's bound.
            if (calls.size() == 1) {
                ++w->last_ship;
                w->ship(w->last_ship).alive = 1;
                w->ship(w->last_ship).called_for = 0;
                w->ship(w->last_ship).design_index = 3;
            }
        }
    };
    Rig r;
    CallHost host;
    host.w = &r.w;
    host.teams = {2, 1, 1, 3, 1, 1, 1, 1};
    CaptureCtx c{r.x, r.f, host};
    r.w.last_ship = 2;
    r.w.detail = 3;
    r.w.budget = 100;
    r.w.score_level = 10;
    for (int k = 0; k < 3; ++k) {
        r.w.ship(k).alive = 1;
        r.w.ship(k).design_index = static_cast<std::int16_t>(k);
        r.w.ship(k).called_for = -1;
    }
    r.w.ship(1).resources = 1200;
    r.w.ship(2).alive = 0;  // the one of the three that counts
    is::shell::Rng probe;
    std::uint32_t st = 1;
    for (;; ++st) {
        probe.set_state(st);
        if (probe.rand() % 30 < 26) break;
    }
    r.rng.set_state(st);
    rivals(c, static_cast<std::int16_t>(kPoolIcons << 8), 1);
    REQUIRE(host.calls.size() == 2);  // ship 2, and ship 3, which the first call added
    CHECK(host.calls[1].ship == 1);
    CHECK(host.calls[1].kind == 3);
    CHECK(host.calls[1].msg == 0x69);
    CHECK(r.w.last_ship == 3);
}

TEST_CASE("capture: a ship that enters while the others are told is told too [BYTES seg13:0x3084 seg13:0x319a]") {
    // The first message builds ship 3, as a call-in inside the message's reaction does.
    class EntryHost : public RecCaptureHost {
    public:
        World* w = nullptr;
        std::vector<int> told;  // the ships that say "Hey, I Wanted That"
        void message(int ship, int pool, int rec, int code) override {
            RecCaptureHost::message(ship, pool, rec, code);
            if (code != 0x49) return;
            told.push_back(rec);
            if (w->last_ship == 2) {
                w->last_ship = 3;
                w->ship(3) = w->ship(2);
            }
        }
    };
    const auto told_after = [](bool escort) {
        Rig r;
        EntryHost host;
        host.w = &r.w;
        CaptureCtx c{r.x, r.f, host};
        r.w.pools.set_in_use(kPoolShips, 4);
        r.w.last_ship = 2;
        for (int k = 0; k < 4; ++k) r.w.ship(k).alive = 1;
        // Ship 2 is after icon 0, by its estimate and by its goal, and has claimed it.
        ShipRecord& s = r.w.ship(2);
        s.est_pool = s.est_rec = 0;
        s.est_act = 2;
        s.goal_pool = s.goal_rec = 0;
        s.goal_act = 2;
        set_ship_b(s, pw::kClaimPool, 0);
        set_ship_b(s, pw::kClaimRec, 0);
        r.w.ship(1).order = escort ? 9 : 0;  // ship 1 takes the icon by an order, or for itself
        r.w.ship(1).order_pool = r.w.ship(1).order_rec = 0;
        rivals(c, pool_rec(kPoolIcons, 0), 1);
        return host.told;
    };
    CHECK(told_after(true) == std::vector<int>{2, 3});
    CHECK(told_after(false) == std::vector<int>{2, 3});
}
