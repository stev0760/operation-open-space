// VIRUSES (src/world/viruses.h): the mover seg12:0x532c with its recharge clock DGROUP:0x1c2e, the
// spin, the strike search and the pair test, the cells seg10:0x58ce, and the hit, the death and the
// kill of a virus through the dispatcher and the strike, against numbers worked from the listings
// (work/analysis/m5/s5-viruses.md section 2 with s5-viruses-verify.md) and hazards-0001's charge
// ramp, animation rates, strike drops, death damages and the player's +1500 kill [ORACLE
// hazards-0001]. M5 stage 5 part B, track VIRUSES.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/collide.h"
#include "world/damage.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/update.h"
#include "world/viruses.h"

using namespace is::world;

namespace {

using Sound = std::tuple<int, int, int, int>;

// The frame's UpdateHost: the pair finder's answer, the draws and the sounds.
class FrameHost : public UpdateHost {
public:
    World* world = nullptr;
    std::uint16_t answer = 0xffffu;
    std::vector<std::int16_t> collided;                     // seg8:0x50aa's keys
    std::vector<std::pair<std::int16_t, std::int16_t>> at;  // DGROUP:0x943a / 0x943c at each call
    std::vector<std::tuple<std::int16_t, int, int, int>> drawn;
    std::vector<std::int16_t> drawn_src_x;
    std::vector<Sound> sounds;
    FrameGlobals* f = nullptr;
    World* frame_world(Pools& p) override { return world && &world->pools == &p ? world : nullptr; }
    std::uint16_t collide(std::int16_t pr) override {
        collided.push_back(pr);
        if (f) at.emplace_back(f->collider_pool, f->collider_rec);
        if (answer != 0xffffu) {
            CollideGlobals& c = collide_globals();
            c.a_pool = static_cast<std::int16_t>(pool_of(pr));
            c.a_rec = static_cast<std::int16_t>(rec_of(pr));
            c.b_pool = static_cast<std::int16_t>(answer >> 8);
            c.b_rec = static_cast<std::int16_t>(answer & 0xff);
        }
        return answer;
    }
    void draw_sprite(std::int16_t pr, int kind, int slot, int masked) override {
        drawn.emplace_back(pr, kind, slot, masked);
        drawn_src_x.push_back(world->pools.rec(pool_of(pr), rec_of(pr)).src_x);
    }
    void sound(int id, int pool, int rec, int mode) override { sounds.emplace_back(id, pool, rec, mode); }
    Blitter* blitter() override { return nullptr; }
};

// seg11:0xa234's calls out, recorded.
class RecLightning : public LightningHost {
public:
    std::vector<Sound> sounds;
    std::vector<std::tuple<int, int, int, int, std::int16_t>> dispatched;
    std::vector<std::pair<int, int>> overlays;
    void sound(int id, int a, int b, int mode) override { sounds.emplace_back(id, a, b, mode); }
    std::int16_t dispatch(int tp, int tr, int xp, int xr, std::int16_t amount) override {
        dispatched.emplace_back(tp, tr, xp, xr, amount);
        return 0;
    }
    void icon_overlay(int icon, int k) override { overlays.emplace_back(icon, k); }
    Point16 to_screen(std::int16_t x, std::int16_t y) override {
        return Point16{static_cast<std::int16_t>(x / 8), static_cast<std::int16_t>(y / 8)};
    }
    std::uint32_t current_time(std::uint32_t) override { return 4242; }
    std::int16_t team(const World&, int) override { return 0; }
};

// The VirusHost: the target-display answer, and the strikes either recorded or run for real on the
// recording LightningHost.
class TestVirusHost : public VirusHost {
public:
    bool shown_answer = false;
    std::vector<std::pair<int, int>> shown_calls;
    bool run_strikes = false;
    std::vector<std::tuple<int, int, int>> strikes;  // (i, tpool, trec)
    std::vector<std::int8_t> strike_charge;          // the virus's charge at each strike
    RecLightning lh;
    BoltState bs;
    bool shown(int pool, int rec) override {
        shown_calls.emplace_back(pool, rec);
        return shown_answer;
    }
    StrikeOutcome strike(UpdateCtx& c, World& w, int i, int tpool, int trec) override {
        strikes.emplace_back(i, tpool, trec);
        strike_charge.push_back(static_cast<std::int8_t>(w.pools.rec(kPool9, i).charge));
        if (run_strikes) return VirusHost::strike(c, w, i, tpool, trec);
        return StrikeOutcome::kStruck;
    }
    LightningHost& lightning() override { return lh; }
    BoltState& bolt() override { return bs; }
};

// A wave with n viruses as the template and the placement leave them, the player far away, and
// no other object in play.
struct Rig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    JoyState joy;
    JoyButtons jb;
    is::shell::Rng rng;
    FrameHost host;
    TestVirusHost vh;
    VirusState vs;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng}, f, view, host, joy, jb};

    explicit Rig(int n = 1) {
        host.world = &w;
        host.f = &f;
        g.now = 10000;
        g.player = 0;
        w.player = 0;
        w.size = 1;
        w.W = 640;
        w.H = 480;
        f.frame_cycle = 1;
        for (int p = 0; p < kPoolCount; ++p)
            if (w.pools.exists(p)) w.pools.set_in_use(p, 0);
        w.pools.set_in_use(kPoolShips, 1);
        ObjectRecord& s = w.pools.rec(kPoolShips, 0);
        s.x = 20000, s.y = 20000, s.mass = 160, s.extent = 264, s.owner_pool = -1;
        w.pools.resize(kPool9, static_cast<std::int16_t>(n));
        w.pools.set_in_use(kPool9, static_cast<std::int16_t>(n));
        for (int i = 0; i < n; ++i) {
            ObjectRecord& v = V(i);
            // The template at Size 1 [BYTES seg10:0x11ec-0x12a7] and a placement [BYTES seg10:0xa26-0xb93]
            v.size = 38, v.extent = 296, v.gap = 4, v.mass = 360, v.state = 0, v.hit_sound = 0x12;
            v.radar_brush = 6, v.max_damage = 80, v.blast_size = 4, v.owner_pool = -1;
            v.on_damage.set(kDamageGeneric);
            v.on_destroy.set(kDestroyGeneric);
            v.x = static_cast<std::int16_t>(4000 + 3000 * i), v.y = 4000;
            v.vx = 0, v.vy = 0;
        }
    }
    ObjectRecord& V(int i) { return w.pools.rec(kPool9, i); }
    void pass() { move_viruses(c, w, vs, vh); }
    // A target object of pool p at the given offset from virus 0, in play, with a mass.
    ObjectRecord& target(int p, int r, int dx, int dy, std::int16_t mass = 100) {
        if (w.pools.records(p) <= r) w.pools.resize(p, static_cast<std::int16_t>(r + 1));
        if (w.pools.in_use(p) <= r) w.pools.set_in_use(p, static_cast<std::int16_t>(r + 1));
        ObjectRecord& o = w.pools.rec(p, r);
        o.state = 0, o.mass = mass, o.owner_pool = -1, o.extent = 64;
        o.x = static_cast<std::int16_t>(V(0).x + dx), o.y = static_cast<std::int16_t>(V(0).y + dy);
        return o;
    }
};

