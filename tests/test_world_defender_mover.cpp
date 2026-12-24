// The defenders' mover seg8:0x8256 and their shot seg8:0x90fa (M5 stage 5, track MOVER):
// src/world/defender_mover.h against numbers worked from the listing (docs/re/defenders.md
// section 3; work/analysis/m5/s5-defenders.md with s5-defenders-verify.md) and the entry words
// ships-0006 watched every 20 ms [ORACLE ships-0006]: the launch's first frames of two
// defenders in run e1 and an owned defender's orbit round the player in run f3, frame by frame.
#include <array>
#include <cstdint>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/defender_mover.h"
#include "world/defenders.h"
#include "world/effects.h"
#include "world/flight.h"
#include "world/pilot.h"
#include "world/shots.h"
#include "world/update.h"

using namespace is::world;

namespace {

using Sound = std::tuple<int, int, int, int>;

class MoverHost : public UpdateHost {
public:
    World* world = nullptr;
    std::uint16_t answer = 0xffffu;
    std::vector<std::int16_t> asked;  // seg8:0x50aa's operands
    std::vector<std::pair<std::int16_t, std::int16_t>> asked_colliders;  // (DGROUP:0x943a, 0x943c) at each ask
    std::vector<Sound> sounds;
    ShotState slots;
    World* frame_world(Pools& p) override { return world && &world->pools == &p ? world : nullptr; }
    // The pair finder's answer; the pair words as seg8:0x6afa leaves them (the caller A).
    std::uint16_t collide(std::int16_t pr) override {
        asked.push_back(pr);
        if (frame_ctx) asked_colliders.emplace_back(frame_ctx->f.collider_pool, frame_ctx->f.collider_rec);
        if (answer != 0xffffu) {
            CollideGlobals& c = collide_globals();
            c.a_pool = static_cast<std::int16_t>(pool_of(pr));
            c.a_rec = static_cast<std::int16_t>(rec_of(pr));
            c.b_pool = static_cast<std::int16_t>(answer >> 8);
            c.b_rec = static_cast<std::int16_t>(answer & 0xff);
        }
        return answer;
    }
    void sound(int id, int pool, int rec, int mode) override { sounds.emplace_back(id, pool, rec, mode); }
    ShotState& shots() override { return slots; }
    Blitter* blitter() override { return nullptr; }
};

struct Rig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    JoyState joy;
    JoyButtons jb;
    is::shell::Rng rng;
    MoverHost host;
    UpdateCtx u{FlightCtx{w.pools, w.ships, g, keys, host, rng}, f, view, host, joy, jb};
    DefenderTable t;
    DefenderMoverState s;
    EffectState fx;
    DefenderMoverLinks links;
    DefenderMoverCtx c{u, w, t, s, fx, links};
    std::vector<std::pair<int, int>> draws;           // (k, brush)
    std::vector<std::tuple<int, int, int, int>> orders;  // seg8:0x9028's calls
    Rig() {
        host.world = &w;
        g.now = 100000;
        g.player = 0;
        w.player = 0;
        w.wave = 1;
        w.score_level = 0;
        view.play_w = 640;
        view.play_h = 480;
        w.pools.resize(2, 8);  // one unit: 8 pool-2 records
        w.pools.set_in_use(2, 1);
        for (int i = 0; i < 8; ++i) w.pools.rec(2, i).state = 1;  // the template's `state` 1
        // Icon 0 in play, at rest.
        w.pools.rec(0, 0).state = 0;
        w.pools.rec(0, 0).x = 10000;
        w.pools.rec(0, 0).y = 12000;
        // The player ship 0 in play.
        w.pools.rec(kPoolShips, 0).state = 0;
        w.pools.rec(kPoolShips, 0).x = 4000;
        w.pools.rec(kPoolShips, 0).y = 4000;
        links.draw = [this](int k, int brush) { draws.emplace_back(k, brush); };
        links.target_change = [this](int k, int st, int p, int r) { orders.emplace_back(k, st, p, r); };
    }
    Defender& E(int k) { return t.at(k); }
    ObjectRecord& D(int k) { return w.pools.rec(2, k); }
    // seg8:0x9464's writes for icon 0's record k (defenders.md 1.3) with the template's gain.
    void launch(int k, std::int16_t gain = 17) {
        Defender& e = E(k);
        e.ox = -48;
        e.oy = -240;
        e.state = 0;
        e.row = 0;
        e.gain = gain;
        e.owner_pool = 0;
        e.owner_rec = 0;
        e.target_pool = 0;
        e.target_rec = 0;
        D(k).vx = 70;
        D(k).vy = -130;
        D(k).state = 0;
        D(k).damage = 0;
        if (w.pools.in_use(2) <= k) w.pools.set_in_use(2, static_cast<std::int16_t>(k + 1));
    }
    void frame(std::uint32_t dt = 20) {
        g.now += dt;
        move_defenders(c);
    }
};

// The guard log's lines (world.h set_guard_todo), restored at the end of the scope.
struct GuardLog {
    std::vector<std::string> lines;
    GuardLog() {
        set_guard_todo([this](const std::string& what, const char* address) { lines.push_back(what + " " + address); });
    }
    ~GuardLog() { set_guard_todo({}); }
    GuardLog(const GuardLog&) = delete;
    GuardLog& operator=(const GuardLog&) = delete;
};

}  // namespace

