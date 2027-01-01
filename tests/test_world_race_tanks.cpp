// The fuel tanks that come back, in a race (seg12:0x4f4e) and in a duel (seg12:0x515e) (src/world/tank.h; docs/re/races.md
// "The tanks", "The fuel tank that comes back"). The expected numbers are worked from the listings [BYTES
// seg12:0x4f4e-0x515d seg12:0x515e-0x532a]. Portable.
#include <array>
#include <cstdint>
#include <vector>

#include "base/arith16.h"
#include "base/index.h"
#include "doctest.h"
#include "world/player_tick.h"
#include "world/race_course.h"
#include "world/tank.h"
#include "world/update.h"
#include "world/world.h"

using namespace is::world;

namespace {

class TankHost : public UpdateHost {
public:
    struct Calls : CollideHost {
        std::vector<std::array<int, 2>> recounts;  // seg7:0x2080(pool, rec)
        void recount_in_use(int pool, int rec) override { recounts.push_back({pool, rec}); }
    };
    Calls calls;
    CollideHost& collide_host() override { return calls; }
};

// Three ships with a tank of 1000 each, far from everything and full, and `tanks` fuel tanks, all taken.
struct Rig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    TankHost host;
    is::shell::Rng rng;
    JoyState joy;
    JoyButtons jb;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};

    explicit Rig(int kind, int tanks) {
        host.world = &w;
        g.now = 100000;
        g.wave_kind = w.kind = static_cast<std::int16_t>(kind);
        g.last_ship = w.last_ship = 2;
        fill(kPoolShips, 3);
        fill(kPool4, tanks);
        for (int i = 0; i < 3; ++i) {
            w.ships[is::ix(i)].design_index = static_cast<std::int16_t>(i);
            w.ships[is::ix(i)].fuel = 1000;
            w.design_ratings[is::ix(i)].tank = 1000;
            ship(i).x = 1000, ship(i).y = static_cast<std::int16_t>(12800 + 1000 * i);
        }
        for (int k = 0; k < tanks; ++k) {
            ObjectRecord& o = tank(k);
            o.state = 1, o.extent = 288, o.x = static_cast<std::int16_t>(100 * k), o.y = 77;
            o.angle = 12, o.flame = 3, o.damage = 40;
        }
    }
    void fill(int pool, int n) {
        w.pools.resize(pool, static_cast<std::int16_t>(n));
        w.pools.set_in_use(pool, static_cast<std::int16_t>(n));
        for (int k = 0; k < n; ++k) w.pools.rec(pool, k) = ObjectRecord{};
    }
    ObjectRecord& ship(int i) { return w.pools.rec(kPoolShips, i); }
    ObjectRecord& tank(int k) { return w.pools.rec(kPool4, k); }
    std::vector<int> in_play() {
        std::vector<int> out;
        for (int k = 0; k < w.pools.records(kPool4); ++k) out.push_back(tank(k).state == 0 ? 1 : 0);
        return out;
    }
};

// Tank k stands whole at (x, y), not drawn yet.
void check_back(const ObjectRecord& o, int x, int y) {
    CHECK(o.state == 0);
    CHECK(o.x == x);
    CHECK(o.y == y);
    CHECK(o.scr_x == -1000);
    CHECK(o.scr_y == -1000);
    CHECK(o.fixed == 1);
    CHECK(o.damage == 0);
    CHECK(o.angle == 0);
    CHECK(o.flame == 0);
    CHECK(o.race_status == 0);
}

}  // namespace

TEST_CASE("race tanks: back at their places for a ship below 40 percent [BYTES seg12:0x5076-0x5035]") {
    Rig r(6, 3);  // Lazy Loop: entries 26 ... 28, also with its guns switched off
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{0, 0, 0});
    r.w.ships[1].fuel = 400;  // 40 percent is enough
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{0, 0, 0});
    CHECK(r.tank(0).x == 0);
    r.w.ships[1].fuel = 399;  // 39900/1000 = 39
    r.w.pools.set_in_use(kPool4, 1);
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{1, 1, 1});
    check_back(r.tank(0), 18500 - 144, 10000 - 144);
    check_back(r.tank(1), 12000 - 144, 15000 - 144);
    check_back(r.tank(2), 7000 - 144, 7000 - 144);
    CHECK(r.w.pools.in_use(kPool4) == 3);
    // A ship out of play wants none.
    Rig q(6, 3);
    q.w.ships[1].fuel = 0;
    q.ship(1).state = 1;
    return_race_tanks(q.c, q.w);
    CHECK(q.in_play() == std::vector<int>{0, 0, 0});
    // The Grand Prix has four, from entry 36 on.
    Rig p(6, 4);
    p.w.race.course = 2;
    p.w.ships[0].fuel = 0;
    return_race_tanks(p.c, p.w);
    check_back(p.tank(0), 16000 - 144, 5000 - 144);
    check_back(p.tank(3), 3000 - 144, 14000 - 144);
}

TEST_CASE("race tanks: not within 60 cells of any ship, but moved there already [BYTES seg12:0x4f78-0x4fc0 seg12:0x50c2-0x512a]") {
    Rig r(6, 3);
    r.w.ships[0].fuel = 0;
    r.ship(2).state = 1;  // a ship out of play keeps it away as well
    r.ship(2).x = 18356, r.ship(2).y = 9856 - 8 * 59;
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{0, 1, 1});
    CHECK(r.tank(0).x == 18356);
    CHECK(r.tank(0).y == 9856);
    CHECK(r.tank(0).fixed == 0);
    r.ship(2).y = 9856 - 8 * 60;
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{1, 1, 1});
}