// The number of rand() draws between two Rng states (at most 64).
int draws(is::shell::Rng before, const is::shell::Rng& after) {
    for (int n = 0; n <= 64; ++n) {
        if (before.state() == after.state()) return n;
        before.rand();
    }
    return -1;
}

// A state whose next rand() % 100 satisfies `pred`.
template <class Pred>
std::uint32_t state_where(Pred pred) {
    for (std::uint32_t s = 1;; ++s) {
        is::shell::Rng r;
        r.set_state(s);
        if (pred(r.rand() % 100)) return s;
    }
}

}  // namespace

// ---- the small pieces

TEST_CASE("viruses: the key is sext8(i) | 0x900 [BYTES seg12:0x5424-0x5428 seg12:0x559a-0x559e]") {
    CHECK(virus_key(0) == 0x900);
    CHECK(virus_key(16) == 0x910);
    CHECK(virus_key(127) == 0x97f);
    CHECK(virus_key(128) == static_cast<std::int16_t>(0xff80));  // `cbw` of 0x80, AH | 9 = 0xff
}

TEST_CASE("viruses: the spin step max(c, 12), -12 for a negative charge (verified claim 14) [BYTES seg12:0x5540-0x5556]") {
    CHECK(virus_spin_step(0) == 12);
    CHECK(virus_spin_step(11) == 12);
    CHECK(virus_spin_step(12) == 12);
    CHECK(virus_spin_step(13) == 13);
    CHECK(virus_spin_step(100) == 100);
    CHECK(virus_spin_step(127) == 127);
    CHECK(virus_spin_step(-1) == -12);
    CHECK(virus_spin_step(-128) == -12);
}

TEST_CASE("viruses: the spin takes the cell before the step and drops the overshoot (verified claims 13, 15) [BYTES seg12:0x552a-0x5582]") {
    ObjectRecord v{};
    v.angle = 850;
    v.charge = 100;
    virus_spin(v);
    CHECK(v.frame == 8);
    CHECK(v.angle == 0);  // 950 > 899: 0, not 50
    virus_spin(v);
    CHECK(v.frame == 0);
    CHECK(v.angle == 100);
    v.angle = 5;
    v.charge = static_cast<std::uint8_t>(-3);
    virus_spin(v);
    CHECK(v.frame == 0);
    CHECK(v.angle == 899);  // -7 < 0: 899
    v.angle = 899;
    v.charge = 0;
    virus_spin(v);
    CHECK(v.frame == 8);
    CHECK(v.angle == 0);  // 911 > 899
}