TEST_CASE("defender mover head: the steering tick, DGROUP:0x1874 and the colour step [BYTES seg8:0x8277-0x82f4]") {
    DefenderMoverState s;
    EffectState fx;
    // Wave 1 (DGROUP:0x91f8 = 1): (55 - 1) << 2 = 216 ms; the first call ticks (0 < now).
    CHECK(defender_mover_head(s, fx, 1000, 1));
    CHECK(s.steer_due == 1216u);
    CHECK_FALSE(defender_mover_head(s, fx, 1216, 1));  // `jae`: due >= now skips
    CHECK(s.steer == 0);
    CHECK(defender_mover_head(s, fx, 1217, 1));
    CHECK(s.steer_due == 1217u + 216u);
    // From wave 28 on the floor 110: (55 - 28) << 2 = 108 -> 110.
    DefenderMoverState s28;
    CHECK(defender_mover_head(s28, fx, 5000, 28));
    CHECK(s28.steer_due == 5110u);
    DefenderMoverState s27;
    defender_mover_head(s27, fx, 5000, 27);
    CHECK(s27.steer_due == 5112u);  // 28 << 2
    // DGROUP:0x1874: 1, 2, 3, 4, 0 on successive calls; the off-screen pull runs at 0.
    DefenderMoverState c;
    EffectState fx2;
    std::vector<int> seq;
    for (int i = 0; i < 10; ++i) {
        defender_mover_head(c, fx2, 2000 + static_cast<std::uint32_t>(i), 1);
        seq.push_back(c.step5);
    }
    CHECK(seq == std::vector<int>{1, 2, 3, 4, 0, 1, 2, 3, 4, 0});
}

TEST_CASE("defender mover head: DGROUP:0xb6a is 4 in one 60 ms step of eight (480 ms) [BYTES seg8:0x82c6-0x82f4]") {
    DefenderMoverState s;
    EffectState fx;  // DGROUP:0xb6a / 0xb6c = 0 / 1 in the image
    std::vector<int> offs;
    std::uint32_t now = 1000;
    for (int i = 0; i < 16; ++i) {
        now += 61;  // now - 60 above the last step: one step per call
        defender_mover_head(s, fx, now, 1);
        offs.push_back(fx.colour_offset);
    }
    CHECK(offs == std::vector<int>{1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 4, 3, 2, 1, 0});
    // A call 60 ms after the last step does not step (`jbe`).
    const int before = fx.colour_offset;
    defender_mover_head(s, fx, now + 60, 1);
    CHECK(fx.colour_offset == before);
    // With a steering tick every 216 ms and the offset stepping every 61 ms, the frames with
    // DGROUP:0xb6a = 4 and DGROUP:0x9452 = 1 are rare: count them over 10 s of 20 ms frames.
    DefenderMoverState s2;
    EffectState fx2;
    int both = 0, fours = 0;
    for (std::uint32_t t = 0; t < 10000; t += 20) {
        const bool steer = defender_mover_head(s2, fx2, 50000 + t, 1);
        if (fx2.colour_offset == 4) ++fours;
        if (fx2.colour_offset == 4 && steer) ++both;
    }
    CHECK(fours > 0);
    CHECK(both > 0);
    CHECK(both < fours);
}

TEST_CASE("defender orbit: the distance seg8:0x1290 worked from the listing [BYTES seg8:0x8996-0x89fb]") {
    // a = 501, b = -594 -> N = 603837, g = 1095, N / g = 551, (551 + 1095) >> 1 = 823.
    CHECK(orbit_distance(-501, 594) == 823);
    CHECK(orbit_distance(501, -594) == 823);
    // 432, -326: N = 292900, g = 758, N / g = 386, d = (386 + 758) >> 1 = 572.
    CHECK(orbit_distance(432, -326) == 572);
    // g below 3 is 3: (0 / 3 + 3) >> 1 = 1; (1 / 3 + 3) >> 1 = 1.
    CHECK(orbit_distance(0, 0) == 1);
    CHECK(orbit_distance(1, 0) == 1);
    // The launch offset (-48, -240): N = 59904, g = 288, 208 + 288 = 496 >> 1 = 248.
    CHECK(orbit_distance(-48, -240) == 248);
}

TEST_CASE("defender orbit: the off-screen pull 4·G·a / d, ships-0006 f3 [BYTES seg8:0x8a13-0x8a74] [ORACLE ships-0006]") {
    // f3 entry 1 before its capture, off screen: the offset (501, -594) with v (-39, 104) became
    // v (-80, 120): 4·17·(-501) / 823 = -41, 4·17·594 / 823 = 49 -> 153, clamped to 120.
    OrbitIn in;
    in.ox = 501;
    in.oy = -594;
    in.vx = -39;
    in.vy = 104;
    in.gain = 17;
    in.on_screen = false;
    const OrbitOut o = orbit_pull(in);
    CHECK(o.d == 823);
    CHECK(o.vx == -80);
    CHECK(o.vy == 120);
    CHECK_FALSE(o.tangent);
}

TEST_CASE("defender orbit: the on-screen pull and the tangent rule, ships-0006 e1 [BYTES seg8:0x8a7a-0x8cc8] [ORACLE ships-0006]") {
    // e1 entry 1 on screen at the offset (432, -326), v (-60, 120): the pull gives (-72, 129);
    // d = 572 < 600, dot = -72·432 + 129·(-326) = -73158 < 0, rO = 572, rV = 154, q = -83 < -70:
    // v = (-326·100 / 572, 432·(-100) / 572) = (-56, -75), as the oracle's next offset step.
    OrbitIn in;
    in.ox = 432;
    in.oy = -326;
    in.vx = -60;
    in.vy = 120;
    in.gain = 17;
    in.on_screen = true;
    const OrbitOut o = orbit_pull(in);
    CHECK(o.d == 572);
    CHECK(o.tangent);
    CHECK(o.vx == -56);
    CHECK(o.vy == -75);
    CHECK(orbit_length(-72, 129) == 154);
    // Off screen the same offset gets no tangent rule.
    in.on_screen = false;
    CHECK_FALSE(orbit_pull(in).tangent);
    // An outward relative velocity (dot >= 0) keeps the pull: (-60, 120) at the offset (-432, 326).
    OrbitIn out;
    out.ox = -432;
    out.oy = 326;
    out.vx = -60;
    out.vy = 120;
    out.gain = 17;
    out.on_screen = true;
    const OrbitOut p = orbit_pull(out);
    CHECK_FALSE(p.tangent);
    CHECK(p.vx == -60 + 12);  // 17·432 / 572 = 12
    CHECK(p.vy == 120 - 9);   // 17·(-326) / 572 = -9
}