TEST_CASE("race tanks: 10 s from the last pass with all of them in play [BYTES seg12:0x505f-0x5074 seg12:0x5039 seg12:0x513b-0x5151]") {
    Rig r(6, 3);
    r.w.ships[0].fuel = 0;
    for (int k = 0; k < 3; ++k) r.tank(k).state = 0;
    return_race_tanks(r.c, r.w);
    CHECK(r.w.tank_respawn_due == 110000u);
    r.tank(1).state = 1;
    r.g.now = 110000;  // at the deadline itself not yet
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{1, 0, 1});
    CHECK(r.w.tank_respawn_due == 110000u);
    r.g.now = 110001;
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{1, 1, 1});
    CHECK(r.w.tank_respawn_due == 110000u);  // the pass that brings it back leaves the deadline
    r.g.now = 110030;
    return_race_tanks(r.c, r.w);
    CHECK(r.w.tank_respawn_due == 120030u);
}

TEST_CASE("duel tank: one comes back at a drawn place while fewer than two are in play [BYTES seg12:0x5175-0x52d0]") {
    Rig r(7, 4);
    r.w.ships[1].fuel = 399;
    r.w.ships[2].fuel = 0;
    r.tank(0).race_status = 5;  // its pickup still dissolves
    is::shell::Rng same = r.rng;
    const int x = is::shell::rand_word(same) % 3200 * 8;
    const int y = is::shell::rand_word(same) % 3200 * 8;
    return_duel_tank(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{0, 1, 0, 0});
    check_back(r.tank(1), x, y);
    CHECK(r.rng.state() == same.state());  // one tank a call
    CHECK(r.host.calls.recounts == std::vector<std::array<int, 2>>{{4, -1}});
    return_duel_tank(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{0, 1, 1, 0});
    const std::uint32_t before = r.rng.state();
    return_duel_tank(r.c, r.w);  // two are in play
    CHECK(r.rng.state() == before);
    // Everybody has enough.
    Rig full(7, 4);
    return_duel_tank(full.c, full.w);
    CHECK(full.in_play() == std::vector<int>{0, 0, 0, 0});
    // No tank left but one that dissolves.
    Rig none(7, 1);
    none.w.ships[0].fuel = 0;
    none.tank(0).race_status = 1;
    return_duel_tank(none.c, none.w);
    CHECK(none.in_play() == std::vector<int>{0});
}

TEST_CASE("duel tank: the player's tick of 1500 ms brings it, in a duel alone [BYTES seg7:0xe71-0xe78]") {
    for (const int kind : {7, 6, 3}) {
        CAPTURE(kind);
        Rig r(kind, 4);
        for (int i = 0; i < 3; ++i) r.w.ships[is::ix(i)].alive = 1;
        r.w.ships[1].fuel = 0;
        r.w.ships[0].refresh_at.set(r.g.now + 1);
        player_tick(r.c);
        CHECK(r.in_play() == std::vector<int>{0, 0, 0, 0});  // not due
        r.w.ships[0].refresh_at.set(r.g.now);
        player_tick(r.c);
        CHECK(r.in_play() == std::vector<int>{kind == 7 ? 1 : 0, 0, 0, 0});
    }
}

TEST_CASE("duel tank: a place near a ship is written, refused, and the next low ship draws again [BYTES seg12:0x51d8-0x525a seg12:0x52d2-0x531f]") {
    Rig r(7, 3);
    r.w.ships[0].fuel = 0;
    r.w.ships[2].fuel = 0;
    is::shell::Rng same = r.rng;
    const int x = is::shell::rand_word(same) % 3200 * 8;
    const int y = is::shell::rand_word(same) % 3200 * 8;
    r.ship(1).x = static_cast<std::int16_t>(x), r.ship(1).y = static_cast<std::int16_t>(y);
    r.ship(1).state = 1;
    const int x2 = is::shell::rand_word(same) % 3200 * 8;
    const int y2 = is::shell::rand_word(same) % 3200 * 8;
    return_duel_tank(r.c, r.w);
    check_back(r.tank(0), x2, y2);
    CHECK(r.rng.state() == same.state());
    // With one low ship the refused place stays in the idle record.
    Rig q(7, 3);
    q.w.ships[0].fuel = 0;
    q.ship(1).x = static_cast<std::int16_t>(x), q.ship(1).y = static_cast<std::int16_t>(y);
    return_duel_tank(q.c, q.w);
    CHECK(q.in_play() == std::vector<int>{0, 0, 0});
    CHECK(q.tank(0).x == x);
    CHECK(q.tank(0).y == y);
}

TEST_CASE("tanks: a design without a tank counts as empty in a race and not at all in a duel [DESIGN ADR 0016 decision 4]") {
    Rig r(6, 3);
    r.w.design_ratings[0].tank = 0;
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{1, 1, 1});
    Rig q(7, 3);
    q.w.design_ratings[0].tank = 0;
    const std::uint32_t before = q.rng.state();
    return_duel_tank(q.c, q.w);
    CHECK(q.in_play() == std::vector<int>{0, 0, 0});
    CHECK(q.rng.state() == before);
}

TEST_CASE("tanks: a course without records for them, and a course that does not exist, leave the pass standing [DESIGN ADR 0016 decision 2]") {
    Rig r(6, 1);
    r.w.ships[0].fuel = 0;
    return_race_tanks(r.c, r.w);
    CHECK(r.in_play() == std::vector<int>{1});
    Rig q(6, 3);
    q.w.race.course = 9;
    q.w.ships[0].fuel = 0;
    return_race_tanks(q.c, q.w);
    CHECK(q.in_play() == std::vector<int>{0, 0, 0});
    CHECK(q.w.tank_respawn_due == 0u);  // no tanks: not even the deadline [BYTES seg12:0x4f66-0x4f6d]
}