// ---- the recharge

TEST_CASE("viruses: the first pass of the process recharges at once, then one per 1000 ms with the strict compare (verified claims 11, 12) [BYTES seg12:0x54dc-0x54f8 seg12:0x5607-0x5629]") {
    Rig r(2);
    r.V(1).state = 1;  // a dead virus gains nothing
    r.V(1).charge = 7;
    r.pass();
    CHECK(r.V(0).charge == 1);
    CHECK(r.V(1).charge == 7);
    CHECK(r.vs.recharge_due == 11000u);
    r.g.now = 11000;  // 11000 < 11000 fails
    r.pass();
    CHECK(r.V(0).charge == 1);
    CHECK(r.vs.recharge_due == 11000u);
    r.g.now = 11001;
    r.pass();
    CHECK(r.V(0).charge == 2);
    CHECK(r.vs.recharge_due == 12001u);
    // The cap: a signed charge of 100 stays, 99 rises to 100.
    r.V(0).charge = 99;
    r.g.now = 12002;
    r.pass();
    CHECK(r.V(0).charge == 100);
    r.g.now = 13003;
    r.pass();
    CHECK(r.V(0).charge == 100);
    // A negative charge rises too (`inc byte`, the cap a signed compare).
    r.V(0).charge = static_cast<std::uint8_t>(-5);
    r.g.now = 14004;
    r.pass();
    CHECK(static_cast<std::int8_t>(r.V(0).charge) == -4);
}

TEST_CASE("viruses: no pool-9 record in use leaves the clock as it is [BYTES seg12:0x5607-0x5609]") {
    Rig r(1);
    r.w.pools.set_in_use(kPool9, 0);
    r.pass();
    CHECK(r.vs.recharge_due == 0u);
}

TEST_CASE("viruses: the charge carries across waves, the clock across the process [BYTES seg10:0x11ec-0x12a7 seg10:0xa26-0xb93 seg12:0x5626]") {
    // The template and the placement write neither +0x50 nor +0x1e (verified claim 9): a record
    // keeps what the last wave left; DGROUP:0x1c2e is never reset at a wave start.
    Rig r(1);
    r.V(0).charge = 57;
    r.V(0).damage = 90;
    r.vs.recharge_due = 50000;
    r.g.now = 10000;  // a later wave's clock below the old deadline: no recharge until it passes
    r.pass();
    CHECK(r.V(0).charge == 57);
    CHECK(r.V(0).damage == 90);
    CHECK(r.vs.recharge_due == 50000u);
}

TEST_CASE("viruses: hazards-0001's ramp: 2 to 4 in the first seconds, +1 about every 1.01 s, cap 100 [ORACLE hazards-0001]") {
    Rig r(1);
    // Off screen, 36 frames a second on the port's millisecond clock.
    std::vector<std::uint32_t> steps;
    std::uint8_t last = 0;
    std::map<int, int> at;  // charge at each half second after the first pass
    const std::uint32_t t0 = r.g.now;
    for (int k = 0; k < 36 * 130; ++k) {
        r.g.now = t0 + static_cast<std::uint32_t>(std::lround(k * 1000.0 / 36.0));
        r.f.frame_cycle = static_cast<std::int16_t>((k + 1) % 55);
        r.pass();
        if (r.V(0).charge != last) {
            steps.push_back(r.g.now);
            last = r.V(0).charge;
        }
        const std::uint32_t dt = r.g.now - t0;
        if (dt % 500 < 28) at[static_cast<int>(dt / 500)] = r.V(0).charge;
    }
    // The first pass of a fresh process gives 1 at once, then one a second: 2 at 1.5 s, 4 at
    // 3.5 s, the oracle's first samples of 2 to 4.
    CHECK(at[1] == 1);
    CHECK(at[3] == 2);
    CHECK(at[7] == 4);
    CHECK(r.V(0).charge == 100);
    std::vector<std::uint32_t> d;
    for (std::size_t k = 1; k < steps.size(); ++k) d.push_back(steps[k] - steps[k - 1]);
    std::sort(d.begin(), d.end());
    const std::uint32_t median = d[d.size() / 2];
    CHECK(median > 1000u);  // strictly after the deadline
    CHECK(median <= 1030u);
    CHECK(std::abs(static_cast<int>(median) - 1010) <= 20);  // the oracle's 1.01 s
}

// ---- the spin and the animation rate