TEST_CASE("defender orbit: the clamp to +-120 and the zero distance [BYTES seg8:0x8ccc-0x8d1a] [DESIGN ADR 0016 decision 4]") {
    OrbitIn in;
    in.ox = -2000;
    in.oy = 2000;
    in.vx = 119;
    in.vy = -119;
    in.gain = 17;
    in.on_screen = false;
    const OrbitOut o = orbit_pull(in);
    CHECK(o.vx == 120);
    CHECK(o.vy == -120);
    // An offset whose |a| + |b| wraps the 16-bit sum gives g = 3 and a quotient whose low word
    // can be 0: (-26293, 16096): N = 26293² + 16096² = 950403065, g = lo16(42389) < 3 -> 3,
    // (316801021 + 3) >> 1 = 158400512 = 0x0971'0000. The original divides by 0 there (an INT 0);
    // the port leaves the velocity unpulled, then clamps.
    OrbitIn big;
    big.ox = -26293;
    big.oy = 16096;
    big.vx = 5;
    big.vy = 6;
    big.gain = 17;
    CHECK(orbit_distance(big.ox, big.oy) == 0);
    const OrbitOut b = orbit_pull(big);
    CHECK(b.zero_d);
    CHECK(b.vx == 5);
    CHECK(b.vy == 6);
    big.ox = -26292;
    CHECK_FALSE(orbit_pull(big).zero_d);
}

TEST_CASE("defender orbit: the reversal test, ships-0006 f3 [BYTES seg8:0x8724-0x8801] [ORACLE ships-0006]") {
    // f3 entry 1 at 10:11:52.095: the offset (-697, 23), v (3, -74), the player's v (6, -15):
    // rv = (-3, -59), c = -59·(-697) - (-3)·23 = 41192 > 0: v became (-3, 74).
    CHECK(orbit_reverses(-697, 23, 3, -74, 6, -15));
    CHECK_FALSE(orbit_reverses(-697, 23, -3, 74, 6, -15));
    CHECK_FALSE(orbit_reverses(0, 0, 10, 10, 0, 0));  // c = 0 is not > 0
}

TEST_CASE("defender homing: the add, the heading and the clamp to +-70 [BYTES seg8:0x83ae-0x8446]") {
    // dx = 100 cells, dy = 0, d = 100: q = 25, dvx = 800 / 25 = 32, dvy = 0.
    HomeOut h = home_step(100, 0, 100, 10, 5);
    CHECK(h.vx == 42);
    CHECK(h.vy == 5);
    CHECK(h.heading == direction16(0, 32));
    CHECK(h.heading == 4);
    // dx = -30, dy = 40, d = 50: q = 12, dvx = -240 / 12 = -20, dvy = 320 / 12 = 26.
    h = home_step(-30, 40, 50, -60, 60);
    CHECK(h.vx == -70);  // -80 clamped
    CHECK(h.vy == 70);   // 86 clamped
    CHECK(h.heading == direction16(26, -20));
    // d = 4 (the floor): q = 1.
    h = home_step(3, -2, 4, 0, 0);
    CHECK(h.vx == 24);
    CHECK(h.vy == -16);
}

TEST_CASE("defender mover: the launch's first frames off screen, ships-0006 e1 record 0 [ORACLE ships-0006]") {
    // e1: the three defenders were launched at the first wave frame; record 0's watch showed v
    // (25, -7) and then (-5, 50) at 23.22 and 23.24 s, 15 frames after the launch (22.906 s): the
    // template's (70, -130) with three off-screen pulls (DGROUP:0x1874 = 0 on frames 5, 10, 15).
    Rig r;
    r.launch(0);
    r.D(0).on_screen = 0;
    std::vector<std::pair<int, int>> v;
    for (int i = 0; i < 15; ++i) {
        r.frame();
        v.emplace_back(r.D(0).vx, r.D(0).vy);
    }
    CHECK(v[0] == std::make_pair(70, -130));  // the first frame: DGROUP:0x1874 = 1, no pull
    CHECK(v[4] == std::make_pair(51, -67));  // 4·17·(-232) / 814 = -19, 4·17·760 / 814 = 63
    CHECK(v[13] == std::make_pair(25, -7));
    CHECK(v[14] == std::make_pair(-5, 50));
    // Between the pulls the velocity holds: the "legs" of the oracle's record.
    CHECK(v[5] == v[8]);
    CHECK(r.E(0).ox == 682);
    CHECK(r.E(0).oy == -1260);
    // Pinned to the owner: x = icon x + the offset before the frame + the new v.
    CHECK(r.D(0).x == 10000 + 657 + (-5));
    CHECK(r.D(0).y == 12000 - 1253 + 50);
    CHECK(r.draws.empty());           // off screen: no draw
    CHECK(r.host.asked.empty());      // and no contact site
}