TEST_CASE("viruses: the spin runs on screen or shown in a display, else frame and angle stay (verified claim 16) [BYTES seg12:0x5500-0x551a]") {
    Rig r(1);
    r.V(0).angle = 300;
    r.V(0).frame = 7;
    r.pass();  // off screen, not shown
    CHECK(r.vh.shown_calls == std::vector<std::pair<int, int>>{{9, 0}});
    CHECK(r.V(0).angle == 300);
    CHECK(r.V(0).frame == 7);
    r.vh.shown_answer = true;  // the player's target in a target view
    r.pass();
    CHECK(r.V(0).frame == 3);
    CHECK(r.V(0).angle == 312);
    CHECK(r.host.drawn.empty());  // shown, but off screen: no draw
    // On screen the display test is not asked.
    r.vh.shown_calls.clear();
    r.V(0).on_screen = 1;
    r.pass();
    CHECK(r.vh.shown_calls.empty());
    CHECK(r.V(0).angle == 324);
}

TEST_CASE("viruses: hazards-0001's cell periods by charge band, at the oracle's frame period [ORACLE hazards-0001]") {
    // The oracle's medians: 202 ms at charge 0-9, 162 at 10-19, 101 at 20-29, 81 at 30-39, 60 at
    // 40-49, 40 at 50-79 and 20 (the video's step, a lower bound) from 90. 202 ms at 100 / 12 cells
    // per step gives the oracle's frame period, 24.24 ms; the model's medians at that period lie
    // within one frame of the oracle's.
    Rig r(1);
    r.V(0).on_screen = 1;
    const double T = 202.0 / (100.0 / 12.0);
    std::map<int, std::vector<double>> band;  // band -> cell periods (ms)
    std::int16_t cell = r.V(0).frame;
    double since = 0;
    for (int k = 0; k < 4800; ++k) {  // about 116 s
        const double t = k * T;
        r.g.now = 10000u + static_cast<std::uint32_t>(std::lround(t));
        r.f.frame_cycle = static_cast<std::int16_t>((k + 1) % 55);
        r.pass();
        if (r.V(0).frame != cell) {
            const int c = static_cast<std::int8_t>(r.V(0).charge);
            const int b = c < 50 ? c / 10 : c < 80 ? 5 : c >= 90 ? 6 : -1;
            if (b >= 0 && k > 0) band[b].push_back(t - since);
            cell = r.V(0).frame;
            since = t;
        }
    }
    const double oracle[7] = {202, 162, 101, 81, 60, 40, 20};
    for (int b = 0; b < 7; ++b) {
        std::vector<double>& v = band[b];
        REQUIRE(!v.empty());
        std::sort(v.begin(), v.end());
        const double median = v[v.size() / 2];
        INFO("band " << b << ": " << median << " ms against " << oracle[b]);
        if (b == 6)
            CHECK(median >= 20.0);  // the oracle's value is the video's lower bound
        CHECK(std::fabs(median - oracle[b]) <= T + 0.5);
    }
}

// ---- the move and the draw

TEST_CASE("viruses: off screen three steps on every third frame, on screen one step and the draw (verified claims 17, 18) [BYTES seg12:0x5417-0x5438 seg12:0x559a-0x55ec]") {
    Rig r(1);
    r.V(0).vx = 25, r.V(0).vy = 10;  // |vx| + |vy| = 35 >= 30: each axis one toward 0
    r.f.frame_cycle = 1;
    r.pass();
    CHECK(r.V(0).x == 4000);
    CHECK(r.V(0).vx == 25);
    r.f.frame_cycle = 3;
    r.pass();
    CHECK(r.V(0).vx == 24);
    CHECK(r.V(0).vy == 9);
    CHECK(r.V(0).x == 4000 + 3 * 24);
    CHECK(r.V(0).y == 4000 + 3 * 9);
    CHECK(r.host.drawn.empty());
    // On screen: one step whatever DGROUP:0x9142, the cell of the angle before the step, the draw.
    r.f.frame_cycle = 1;
    r.V(0).on_screen = 1;
    r.V(0).angle = 456;
    r.pass();
    CHECK(r.V(0).vx == 23);  // 24 + 9 = 33 >= 30
    CHECK(r.V(0).x == 4072 + 23);
    CHECK(r.V(0).frame == 4);
    CHECK(r.V(0).src_x == (38 + 4) * 4 + 4);
    CHECK(r.V(0).src_y == 4);
    REQUIRE(r.host.drawn.size() == 1);
    CHECK(r.host.drawn[0] == std::make_tuple(std::int16_t{0x900}, 1, kSlotVirus, 0));
    CHECK(r.host.drawn_src_x[0] == 172);
    // No sound of its own [BYTES seg12:0x532c-0x5635].
    CHECK(r.host.sounds.empty());
}

// ---- the strike search

TEST_CASE("viruses: no search at a charge of 20 or off screen (verified claim 19) [BYTES seg12:0x55f1-0x55fa]") {
    Rig r(1);
    r.vs.recharge_due = 0xffffffffu;  // no recharge in these passes
    r.target(kPoolIcons, 0, 400, 0);
    r.V(0).charge = 20;
    r.V(0).on_screen = 1;
    r.pass();
    CHECK(r.vh.strikes.empty());
    r.V(0).charge = 21;
    r.V(0).on_screen = 0;
    r.pass();
    CHECK(r.vh.strikes.empty());
    r.V(0).on_screen = 1;
    r.pass();
    CHECK(r.vh.strikes == std::vector<std::tuple<int, int, int>>{{0, kPoolIcons, 0}});
}

TEST_CASE("viruses: icons and missiles are struck without a draw, others by charge > rand() % 100 (verified claims 20-22) [BYTES seg12:0x5343-0x5414]") {
    Rig r(1);
    r.vs.recharge_due = 0xffffffffu;
    r.V(0).on_screen = 1;
    r.V(0).charge = 50;
    r.target(kPoolIcons, 0, 0, 1000);
    r.target(kPoolMissiles, 0, 1000, 0);
    // Pool 3: the first qualifying rock is the only one looked at, struck or not.
    r.target(kPoolRocks, 0, 0, -1000);
    r.target(kPoolRocks, 1, -1000, 0);
    // A draw that fails (49 >= 50 is not below the charge? 49 < 50 strikes; take 50, which fails).
    r.rng.set_state(state_where([](int v) { return v == 50; }));
    const is::shell::Rng before = r.rng;
    r.pass();
    CHECK(r.vh.strikes == std::vector<std::tuple<int, int, int>>{{0, kPoolIcons, 0}, {0, kPoolMissiles, 0}});
    CHECK(draws(before, r.rng) == 1);  // one rand() for pool 3, none for 0 and 6
    // A draw below the charge strikes the first rock.
    r.vh.strikes.clear();
    r.rng.set_state(state_where([](int v) { return v == 49; }));
    r.pass();
    CHECK(r.vh.strikes ==
          std::vector<std::tuple<int, int, int>>{{0, kPoolIcons, 0}, {0, kPoolRocks, 0}, {0, kPoolMissiles, 0}});
}

TEST_CASE("viruses: the search skips dead, massless, pool-9, virused-icon and far records [BYTES seg12:0x5366-0x53ca]") {
    Rig r(2);
    r.vs.recharge_due = 0xffffffffu;
    r.V(0).on_screen = 1;
    r.V(0).charge = 100;
    r.V(1).x = r.V(0).x + 100;  // another virus next to it: pool 9 is never a target
    r.V(1).y = r.V(0).y;
    r.target(kPoolIcons, 0, 0, 100).capturable = 2;  // already virused
    r.target(kPoolIcons, 1, 0, 200).state = 1;
    r.target(kPoolIcons, 2, 0, 300, 0);           // mass 0
    r.target(kPoolIcons, 3, 0, 1600);             // 200 cells: out of range
    r.target(kPoolIcons, 4, 0, 1592);             // 199 cells: struck
    r.pass();
    CHECK(r.vh.strikes == std::vector<std::tuple<int, int, int>>{{0, kPoolIcons, 4}});
}

TEST_CASE("viruses: the charge is re-read per pool, the ship pool and pool 7 are targets [BYTES seg12:0x53e4-0x53ef seg12:0x5407-0x540d]") {
    // A strike in pool 3 that drains the charge makes the later pools' draws fail: the strike runs
    // for real on the recording LightningHost.
    Rig r(1);
    r.vs.recharge_due = 0xffffffffu;
    r.vh.run_strikes = true;
    r.V(0).on_screen = 1;
    r.V(0).charge = 100;
    r.target(kPoolRocks, 0, 0, 400);
    r.target(kPool7, 0, 400, 0, 800);
    ObjectRecord& s = r.w.pools.rec(kPoolShips, 0);
    s.x = r.V(0).x - 400, s.y = r.V(0).y, s.state = 0;
    r.rng.set_state(state_where([](int v) { return v == 0; }));
    r.pass();
    // The rock is struck (100 > 0); the bolt is then up (DGROUP:0x1016 != 0), so pools 7 and 14
    // draw their rand() and the strike refuses.
    REQUIRE(r.vh.strikes.size() >= 1);
    CHECK(std::get<1>(r.vh.strikes[0]) == kPoolRocks);
    CHECK(r.vh.lh.dispatched.size() == 1);
    CHECK(r.vh.bs.pending != 0);
    for (std::size_t k = 1; k < r.vh.strikes.size(); ++k) CHECK(r.vh.strike_charge[k] < 100);
}