TEST_CASE("defender mover: the launch's first frames on screen, ships-0006 e1 entry 1 [ORACLE ships-0006]") {
    // e1 entry 1 (icon 1's defender, launched with record 0): its offset was (583, -873) with the
    // next step (-3, 60) at 23.22 s. The port gets both after 14 frames: the first with the
    // record's stale `on_screen` 0 and DGROUP:0x1874 = 1 (no pull), then 13 on screen.
    Rig r;
    r.launch(0);
    r.D(0).on_screen = 0;
    r.frame();
    r.D(0).on_screen = 1;
    for (int i = 0; i < 13; ++i) r.frame();
    CHECK(r.E(0).ox == 583);
    CHECK(r.E(0).oy == -873);
    CHECK(r.D(0).vx == -3);
    CHECK(r.D(0).vy == 60);
    // The next eight steps of the watch: -11 73, -20 86, -29 98, -39 110, -49 120, -60 120, then
    // the tangent rule's -56 -75.
    const std::array<std::pair<int, int>, 8> next = {
        {{-11, 73}, {-20, 86}, {-29, 98}, {-39, 110}, {-49, 120}, {-60, 120}, {-56, -75}, {-70, -68}}};
    for (const auto& n : next) {
        r.frame();
        CHECK(r.D(0).vx == n.first);
        CHECK(r.D(0).vy == n.second);
    }
    // On screen every frame draws with the brush of state 0 + DGROUP:0xb6a and asks the pair
    // finder with DGROUP:0x943a = 2, DGROUP:0x943c = 0.
    CHECK(r.draws.size() == 21);
    CHECK(r.host.asked.size() == 21);
    CHECK(r.host.asked[0] == pool_rec(2, 0));
    CHECK(r.host.asked_colliders[0] == std::make_pair<std::int16_t, std::int16_t>(2, 0));
    CHECK(r.draws.back().second == r.fx.colour_offset);
}

TEST_CASE("defender mover: an owned defender's orbit round the player, ships-0006 f3 frame by frame [ORACLE ships-0006]") {
    // f3 entry 1 after the capture (owner (14, 0), state 5, on screen), 10:11:52.115 - 53.468:
    // the offset words of 55 successive mover calls. |o| stays above 600, so the owner's motion
    // never enters (the tangent rule and the reversal are the only readers of its velocity).
    const std::array<std::pair<int, int>, 55> o = {{
        {-700, 97},  {-686, 171}, {-656, 243}, {-610, 311}, {-549, 374}, {-474, 430}, {-386, 477},
        {-287, 514}, {-178, 539}, {-62, 550},  {58, 546},   {178, 526},  {297, 490},  {411, 439},
        {517, 375},  {613, 300},  {696, 216},  {765, 125},  {819, 30},   {857, -67},  {879, -164},
        {885, -260}, {875, -353}, {850, -442}, {810, -525}, {756, -601}, {689, -669}, {610, -728},
        {520, -776}, {420, -812}, {312, -835}, {197, -844}, {77, -838},  {-43, -816}, {-163, -778},
        {-283, -724}, {-400, -654}, {-512, -569}, {-616, -471}, {-710, -362}, {-792, -244},
        {-860, -124}, {-913, -4},  {-950, 116}, {-970, 236}, {-974, 354}, {-962, 469}, {-935, 579},
        {-894, 682}, {-840, 777},  {-774, 863}, {-697, 939}, {-610, 1004}, {-514, 1057}, {-410, 1097}}};
    Rig r;
    r.launch(0);
    Defender& e = r.E(0);
    e.owner_pool = kPoolShips;
    e.owner_rec = 0;
    e.state = 5;
    e.ox = static_cast<std::int16_t>(o[0].first);
    e.oy = static_cast<std::int16_t>(o[0].second);
    r.D(0).vx = static_cast<std::int16_t>(o[1].first - o[0].first);
    r.D(0).vy = static_cast<std::int16_t>(o[1].second - o[0].second);
    r.D(0).on_screen = 1;
    r.w.pools.rec(kPoolShips, 0).vx = 3;
    r.w.pools.rec(kPoolShips, 0).vy = -5;
    int matched = 0;
    for (std::size_t i = 1; i < o.size(); ++i) {
        r.frame();
        if (r.E(0).ox == o[i].first && r.E(0).oy == o[i].second) ++matched;
    }
    CHECK(matched == 54);
}

TEST_CASE("defender mover: the orbit radius round a resting owner (the open number of defenders.md 7)") {
    // From the launch, on screen, owner at rest: after the first 500 frames the offset's length
    // stays within 1081 ... 1129 for gain 17 (|v| about 129, the axis clamp 120 holding on part
    // of each turn), the oracle's owned defender 984 ... 1175 (mean 1106) round the resting
    // player [ORACLE ships-0006]. The tangent rule fires only inside d < 600, on the way out.
    for (const std::int16_t gain : {17, 13, 11, 9}) {
        Rig r;
        r.launch(0, gain);
        r.D(0).on_screen = 1;
        std::int32_t lo = 1 << 30, hi = 0;
        for (int i = 0; i < 3000; ++i) {
            r.frame();
            if (i < 500) continue;
            const std::int32_t x = r.E(0).ox, y = r.E(0).oy;
            const std::int32_t q = x * x + y * y;
            if (q < lo) lo = q;
            if (q > hi) hi = q;
        }
        if (gain == 17) {
            CHECK(lo >= 1050 * 1050);
            CHECK(hi <= 1150 * 1150);
        } else {
            CHECK(lo > 1150 * 1150);  // the outer units orbit wider
        }
    }
}

TEST_CASE("defender mover: legs of |v| about 120 round an icon off screen [ORACLE ships-0006]") {
    // e1: "v components flip sign every 0.5 - 1 s, +-120 and +-(60 ... 100)": off screen the pull
    // comes one frame in five, so the velocity holds for 100 ms legs and the axes reach the clamp.
    Rig r;
    r.launch(0);
    r.D(0).on_screen = 0;
    int changes = 0, at_clamp = 0, flips = 0;
    std::int16_t pvx = r.D(0).vx;
    for (int i = 0; i < 1000; ++i) {
        r.frame();
        const std::int16_t vx = r.D(0).vx;
        if (vx != pvx) ++changes;
        if ((vx < 0) != (pvx < 0)) ++flips;
        if (vx == 120 || vx == -120 || r.D(0).vy == 120 || r.D(0).vy == -120) ++at_clamp;
        pvx = vx;
    }
    CHECK(changes <= 200);  // at most one change in five frames
    CHECK(at_clamp > 0);
    CHECK(flips > 10);      // the sign flips round the icon
}