TEST_CASE("viruses: the strike from a virus: BOLT at the virus, A = rand % (c / 2) + c / 3, the dispatch, both charges [BYTES seg11:0xa27a-0xa45a]") {
    Rig r(1);
    r.vs.recharge_due = 0xffffffffu;
    r.vh.run_strikes = true;
    r.V(0).on_screen = 1;
    r.V(0).charge = 100;
    ObjectRecord& rock = r.target(kPoolRocks, 0, 0, 400);
    r.rng.set_state(state_where([](int v) { return v == 0; }));
    r.pass();
    REQUIRE(r.vh.lh.dispatched.size() == 1);
    const auto [tp, tr, xp, xr, amount] = r.vh.lh.dispatched[0];
    CHECK(tp == kPoolRocks);
    CHECK(tr == 0);
    CHECK(xp == kPool9);
    CHECK(xr == 0);
    const int A = (amount - 2000) * 2;  // A / 2 + 2000; A even or odd: the virus lost A
    const int lost = 100 - static_cast<std::int8_t>(r.V(0).charge);
    CHECK(lost >= 33);
    CHECK(lost <= 82);
    CHECK((lost / 2 + 2000) == amount);
    CHECK(rock.charge == static_cast<std::uint8_t>((lost * 3 / 5) & 0xff));
    CHECK(std::abs(A - lost) <= 1);
    CHECK(r.vh.lh.sounds.size() == 1);
    CHECK(r.vh.lh.sounds[0] == Sound{0x22, kPool9, 0, 1});
    CHECK(r.f.collider_pool == kPool9);
    CHECK(r.f.collider_rec == 0);
}

TEST_CASE("viruses: hazards-0001's drop at a strike: 100 -> 18 ... 67, the oracle's 100 -> 32 inside [ORACLE hazards-0001]") {
    int lo = 1000, hi = -1000;
    bool saw68 = false;
    for (int r = 0; r < 32768; ++r) {
        bool ok = true;
        const int A = strike_amount(kPool9, 100, r, &ok);
        REQUIRE(ok);
        lo = std::min(lo, A), hi = std::max(hi, A);
        if (A == 68) saw68 = true;
    }
    CHECK(lo == 33);
    CHECK(hi == 82);
    CHECK(saw68);  // 100 -> 32
    // At the strike threshold c = 21: c / 2 = 10, c / 3 = 7: 7 ... 16.
    bool ok = true;
    CHECK(strike_amount(kPool9, 21, 0, &ok) == 7);
    CHECK(strike_amount(kPool9, 21, 9, &ok) == 16);
}

TEST_CASE("viruses: a virus striking an icon viruses it before the dispatch [BYTES seg11:0xa3ca-0xa3e0]") {
    Rig r(1);
    r.vs.recharge_due = 0xffffffffu;
    r.vh.run_strikes = true;
    r.V(0).on_screen = 1;
    r.V(0).charge = 30;
    r.target(kPoolIcons, 2, 0, 400);
    const is::shell::Rng before = r.rng;
    r.pass();
    CHECK(r.vh.lh.overlays == std::vector<std::pair<int, int>>{{2, 0}});
    REQUIRE(r.vh.lh.dispatched.size() == 1);
    CHECK(std::get<0>(r.vh.lh.dispatched[0]) == kPoolIcons);
    (void)before;
}

// ---- the pair test

TEST_CASE("viruses: the pair test on screen and not collided, the virus as caller (verified claim 24) [BYTES seg12:0x543d-0x54b8]") {
    Rig r(1);
    r.vs.recharge_due = 0xffffffffu;
    r.pass();  // off screen: no pair test
    CHECK(r.host.collided.empty());
    r.V(0).on_screen = 1;
    r.V(0).collided = 1;
    r.pass();
    CHECK(r.host.collided.empty());
    r.V(0).collided = 0;
    r.pass();
    REQUIRE(r.host.collided == std::vector<std::int16_t>{0x900});
    CHECK(r.host.at[0] == std::make_pair(std::int16_t{9}, std::int16_t{0}));
    // A hit: the response and the dispatch with the virus as T (CRACK.WAV 0x12 at the virus).
    r.host.collided.clear();
    ObjectRecord& s = r.w.pools.rec(kPoolShips, 0);
    s.x = r.V(0).x + 200, s.y = r.V(0).y, s.on_screen = 1, s.state = 0, s.vx = -40;
    s.on_damage.set(kDamageShip);
    r.host.answer = static_cast<std::uint16_t>(pool_rec(kPoolShips, 0));
    r.pass();
    REQUIRE(r.host.collided.size() == 1);
    bool crack = false;
    for (const Sound& snd : r.host.sounds)
        if (snd == Sound{0x12, kPool9, 0, 1}) crack = true;
    CHECK(crack);
}

// ---- the hit, the death and the kill (collide.h dispatch, missile.h generic_on_damage)

namespace {

class KillCalls : public CollideHost {
public:
    std::vector<Sound> sounds;
    std::vector<std::tuple<int, int, int, int>> messages;
    std::vector<std::pair<int, int>> destroyed;
    void sound(int id, int pool, int rec, int mode) override { sounds.emplace_back(id, pool, rec, mode); }
    void message(int ship, int pool, int rec, int code) override { messages.emplace_back(ship, pool, rec, code); }
    void on_destroy(int pool, int rec) override { destroyed.emplace_back(pool, rec); }
};

struct KillRig {
    World w;
    WaveGlobals g;
    CollideGlobals c;
    KillCalls h;
    ViewState view;
    VisibilityGlobals vis;
    is::shell::Rng rng;
    std::int16_t collider_pool = 0, collider_rec = 0, rock_heat = 0;
    CollideCtx x{w, g, c, h, view, &vis, rng, collider_pool, collider_rec, rock_heat};
    KillRig() {
        w.size = 1;
        w.player = 0;
        w.last_ship = 0;
        w.player_game = 1;
        w.roster.assign(1, RosterRecord{});
        g.now = 100000;
        w.pools.set_in_use(kPoolShips, 1);
        w.pools.resize(kPool9, 1);
        w.pools.set_in_use(kPool9, 1);
        ShipRecord& s = w.ships[0];
        s.alive = 1;
        s.roster_index = 0;
        s.engine_health = 82, s.gun_health = 81, s.thruster_health = 82, s.special_health = 81;
        DesignRating& d = w.design_ratings[0];
        d.armor4a = 8, d.armor5a = 6, d.armor4b = 8, d.armor5b = 6;
        d.captures = 1;
        ObjectRecord& p = w.pools.rec(kPoolShips, 0);
        p.size = 33, p.extent = 264, p.mass = 160, p.owner_pool = -1, p.on_damage.set(kDamageShip);
        ObjectRecord& v = w.pools.rec(kPool9, 0);
        v.size = 38, v.extent = 296, v.gap = 4, v.mass = 360, v.hit_sound = 0x12, v.max_damage = 80;
        v.owner_pool = -1;
        v.on_damage.set(kDamageGeneric);
        v.on_destroy.set(kDestroyGeneric);
    }
    ObjectRecord& V() { return w.pools.rec(kPool9, 0); }
};

}  // namespace

TEST_CASE("viruses: death above a damage of 80; a dead virus is destroyed again by every hit (Omission 3) [BYTES seg7:0x265e-0x26b8] [ORACLE hazards-0001]") {
    KillRig r;
    struct NoHost : MissileHost {
        int destroys = 0;
        void on_destroy(int, int) override { ++destroys; }
    } h;
    r.V().damage = 76;
    CHECK(generic_on_damage(r.w.pools, kPool9, 0, 4, h) == 0);  // 80 is not above 80
    CHECK(h.destroys == 0);
    // hazards-0001's deaths came at 82, 83, 84, 90 and 96: hits of 4 to 20 past 80.
    CHECK(generic_on_damage(r.w.pools, kPool9, 0, 6, h) == 1);
    CHECK(r.V().damage == 86);
    CHECK(h.destroys == 1);
    CHECK(generic_on_damage(r.w.pools, kPool9, 0, 4, h) == 1);  // pool 9 skips the "already past" exit
    CHECK(r.V().damage == 90);
    CHECK(h.destroys == 2);
    // Any other generic record past its limit returns at once.
    r.w.pools.resize(kPoolMissiles, 1);
    ObjectRecord& m = r.w.pools.rec(kPoolMissiles, 0);
    m.max_damage = 10, m.damage = 11;
    CHECK(generic_on_damage(r.w.pools, kPoolMissiles, 0, 5, h) == 0);
    CHECK(m.damage == 11);
}

TEST_CASE("viruses: the player's kill through the dispatcher: +1500 and message 0x5b, CRACK.WAV at the virus [BYTES seg8:0x6432-0x6459 seg8:0x6790-0x67c3 seg8:0x7c11-0x7c3b] [ORACLE hazards-0001]") {
    KillRig r;
    r.V().damage = 78;
    r.collider_pool = kPoolShips;
    r.collider_rec = 0;
    const std::uint32_t score = r.w.score;
    const std::int16_t res = dispatch(r.x, kPool9, 0, kPoolShips, 0, 10);  // the player rams it
    CHECK(res == 1);
    CHECK(r.w.score == score + 1500u);  // 1000 of the dispatcher, P[9] = 500 of the kill scorer
    CHECK(r.h.destroyed == std::vector<std::pair<int, int>>{{kPool9, 0}});
    bool line = false;
    for (const auto& m : r.h.messages)
        if (m == std::make_tuple(0, 7, 0, 0x5b)) line = true;
    CHECK(line);
    CHECK(std::find(r.h.sounds.begin(), r.h.sounds.end(), Sound{0x12, kPool9, 0, 1}) != r.h.sounds.end());
}