TEST_CASE("defender mover: the global reversal DGROUP:0x57a0 [BYTES seg8:0x870d-0x8801 seg8:0x9003-0x9016]") {
    Rig r;
    r.launch(0);
    r.launch(1);
    r.D(0).on_screen = 0;
    r.D(1).on_screen = 0;
    // Entry 0 turns with c > 0, entry 1 with c < 0.
    r.E(0).ox = -697;
    r.E(0).oy = 23;
    r.D(0).vx = 3;
    r.D(0).vy = -74;
    r.E(1).ox = -697;
    r.E(1).oy = 23;
    r.D(1).vx = -3;
    r.D(1).vy = 74;
    r.s.step5 = 0;  // the first call makes it 1: no pull this frame
    r.t.reverse_at = r.g.now + 30;  // not yet below the next now
    r.frame(20);
    CHECK(r.D(0).vx == 3);
    CHECK(r.t.reverse_at != 0);
    const std::uint32_t at = r.t.reverse_at;
    r.frame(20);  // now = at + 10: below now -> reversal of entry 0 only, then cleared
    CHECK(r.g.now > at);
    CHECK(r.D(0).vx == -3);
    CHECK(r.D(0).vy == 74);
    CHECK(r.D(1).vx == -3);
    CHECK(r.D(1).vy == 74);
    CHECK(r.t.reverse_at == 0);
    // The new offset of that frame used the reversed velocity (DGROUP:0x5794 after step 2).
    CHECK(r.E(0).ox == -697 + 3 - 3);
}

TEST_CASE("defender mover: the owner out of play sends the defender to the gate [BYTES seg8:0x86db-0x8704]") {
    Rig r;
    r.launch(0);
    r.E(0).homing = 1;
    r.w.pools.rec(0, 0).state = 1;  // the icon left play
    r.frame();
    CHECK(r.E(0).state == 15);
    CHECK(r.E(0).target_pool == 12);
    CHECK(r.E(0).target_rec == 1);
    CHECK(r.E(0).homing == 1);  // not reset
    // The rest of path O ran: the offset advanced by the velocity.
    CHECK(r.E(0).ox == -48 + 70);
}

TEST_CASE("defender mover: the escalation to 15 at wave > 4 [BYTES seg8:0x8db1-0x8e18]") {
    Rig r;
    r.launch(0);
    r.E(0).state = 10;
    r.E(0).target_pool = kPoolShips;
    r.E(0).target_rec = 0;
    ShipRecord& s = r.w.ship(0);
    set_ship_w(s, pw::kGoalPool, 0);
    set_ship_w(s, pw::kGoalRec, 0);
    set_ship_w(s, pw::kGoalAct, 1);
    r.w.wave = 5;
    r.fx.colour_offset = 3;
    r.fx.colour_offset_step = 1;
    r.fx.colour_offset_time = 0;
    r.s.steer_due = 0;  // the head ticks and steps the offset to 4 on this call
    r.frame();
    CHECK(r.fx.colour_offset == 4);
    CHECK(r.s.steer == 1);
    CHECK(r.E(0).state == 15);
    CHECK(r.E(0).w0e == 50);
    // At wave 4 it does not.
    Rig q;
    q.launch(0);
    q.E(0).state = 10;
    q.E(0).target_pool = kPoolShips;
    q.E(0).target_rec = 0;
    set_ship_w(q.w.ship(0), pw::kGoalPool, 0);
    set_ship_w(q.w.ship(0), pw::kGoalRec, 0);
    set_ship_w(q.w.ship(0), pw::kGoalAct, 1);
    q.w.wave = 4;
    q.fx.colour_offset = 3;
    q.frame();
    CHECK(q.E(0).state == 10);
}

TEST_CASE("defender mover: path H's target checks, spin frames and homing [BYTES seg8:0x8f68-0x9000 seg8:0x8300-0x847e]") {
    Rig r;
    r.launch(0);
    Defender& e = r.E(0);
    e.state = 15;
    e.target_pool = kPoolShips;
    e.target_rec = 0;
    e.homing = 0;
    r.D(0).x = 4000 + 8 * 300;  // 300 cells east of the player
    r.D(0).y = 4000;
    r.D(0).vx = 0;
    r.D(0).vy = 0;
    r.D(0).on_screen = 0;
    r.s.steer_due = 0;
    // A steering frame with the homing flag 0: no velocity change, the flag set beyond 220.
    r.frame();
    CHECK(r.s.steer == 1);
    CHECK(r.E(0).homing == 1);
    CHECK(r.D(0).vx == 0);
    CHECK(r.D(0).vy == 0);
    // Not a steering frame: nothing (the spin deadline is not above now).
    r.frame();
    CHECK(r.s.steer == 0);
    CHECK(r.D(0).vx == 0);
    // The next steering frame homes: dx = -300 cells, d = 300, q = 75, dvx = -2400 / 75 = -32.
    r.s.steer_due = 0;
    const std::int16_t x0 = r.D(0).x;
    r.frame();
    CHECK(r.D(0).vx == -32);
    CHECK(r.D(0).vy == 0);
    CHECK(r.D(0).frame == 12);  // west
    CHECK(r.D(0).x == x0 - 32);  // integrated, never pinned
    CHECK(r.E(0).ox == -48);     // the offset is not updated in path H
    // A spin deadline above now: the heading steps, no steering.
    r.E(0).spin_until = r.g.now + 1000;
    r.s.steer_due = 0;
    r.D(0).frame = 15;
    r.frame();
    CHECK(r.D(0).frame == 0);
    CHECK(r.D(0).vx == -32);
    // A target record past the allocated count: DGROUP:0x9498 + 1 and the gate; equality passes.
    Rig q;
    q.launch(0);
    q.E(0).state = 15;
    q.E(0).target_pool = 6;
    q.E(0).target_rec = static_cast<std::int16_t>(q.w.pools.allocated(6) + 1);
    const std::int16_t bad = q.w.pools.bad_index_count;
    q.frame();
    CHECK(q.w.pools.bad_index_count == bad + 1);
    CHECK(q.E(0).target_pool == 12);
    CHECK(q.E(0).target_rec == 1);
    // A target out of play: the gate, no count.
    Rig p;
    p.launch(0);
    p.E(0).state = 15;
    p.E(0).target_pool = kPoolShips;
    p.E(0).target_rec = 0;
    p.w.pools.rec(kPoolShips, 0).state = 1;
    const std::int16_t bad2 = p.w.pools.bad_index_count;
    p.frame();
    CHECK(p.w.pools.bad_index_count == bad2);
    CHECK(p.E(0).target_pool == 12);
    CHECK(p.E(0).target_rec == 1);
}

TEST_CASE("defender mover: path H aims at a cloaked ship's ghost point [BYTES seg8:0x8fda-0x9000]") {
    Rig r;
    r.launch(0);
    r.E(0).state = 15;
    r.E(0).homing = 1;
    r.E(0).target_pool = kPoolShips;
    r.E(0).target_rec = 0;
    r.D(0).x = 4000;
    r.D(0).y = 4000;
    r.D(0).vx = 0;
    r.D(0).vy = 0;
    ShipRecord& s = r.w.ship(0);
    set_ship_b(s, pw::kCloaked, 1);
    set_ship_w(s, pw::kGuessX, 4000);
    set_ship_w(s, pw::kGuessY, 4000 + 8 * 100);  // the ghost 100 cells south
    r.s.steer_due = 0;
    r.frame();
    CHECK(r.D(0).vx == 0);
    CHECK(r.D(0).vy == 32);  // 800 / 25
    CHECK(r.D(0).frame == 8);
}

TEST_CASE("defender mover: path H's return to state 10, rand() % 6 = 1 [BYTES seg8:0x8526-0x85eb]") {
    // A seed whose first rand() % 6 is 1, and one whose first is not.
    std::uint16_t yes = 0, no = 0;
    for (std::uint16_t seed = 1; seed < 200 && (yes == 0 || no == 0); ++seed) {
        is::shell::Rng t;
        t.srand(seed);
        if (t.rand() % 6 == 1) {
            if (yes == 0) yes = seed;
        } else if (no == 0) {
            no = seed;
        }
    }
    REQUIRE(yes != 0);
    REQUIRE(no != 0);
    for (const std::uint16_t seed : {yes, no}) {
        Rig r;
        r.launch(0);
        r.E(0).state = 15;
        r.E(0).target_pool = kPoolShips;
        r.E(0).target_rec = 0;
        set_ship_w(r.w.ship(0), pw::kGoalPool, 9);  // the ship goes for something else
        r.D(0).x = 10300;
        r.D(0).y = 11000;
        r.D(0).on_screen = 0;
        r.fx.colour_offset = 3;
        r.fx.colour_offset_step = 1;
        r.s.steer_due = 0;
        r.rng.srand(seed);
        r.frame();
        REQUIRE(r.fx.colour_offset == 4);
        REQUIRE(r.s.steer == 1);
        if (seed == yes) {
            CHECK(r.E(0).state == 10);
            // The offset from the position after the steering, before the integration.
            CHECK(r.E(0).ox == static_cast<std::int16_t>(r.D(0).x - r.D(0).vx - 10000));
            CHECK(r.E(0).oy == static_cast<std::int16_t>(r.D(0).y - r.D(0).vy - 12000));
        } else {
            CHECK(r.E(0).state == 15);
        }
    }
    // No rand() for a target pool other than 14.
    Rig q;
    q.launch(0);
    q.E(0).state = 15;
    q.E(0).target_pool = 6;
    q.E(0).target_rec = 0;
    q.w.pools.rec(6, 0).state = 0;
    q.fx.colour_offset = 3;
    q.s.steer_due = 0;
    q.rng.srand(7);
    const std::uint32_t before = q.rng.state();
    q.frame();
    CHECK(q.rng.state() == before);
}

TEST_CASE("defender mover: path H calls seg8:0x9028(k, 15, 12, 1) for a gone owner ship [BYTES seg8:0x85ef-0x8626]") {
    Rig r;
    r.launch(0);
    r.E(0).state = 15;
    r.E(0).owner_pool = kPoolShips;
    r.E(0).owner_rec = 1;
    r.E(0).target_pool = kPoolShips;
    r.E(0).target_rec = 0;
    r.w.pools.rec(kPoolShips, 1).state = 1;
    set_ship_b(r.w.ship(1), pw::kAlive, 1);
    r.frame();
    REQUIRE(r.orders.size() == 1);
    CHECK(r.orders[0] == std::make_tuple(0, 15, 12, 1));
    // Unbound, the link is defenders.h's seg8:0x9028, which returns at once for a ship-owned entry
    // in state 15: the call has no effect in the original [BYTES seg8:0x9037-0x9043].
    Rig q;
    q.links.target_change = nullptr;
    q.launch(0);
    q.E(0).state = 15;
    q.E(0).owner_pool = kPoolShips;
    q.E(0).owner_rec = 1;
    q.E(0).target_pool = kPoolShips;
    q.E(0).target_rec = 0;
    q.w.pools.rec(kPoolShips, 1).state = 1;
    set_ship_b(q.w.ship(1), pw::kAlive, 1);
    q.frame();
    CHECK(q.E(0).state == 15);
    CHECK(q.E(0).target_pool == kPoolShips);
    CHECK(q.E(0).target_rec == 0);
}