TEST_CASE("viruses: a hit that does not kill scores W[9]·a on the rating only [BYTES seg8:0x7c84-0x7c88]") {
    KillRig r;
    r.collider_pool = kPoolShips;
    const std::uint32_t score = r.w.score, rating = r.w.rating;
    CHECK(dispatch(r.x, kPool9, 0, kPoolShips, 0, 10) == 0);
    CHECK(r.w.score == score);
    CHECK(r.w.rating == rating + 30u);  // W[9] = 3 [BYTES DGROUP:0xb38]
    CHECK(r.V().damage == 10);
}

TEST_CASE("viruses: a computer ship's kill scores nothing for the player [BYTES seg8:0x6790-0x67ac]") {
    KillRig r;
    r.w.last_ship = 1;
    r.w.pools.set_in_use(kPoolShips, 2);
    r.w.ships[1].alive = 1;
    r.w.pools.rec(kPoolShips, 1).owner_pool = -1;
    r.V().damage = 78;
    r.collider_pool = kPoolShips;
    r.collider_rec = 1;
    const std::uint32_t score = r.w.score;
    CHECK(dispatch(r.x, kPool9, 0, kPoolShips, 1, 10) == 1);
    CHECK(r.w.score == score);
    for (const auto& m : r.h.messages) CHECK(std::get<3>(m) != 0x5b);
}

TEST_CASE("viruses: a bolt from a virus on the player: A / 2 with the 2000 flag, the lamps, the lock-out [BYTES seg8:0x5e5f-0x5e72 seg8:0x6885-0x68e9] [ORACLE hazards-0001]") {
    // hazards-0001: a strike of 68 points (100 -> 32) lowered three lamps by -4, -5, -4, about one
    // lamp point per 15 charge points lost. Here a = 68 / 2 = 34; seg8:0x45e0: 34·7/8 = 29, the
    // player at Complex 0: 6·29/8 = 21, an attacker that is no shot: 21·3/4 = 15, v = 30; the
    // lamps lose 30 / 8 = 3, 30 / 6 = 5, 3, 5 with TRANSFORMER's divisors, the oracle's design
    // lost 4, 5, 4: 4.5 a lamp on average against 68 / 15 = 4.5.
    KillRig r;
    r.collider_pool = kPool9;
    r.collider_rec = 0;
    dispatch(r.x, kPoolShips, 0, kPool9, 0, static_cast<std::int16_t>(68 / 2 + 2000));
    const ShipRecord& s = r.w.ships[0];
    CHECK(82 - s.engine_health == 3);
    CHECK(81 - s.gun_health == 5);
    CHECK(82 - s.thruster_health == 3);
    CHECK(81 - s.special_health == 5);
    // The lock-out max(25a, 900) = 900 ms from now, the tumble flag.
    CHECK(s.lockout.get() == r.g.now + 900u);
    CHECK(s.tumbling == 1);
    // The ship's own charge is not the strike's business: the dispatcher leaves it.
    CHECK(r.w.pools.rec(kPoolShips, 0).charge == 0);
}

// ---- the cells

TEST_CASE("viruses: seg10:0x58ce(1) builds slot 0x16 once: #340, 383 x 47, nine cells at 5 + 42k [BYTES seg10:0x58db-0x5b26]") {
    RecordingBlitter out;
    ImageSlotTable images{};
    build_virus_cells(out, images, 1, 1);
    REQUIRE(out.images.size() == 2);
    CHECK(out.images[0].graphic == kGraphicVirus);
    const DcId src = out.images[0].id;
    CHECK(out.images[1].w == 383);
    CHECK(out.images[1].h == 47);
    const DcId slot = images[kSlotVirus];
    CHECK(slot == out.images[1].id);
    REQUIRE(out.calls.size() == 10);
    CHECK(out.calls[0].op == BlitCall::kPatBlt);
    CHECK(out.calls[0].rop == kBlackness);
    for (int k = 0; k < 9; ++k)
        CHECK(out.calls[static_cast<std::size_t>(1 + k)] == bit_blt_call(slot, 5 + 42 * k, 5, 37, 37, src, 37 * k, 0, kSrcCopy));
    CHECK(out.deleted == std::vector<DcId>{src});
    // A second call with the slot full does nothing.
    build_virus_cells(out, images, 1, 1);
    CHECK(out.images.size() == 2);
    CHECK(out.calls.size() == 10);
}