TEST_CASE("defender shot: conditions, range 280, heading, speed and lifetime [BYTES seg8:0x90fa-0x929c]") {
    Rig r;
    r.launch(0);
    r.E(0).state = 10;
    r.E(0).target_pool = kPoolShips;
    r.E(0).target_rec = 0;
    ShotState& s = r.host.slots;
    place_shot_slots(s);
    s.gun_slots = 7;  // the gun's value
    s.defender_slots = 2;
    r.D(0).x = 4000;
    r.D(0).y = 4000;
    r.D(0).frame = 4;                                 // east
    r.w.pools.rec(kPoolShips, 0).x = 4000 + 8 * 279;  // 279 cells east
    r.w.pools.rec(kPoolShips, 0).y = 4000;
    // Wave below 4 or level below 5: nothing.
    r.w.wave = 3;
    r.w.score_level = 5;
    CHECK_FALSE(defender_shot(r.c, 0));
    r.w.wave = 4;
    r.w.score_level = 4;
    CHECK_FALSE(defender_shot(r.c, 0));
    r.w.score_level = 5;
    CHECK(s.word(7, shot::kAge) == -1);
    CHECK(s.word(7, shot::kWorldX) != kDefenderShotTrail);  // not touched by the early returns
    REQUIRE(defender_shot(r.c, 0));
    CHECK(s.word(7, shot::kWorldX) == 4000 + 48);
    CHECK(s.word(7, shot::kWorldY) == 4000 + 48);
    CHECK(s.word(7, shot::kWorldX + 2) == kDefenderShotTrail);  // trail point 1 reset
    CHECK(s.word(7, shot::kBarrels) == 1);
    CHECK(s.word(7, shot::kAlive) == 1);
    CHECK(s.word(7, shot::kAlive + 2) == 0);
    CHECK(s.word(7, shot::kNoSkip) == 0);
    CHECK(s.word(7, shot::kOwnerPool) == 2);
    CHECK(s.word(7, shot::kOwnerRec) == 0);
    CHECK(s.word(7, shot::kVx) == 48);  // 3·16
    CHECK(s.word(7, shot::kVy) == 0);
    CHECK(s.word(7, shot::kAge) == 0);
    CHECK(s.word(7, shot::kLife) == 40);
    CHECK(s.word(7, shot::kW80) == 0);
    REQUIRE(r.host.sounds.size() == 1);
    CHECK(r.host.sounds[0] == Sound{3, 2, 0, 1});
    // The next shot takes slot 8; at 280 cells none, though the free slot's trail is reset.
    r.w.pools.rec(kPoolShips, 0).x = 4000 + 8 * 280;
    s.word(8, shot::kWorldX) = 123;
    CHECK_FALSE(defender_shot(r.c, 0));
    CHECK(s.word(8, shot::kWorldX) == kDefenderShotTrail);
    CHECK(s.word(8, shot::kAge) == -1);
    // In range but the heading one off: none.
    r.w.pools.rec(kPoolShips, 0).x = 4000 + 8 * 100;
    r.D(0).frame = 5;
    CHECK_FALSE(defender_shot(r.c, 0));
    r.D(0).frame = 4;
    REQUIRE(defender_shot(r.c, 0));
    CHECK(s.word(8, shot::kOwnerRec) == 0);
    // A diagonal heading: 3·(11, 11).
    r.host.slots.word(8, shot::kAge) = -1;
    r.w.pools.rec(kPoolShips, 0).x = 4000 + 8 * 100;
    r.w.pools.rec(kPoolShips, 0).y = 4000 + 8 * 100;
    r.D(0).frame = direction16(100, 100);
    REQUIRE(defender_shot(r.c, 0));
    CHECK(s.word(8, shot::kVx) == 33);
    CHECK(s.word(8, shot::kVy) == 33);
    // A gate target: nothing.
    r.host.slots.word(8, shot::kAge) = -1;
    r.E(0).target_pool = 12;
    CHECK_FALSE(defender_shot(r.c, 0));
}

TEST_CASE("defender shot: the target object's own point, whatever the cloak; the cloak read past the ships [BYTES seg8:0x9153-0x918b seg8:0x9270-0x927f] [DESIGN ADR 0016 decision 2]") {
    Rig r;
    r.launch(0);
    r.E(0).state = 10;
    r.E(0).target_pool = kPoolShips;
    r.E(0).target_rec = 0;
    place_shot_slots(r.host.slots);
    r.w.wave = 4;
    r.w.score_level = 5;
    r.D(0).x = 4000;
    r.D(0).y = 4000;
    r.D(0).frame = 4;
    r.w.pools.rec(kPoolShips, 0).x = 4000 + 8 * 100;
    r.w.pools.rec(kPoolShips, 0).y = 4000;
    // The ghost point lies north; the shot still measures to the ship's own point (east).
    set_ship_b(r.w.ship(0), pw::kCloaked, 1);
    set_ship_w(r.w.ship(0), pw::kGuessX, 4000);
    set_ship_w(r.w.ship(0), pw::kGuessY, 4000 - 8 * 100);
    CHECK(defender_shot(r.c, 0));
    // A target of pool 6 record 9: the cloak byte past the eight ship records reads 0, logged.
    GuardLog log;
    Rig q;
    q.launch(0);
    q.E(0).state = 10;
    q.E(0).target_pool = 6;
    q.E(0).target_rec = 9;
    q.w.pools.resize(6, 10);
    q.w.pools.rec(6, 9).x = 4000 + 8 * 50;
    q.w.pools.rec(6, 9).y = 4000;
    place_shot_slots(q.host.slots);
    q.w.wave = 4;
    q.w.score_level = 5;
    q.D(0).x = 4000;
    q.D(0).y = 4000;
    q.D(0).frame = 4;
    CHECK(defender_shot(q.c, 0));
    bool logged = false;
    for (const std::string& l : log.lines)
        if (l.find("cloak byte past the eight ship records") != std::string::npos) logged = true;
    CHECK(logged);
}

TEST_CASE("defender mover: the shot fires inside the mover on a steering frame in the DGROUP:0xb6a = 4 step") {
    Rig r;
    r.launch(0);
    r.E(0).state = 10;
    r.E(0).target_pool = kPoolShips;
    r.E(0).target_rec = 0;
    place_shot_slots(r.host.slots);
    r.w.wave = 4;
    r.w.score_level = 5;
    r.D(0).on_screen = 0;
    // Pin the defender 100 cells west of the player: icon (10000, 12000), player 800 units east of
    // the pinned point after the frame's velocity; the heading is not reset off screen.
    r.w.pools.rec(0, 0).x = 4000;
    r.w.pools.rec(0, 0).y = 4000;
    r.E(0).ox = 0;
    r.E(0).oy = 0;
    r.D(0).vx = 0;
    r.D(0).vy = 0;
    r.D(0).frame = 4;
    r.w.pools.rec(kPoolShips, 0).x = 4000 + 8 * 100;
    r.w.pools.rec(kPoolShips, 0).y = 4000;
    r.fx.colour_offset = 3;
    r.fx.colour_offset_step = 1;
    r.s.steer_due = 0;
    r.s.step5 = 1;  // no pull on this frame
    r.frame();
    CHECK(r.fx.colour_offset == 4);
    CHECK(r.host.slots.word(3, shot::kOwnerPool) == 2);
    CHECK(r.host.slots.word(3, shot::kAge) == 0);
}

TEST_CASE("defender mover: the loop head's heading and the record out of play [BYTES seg8:0x8f07-0x8f57]") {
    Rig r;
    r.launch(0);
    r.D(0).on_screen = 1;
    r.D(0).vx = 0;
    r.D(0).vy = 50;  // south
    r.D(0).state = 1;  // not in play: the heading is set, nothing else
    r.D(0).frame = 0;
    const std::int16_t ox = r.E(0).ox;
    r.frame();
    CHECK(r.D(0).frame == 8);
    CHECK(r.E(0).ox == ox);
    CHECK(r.draws.empty());
    // In state 15 the loop head leaves the heading.
    Rig q;
    q.launch(0);
    q.E(0).state = 15;
    q.E(0).target_pool = 12;
    q.E(0).target_rec = 1;
    q.w.pools.rec(12, 1).state = 0;
    q.D(0).on_screen = 1;
    q.D(0).vx = 0;
    q.D(0).vy = 50;
    q.D(0).state = 1;
    q.D(0).frame = 3;
    q.frame();
    CHECK(q.D(0).frame == 3);
}

TEST_CASE("defender mover: the draw's source cell and brush [BYTES seg8:0x88c8-0x8941]") {
    Rig r;
    r.launch(0);
    r.w.pools.rec(2, 0).gap = 2;   // record 0's `gap` and `size` at Size 1
    r.w.pools.rec(2, 0).size = 14;
    r.D(0).on_screen = 1;
    r.E(0).row = 1;
    r.E(0).state = 5;
    r.fx.colour_offset = 2;
    r.fx.colour_offset_time = r.g.now + 1000;  // no colour step this call
    r.frame();
    REQUIRE(r.draws.size() == 1);
    CHECK(r.draws[0] == std::make_pair(0, 7));  // DGROUP:0x576c[5 + 2]
    // The heading of the loop head, then the cell at heading·16 + 2, row 1 at 18.
    CHECK(r.D(0).src_x == r.D(0).frame * 16 + 2);
    CHECK(r.D(0).src_y == 18);
}

TEST_CASE("defender mover: a brush index past the 20 of DGROUP:0x576c selects none [BYTES seg8:0x84a2-0x84ac] [DESIGN ADR 0016 decision 2]") {
    // Moved from the HUD's copy of the draw (M5 s5 fixer, review L3): state 15 with DGROUP:0xb6a
    // = 5 (never reached in play: the stored states are 0, 5, 10, 15 and the offset stays 0 ... 4)
    // gives index 20; the link gets -1, a red row index 19 is passed as it is.
    Rig r;
    r.launch(0);
    r.w.pools.rec(2, 0).gap = 2;
    r.w.pools.rec(2, 0).size = 14;
    r.D(0).on_screen = 1;
    r.E(0).state = 0;
    r.fx.colour_offset = 4;
    r.fx.colour_offset_time = r.g.now + 1000;
    r.frame();
    REQUIRE(r.draws.size() == 1);
    CHECK(r.draws[0] == std::make_pair(0, 4));  // white, DGROUP:0x576c[0 + 4]
    r.draws.clear();
    r.E(0).state = 16;  // an index of 20
    r.frame();
    REQUIRE(r.draws.size() == 1);
    CHECK(r.draws[0].second == -1);
}

TEST_CASE("defender mover: contact site 2's pool-0 rule and site 1's response [BYTES seg8:0x864b-0x86cf seg8:0x8e2d-0x8ea9]") {
    // A pair with an icon (pool 0) not burning: site 2 dispatches nothing; the entry's offset is
    // still stored. The dispatcher's own effects are collide.h's; here only the call order.
    Rig r;
    r.launch(0);
    r.D(0).on_screen = 1;
    r.host.answer = pool_rec(0, 0);
    r.w.icons[0].flame_frame = 0;
    r.frame();
    REQUIRE(r.host.asked.size() == 1);
    CHECK(r.host.asked_colliders[0] == std::make_pair<std::int16_t, std::int16_t>(2, 0));
    CHECK(r.E(0).ox == -48 + 70);
}
