// The walls of a race, the finish line, the bounce of the gun's shots and the skid (src/world/race_walls.h, flight.h;
// docs/re/races.md). The expected numbers are worked from the listings [BYTES seg12:0x3e98-0x4d8c seg12:0x4d8e-0x4f4c
// seg11:0x5626-0x5928 seg11:0x6730-0x6846] or taken from the recordings race-0001 and race-0002; a test that reads a
// recording's files skips without them. Portable.
#include "world/race_walls.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "base/arith16.h"
#include "base/index.h"
#include "doctest.h"
#include "hazard_dump.h"
#include "world/collide.h"
#include "world/flight.h"
#include "world/missile.h"
#include "world/race_course.h"
#include "world/shots.h"
#include "world/sprite.h"
#include "world/tether.h"
#include "world/update.h"
#include "world/world.h"

using namespace is::world;
namespace hd = is::test::hazard_dump;

namespace {

constexpr int kFirstPost = 2;  // the gate's two come first

// The calls out of the wall pass, as it makes them.
class WallHost : public UpdateHost {
public:
    struct Calls : CollideHost {
        std::vector<std::array<int, 2>> destroyed;  // pool, ship: seg16:0x8e4
        std::vector<std::array<int, 3>> tethers;    // pool, rec, weapon: seg11:0x947a
        void ship_destroyed(int pool, int ship) override { destroyed.push_back({pool, ship}); }
        void tether_use(int pool, int rec, int w) override { tethers.push_back({pool, rec, w}); }
    };
    Calls calls;
    RecordingBlitter out;
    std::vector<std::array<int, 4>> sounds;
    Blitter* blitter() override { return &out; }
    CollideHost& collide_host() override { return calls; }
    void sound(int id, int pool, int rec, int arg) override { sounds.push_back({id, pool, rec, arg}); }
};

// A course as the placement leaves it at Size 1 on a play area of 1024 x 683, the recordings', with two ships far off
// the walls and the race on.
struct Race {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    WallHost host;
    is::shell::Rng rng;
    JoyState joy;
    JoyButtons jb;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};
    const RaceCourse& course;

    explicit Race(int which = 0) : course(race_course(which)) {
        host.world = &w;
        g.now = 200000;
        g.size = w.size = 1;
        g.detail = w.detail = 3;
        g.wave_kind = w.kind = kRaceWave;
        g.last_ship = w.last_ship = 1;
        w.shift = view.shift = 3;
        w.W = view.play_w = 1024;
        w.H = view.play_h = 683;
        g.gates = w.gates = 1;
        w.race.course = static_cast<std::int16_t>(which);
        w.race.flags = course.flags;
        w.race.walls = static_cast<std::int16_t>(course.posts - course.flags);
        w.race.laps = 5;
        w.race.phase = kRaceRuns;
        w.race.started = 1;
        w.race.centres_unset = 0;
        w.tank_respawn_due = 0xffffffffu;  // no tank comes back
        tether_state(w).pens = {0x301, 0x302, 0x303, 0x304};
        for (int p = 0; p < kPoolCount; ++p)
            if (w.pools.exists(p)) w.pools.set_in_use(p, 0);
        fill(kPoolGatePosts, kFirstPost + course.posts);
        for (int k = 0; k < course.posts; ++k) {
            ObjectRecord& o = post(k);
            o.x = course.entry(k).x, o.y = course.entry(k).y;
            o.race_status = static_cast<std::uint8_t>(course.entry(k).link + kFirstPost);
            o.extent = k < course.flags ? 112 : 152;
            o.fixed = 1;
        }
        fill(kPoolGateCentres, 2);
        w.pools.rec(kPoolGateCentres, 1).x = course.gate_x;  // the gate's middle [ORACLE race-0001]
        w.pools.rec(kPoolGateCentres, 1).y = course.gate_y;
        fill(kPoolShips, 2);
        ship(0, 12980, 5000, 264);
        ship(1, 12980, 4200, 296);
    }
    void fill(int pool, int n) {
        w.pools.resize(pool, static_cast<std::int16_t>(n));
        w.pools.set_in_use(pool, static_cast<std::int16_t>(n));
        for (int k = 0; k < n; ++k) {
            w.pools.rec(pool, k) = ObjectRecord{};
            w.pools.rec(pool, k).owner_pool = -1;
        }
    }
    ObjectRecord& post(int k) { return w.pools.rec(kPoolGatePosts, k + kFirstPost); }
    ObjectRecord& S(int i) { return w.pools.rec(kPoolShips, i); }
    // Ship i on the screen's middle, with its centre stored where it stands.
    ObjectRecord& ship(int i, int x, int y, int extent) {
        ObjectRecord& o = S(i);
        o.x = static_cast<std::int16_t>(x), o.y = static_cast<std::int16_t>(y);
        o.extent = static_cast<std::int16_t>(extent), o.size = 33;
        o.scr_x = 512, o.scr_y = 341;
        o.walled_x = static_cast<std::int16_t>(x + extent / 2), o.walled_y = static_cast<std::int16_t>(y + extent / 2);
        o.vx = o.vy = 0;
        o.state = 0, o.on_screen = 1;
        return o;
    }
    // Ship i one step further on, its stored centre left behind, and the wall pass after it.
    void step(int i, int vx, int vy) {
        ObjectRecord& o = S(i);
        o.vx = static_cast<std::int16_t>(vx), o.vy = static_cast<std::int16_t>(vy);
        o.x = is::add16(o.x, o.vx), o.y = is::add16(o.y, o.vy);
        wall_pass(c, w);
    }
    std::vector<BlitCall> lines() const {  // the MoveTo and LineTo pairs and the pens, in their order
        return host.out.calls;
    }
};

// The ends of wall i's line.
std::array<int, 4> ends(const World& w, int i) {
    const WallLine& l = w.race.lines[is::ix(i)];
    return {l.x0, l.y0, l.x1, l.y1};
}

int pens_selected(const std::vector<BlitCall>& calls, PenId pen) {
    int n = 0;
    for (const BlitCall& k : calls)
        if (k.op == BlitCall::kSelectPen && k.pen == pen) ++n;
    return n;
}
int lines_drawn(const std::vector<BlitCall>& calls) {
    int n = 0;
    for (const BlitCall& k : calls)
        if (k.op == BlitCall::kLineTo) ++n;
    return n;
}

}  // namespace

// ---- the lines

TEST_CASE("walls: the lines run between the posts' middles, seen from the line-up [BYTES seg12:0x4093-0x421a] [ORACLE race-0001]") {
    Race r(0);
    r.ship(0, 12980, 5500, 264);
    wall_pass(r.c, r.w);
    CHECK(ends(r.w, 0) == std::array<int, 4>{1332, 409, 894, 1033});  // (19500, 6000) to (16000, 11000)
    CHECK(ends(r.w, 7) == std::array<int, 4>{20, 409, 1332, 409});
    CHECK(ends(r.w, 18) == std::array<int, 4>{-480, 1909, -730, 1533});  // also worked out for a wall too far off
    for (int i = 0; i < r.course.posts; ++i) {
        INFO("wall " << i);
        const bool seen = i == 0 || i == 6 || i == 7 || i == 21;  // within half the view and 1500 units
        CHECK(r.w.race.lines[is::ix(i)].frames_left == (seen ? 4 : -1));
    }
    CHECK(lines_drawn(r.lines()) == 4);
}

TEST_CASE("walls: every line and its counter on the three courses against the original's memory [ORACLE race-0001] (skipped without the recordings)") {
    const std::array<const char*, 3> runs = {"ll-r0", "sd-r0", "gp-r0"};
    for (int k = 0; k < kCourses; ++k) {
        const std::filesystem::path dir = hd::run_dir(runs[is::ix(k)], "race-0001");
        const std::optional<hd::Dump> d = dir.empty() ? std::nullopt : hd::read_dump(dir / "ish-W2.bin");
        const std::optional<hd::Dump> ships = dir.empty() ? std::nullopt : hd::read_dump(dir / "ish-W2-pool14.bin");
        if (!d || !ships) {
            MESSAGE("skipped: race-0001/" << std::string(runs[is::ix(k)]) << " is not here");
            continue;
        }
        REQUIRE(d->byte(0x9eb5) == 0);
        Race r(k);
        r.ship(0, ships->word(4), ships->word(6), ships->word(0x20));
        r.S(0).scr_x = ships->word(0), r.S(0).scr_y = ships->word(2);
        // The dump stands two passes after one that drew them: 4, then 3, then 2.
        for (WallLine& l : r.w.race.lines) l.frames_left = static_cast<std::int16_t>(3 - d->dword(0x1e68));
        for (int pass = 0; pass < 3; ++pass) wall_pass(r.c, r.w);
        for (int i = 0; i < r.course.posts; ++i) {
            INFO(runs[is::ix(k)] << " wall " << i);
            CHECK(r.w.race.lines[is::ix(i)].frames_left == d->word(0x1bb8 + 2 * i));
            CHECK(ends(r.w, i) == std::array<int, 4>{d->word(0x1934 + 4 * i), d->word(0x1936 + 4 * i), d->word(0x19d4 + 4 * i),
                                                     d->word(0x19d6 + 4 * i)});
        }
        CHECK(r.S(0).walled_x == ships->word(0x14));
        CHECK(r.S(0).walled_y == ships->word(0x16));
        // The finish line of the same frame.
        draw_finish_line(r.c, r.w);
        const FinishLineDrawn& line = r.w.race.finish_line;
        CHECK(std::array<int, 4>{line.drawn, line.x, line.y0, line.y1} ==
              std::array<int, 4>{d->word(0x1c2c), d->word(0x1c1c), d->word(0x1c1e), d->word(0x1c1a)});
    }
}

TEST_CASE("walls: a line lasts 4 frames at rest, 1 at speed, and moves on with the player [BYTES seg12:0x3ec3-0x3ee1 seg12:0x3fef-0x4023 seg12:0x421d-0x4235]") {
    struct Row {
        int vx = 0, vy = 0, detail = 0, frames = 0;
    };
    // (|vx| + |vy|) << 1 >> 4 against 5·(4 - Detail) and 10 - 3·Detail.
    for (const Row& k : std::vector<Row>{{0, 0, 3, 4}, {7, 0, 3, 4}, {8, 0, 3, 3}, {-9, 7, 3, 2}, {40, 0, 3, 2}, {0, -48, 3, 1}, {80, 0, 2, 2}, {88, 0, 2, 1}, {32, 0, 2, 3}, {40, 0, 2, 2}, {160, 0, 0, 2}, {168, 0, 0, 1}, {80, 0, 0, 3}}) {
        Race r(0);
        r.g.detail = static_cast<std::int16_t>(k.detail);
        r.ship(0, 12980, 5500, 264);
        r.S(0).vx = static_cast<std::int16_t>(k.vx), r.S(0).vy = static_cast<std::int16_t>(k.vy);
        wall_pass(r.c, r.w);
        INFO("v " << k.vx << " " << k.vy << " Detail " << k.detail);
        CHECK(r.w.race.lines[7].frames_left == k.frames);
    }
    Race r(0);
    r.ship(0, 12980, 5500, 264);
    r.S(0).vx = 48, r.S(0).vy = -17;  // 3 and -2 after `sar 4`, 6 and -4 pixels; the 6 of (3 << 1) are in both
    wall_pass(r.c, r.w);
    CHECK(ends(r.w, 7) == std::array<int, 4>{26, 405, 1338, 405});
}

TEST_CASE("walls: none further than 1500 units from the view is drawn, on either axis [BYTES seg12:0x4161-0x4218]") {
    // Half the view is 4096 units across and 2732 down.
    struct Row {
        int x = 0, y = 0, wall = 0;
        bool seen = false;
    };
    for (const Row& k : std::vector<Row>{{16405, 5500, 11, true}, {16404, 5500, 11, false},    // x 22000 to the right
                                         {12595, 5500, 20, true},
                                         {12596, 5500, 20, false},    // x 7000 to the left
                                         {11500, 12269, 17, true},
                                         {11500, 12268, 17, false},  // y 16500 below
                                         {7500, 13231, 6, true},
                                         {7500, 13232, 6, false}}) {   // y 9000 above
        Race r(0);
        r.ship(0, k.x, k.y, 264);
        wall_pass(r.c, r.w);
        INFO("wall " << k.wall << " from " << k.x << " " << k.y);
        CHECK(r.w.race.lines[is::ix(k.wall)].frames_left == (k.seen ? 4 : -1));
    }
}

TEST_CASE("walls: a line due is blacked at its old ends before the walls are drawn anew [BYTES seg12:0x3ee8-0x3f47]") {
    Race r(0);
    r.ship(0, 12980, 5500, 264);
    WallLine& l = r.w.race.lines[7];
    l = WallLine{1, 100, 200, 300, 200};
    WallLine& other = r.w.race.lines[3];
    other = WallLine{2, 1, 1, 2, 2};
    wall_pass(r.c, r.w);
    const std::vector<BlitCall>& k = r.host.out.calls;
    REQUIRE(k.size() > 6);
    CHECK(k[0] == select_pen_call(kDcWindow, kPenBlack));
    CHECK(k[1] == move_to_call(kDcWindow, 100, 200));
    CHECK(k[2] == line_to_call(kDcWindow, 300, 200));
    CHECK(k[3] == select_pen_call(kDcWindow, kPenNone));
    CHECK(k[4] == select_pen_call(kDcWindow, 0x301));
    CHECK(other.frames_left == 1);
    CHECK(other.x0 == 1);  // still on the screen, and not looked at
    CHECK(l.frames_left == 4);
}

TEST_CASE("walls: the red pen, the white one with INI Bright, the ropes' four while a hit flickers [BYTES seg12:0x3f8d-0x3fe0]") {
    Race r(0);
    wall_pass(r.c, r.w);
    CHECK(pens_selected(r.host.out.calls, 0x301) == 1);
    CHECK(tether_state(r.w).pen_phase == 0);
    r.w.race.flicker_until = r.g.now + 1;
    tether_state(r.w).pen_phase = 2;
    r.host.out.calls.clear();
    wall_pass(r.c, r.w);
    CHECK(pens_selected(r.host.out.calls, 0x304) == 1);
    CHECK(tether_state(r.w).pen_phase == 3);
    r.host.out.calls.clear();
    wall_pass(r.c, r.w);
    CHECK(pens_selected(r.host.out.calls, 0x301) == 1);
    CHECK(tether_state(r.w).pen_phase == 0);
    r.w.bright = 1;
    r.host.out.calls.clear();
    wall_pass(r.c, r.w);
    CHECK(pens_selected(r.host.out.calls, kPenWhite) == 1);
    CHECK(tether_state(r.w).pen_phase == 0);  // the ropes' count rests
    r.w.bright = 0;
    r.w.race.flicker_until = r.g.now;  // over at the moment itself
    r.host.out.calls.clear();
    wall_pass(r.c, r.w);
    CHECK(pens_selected(r.host.out.calls, 0x301) == 1);
}

TEST_CASE("walls: outside a race nothing; before the course shows and after the end only the counters run [BYTES seg12:0x3ea8-0x3eaf seg12:0x3f4c-0x3f53]") {
    Race r(0);
    r.w.race.lines[7] = WallLine{1, 100, 200, 300, 200};
    r.w.race.phase = kRaceNotShown;
    r.ship(0, 21778, 4827, 264);
    r.step(0, 110, 0);  // over a wall, were there one
    CHECK(r.S(0).vx == 110);
    CHECK(r.w.race.lines[7].frames_left == 0);
    CHECK(r.w.race.lines[0].frames_left == -1);
    CHECK(lines_drawn(r.lines()) == 1);  // the black one
    r.w.race.phase = kRaceOver;
    wall_pass(r.c, r.w);
    CHECK(r.w.race.lines[0].frames_left == -2);
    CHECK(lines_drawn(r.lines()) == 1);
    r.g.wave_kind = 3;
    wall_pass(r.c, r.w);
    CHECK(r.w.race.lines[0].frames_left == -2);
}

// ---- the collisions

TEST_CASE("wall hit: two ships thrown back in the recordings [BYTES seg12:0x4cb0-0x4643] [ORACLE race-0001]") {
    // Run `keys`, frames 657 and 658: the player flies into the wall at x = 22056. His edge is 96 units past it, 8/7 of
    // which push him back by 109; of his 110 come back 110 - (110·7)/4.
    Race r(0);
    r.ship(0, 21778, 4827, 264);
    r.step(0, 110, 0);
    CHECK(r.S(0).x == 21779);
    CHECK(r.S(0).y == 4827);
    CHECK(r.S(0).vx == -82);
    CHECK(r.S(0).vy == 0);
    CHECK(r.w.ships[0].tumbling == 1);
    CHECK(r.S(0).angle == 1);
    CHECK(r.w.ships[0].lockout.get() == 200300u);
    CHECK(r.w.race.flicker_until == 200300u);
    REQUIRE(r.host.sounds.size() == 1);
    CHECK(r.host.sounds[0] == std::array<int, 4>{7, 14, 0, 1});
    CHECK(r.S(0).walled_x == 21779 + 132);  // the centre after the push
    CHECK(r.w.ships[0].engine_health == 0);  // no damage of any kind: the record's words are as they were
    // Run `late`, frames 430 and 431: a computer ship off the screen rises over the wall at y = 3056.
    Race q(0);
    q.ship(1, 12964, 3060, 296).on_screen = 0;
    q.w.ships[1].lockout.set(777);
    q.step(1, 0, -20);
    CHECK(q.S(1).x == 12964);
    CHECK(q.S(1).y == 3058);
    CHECK(q.S(1).vx == 0);
    CHECK(q.S(1).vy == 15);
    CHECK(q.S(1).angle == 1);
    CHECK(q.w.ships[1].tumbling == 1);
    CHECK(q.w.ships[1].lockout.get() == 777u);  // no lock-out off the screen, so it tumbles for one step
    CHECK(q.w.race.flicker_until == 0u);
}

TEST_CASE("wall hit: across a slanting wall, and along it [BYTES seg12:0x424a-0x4643]") {
    // Wall 0 of Lazy Loop, (19556, 6056) to (16056, 11056): u = (-3500, 5000), its length 6134. From the right, the centre
    // (18200, 8800) at the last pass: side = -3500·2744 - -1356·5000 < 0, so -1:
    // e = (-(5000·132)/6134, -((3500·132)/6134)) = (-107, -75).
    REQUIRE(magnitude(-3500, 5000) == 6134);
    Race r(0);
    r.ship(0, 18068, 8668, 264);
    REQUIRE(r.S(0).walled_x == 18200);
    REQUIRE(r.S(0).walled_y == 8800);
    r.step(0, -180, 0);
    // The edge at q = (17888 - 107 - 19556 + 132, 8668 - 75 - 6056 + 132) = (-1643, 2669) from the wall's end;
    // past = -3500·2669 + 5000·1643 = -1126500, of the sign of the side: it has not gone over.
    CHECK(r.S(0).vx == -180);
    CHECK(r.S(0).x == 17888);
    // Further on, at 17528: q = (-2003, 2669), past = 673500, along = (5000·2669 + 3500·2003)/6134 = 3318 of 6134.
    r.S(0).x = 17528;
    r.S(0).walled_x = 18020;
    r.S(0).walled_y = 8800;
    wall_pass(r.c, r.w);
    // depth = ((673500/6134 = 109) << 3)/7 = 124; x -= (-107·124)/132 = -100, y -= (-75·124)/132 = -70.
    CHECK(r.S(0).x == 17528 + 100);
    CHECK(r.S(0).y == 8668 + 70);
    // vn = (-180·-107)/132 = 145; vx -= ((-107·145·7)/132 = -822)/4 = -205; vy -= ((-75·145·7)/132 = -576)/4 = -144.
    CHECK(r.S(0).vx == 25);
    CHECK(r.S(0).vy == 144);
}

TEST_CASE("wall hit: a speed of 3 or less counts as 4 toward the wall or away [BYTES seg12:0x44dd-0x4529]") {
    Race r(0);
    r.ship(0, 21778, 4827, 264);
    r.S(0).x = 21926;  // pushed there: 2 units past the wall
    r.S(0).vx = 2;
    wall_pass(r.c, r.w);
    CHECK(r.S(0).vx == 2 - 7);  // (132·4·7/132)/4
    Race q(0);
    q.ship(0, 21778, 4827, 264);
    q.S(0).x = 21926;
    wall_pass(q.c, q.w);
    CHECK(q.S(0).vx == 7);  // at rest it is pushed back and sent at the wall again, as the bytes have it
    for (const int v : {3, 4}) {  // 3 is the fastest that counts as 4
        Race k(0);
        k.ship(0, 21778, 4827, 264);
        k.S(0).x = 21926;
        k.S(0).vx = static_cast<std::int16_t>(v);
        wall_pass(k.c, k.w);
        CHECK(k.S(0).vx == v - 7);
    }
}

TEST_CASE("wall hit: what the wall leaves without a speed gets one of 2 to the right [BYTES seg12:0x4643-0x4657]") {
    // An object of 2 units has no edge beside a slanting wall: (1·5000)/6134 = 0. So nothing of its speed changes.
    Race r(0);
    r.fill(11, 1);
    ObjectRecord& o = r.w.pools.rec(11, 0);
    o.x = 17528, o.y = 8668, o.extent = 2;
    o.walled_x = 18200, o.walled_y = 8800;
    o.max_damage = 1000, o.on_damage.set(kDamageGeneric);
    wall_pass(r.c, r.w);
    CHECK(r.host.sounds.size() == 1);
    CHECK(o.vx == 2);
    CHECK(o.vy == 0);
    CHECK(o.x == 17528);
}

TEST_CASE("wall hit: an object that has jumped over a wall counts up to 300 units behind it [BYTES seg12:0x4bc5-0x4c7c]") {
    // The wall x = 22056 and an extent of 264: rightwards the object's corner may stand 299 past it, leftwards its far edge.
    struct Row {
        int x = 0, from = 0;
        bool hit = false;
    };
    for (const Row& k : std::vector<Row>{{22355, 21900, true}, {22356, 21900, false}, {21493, 22200, true}, {21492, 22200, false}}) {
        Race r(0);
        r.ship(0, k.x, 4827, 264);
        r.S(0).walled_x = static_cast<std::int16_t>(k.from);
        wall_pass(r.c, r.w);
        CAPTURE(k.x);
        CHECK(r.host.sounds.empty() != k.hit);
    }
}

TEST_CASE("wall hit: none past the wall's ends, and none that only touches its line [BYTES seg12:0x43c6-0x4416]") {
    Race r(0);
    // The edge exactly on the line x = 22056: past = 0, no side.
    r.ship(0, 21778, 4827, 264);
    r.step(0, 146 - 132, 0);
    CHECK(r.S(0).x + 264 == 22056);
    CHECK(r.S(0).vx == 14);
    // One unit further, at the same height.
    r.step(0, 1, 0);
    CHECK(r.host.sounds.size() == 1);
    // Above the wall's upper end, whose y is 3056: the edge's middle is at y = 3055.
    Race q(0);
    q.ship(0, 21778, 2923, 264);
    q.step(0, 110, 0);
    CHECK(q.S(0).vx == 110);
}

TEST_CASE("wall hit: an object that is no ship takes 50, and its tether lets go [BYTES seg12:0x4590-0x45b0 seg12:0x465d-0x4694]") {
    Race r(0);
    for (const int pool : {4, 6, 7, 9, 10, 11, 13}) {
        INFO("pool " << pool);
        r.fill(pool, 1);
        ObjectRecord& o = r.w.pools.rec(pool, 0);
        o.x = 21888, o.y = 4827, o.extent = 264;
        o.vx = 110, o.walled_x = 21910, o.walled_y = 4959;
        o.max_damage = 1000;
        o.on_damage.set(kDamageGeneric);
        o.owner_pool = 14, o.held_slot = 1;
        r.w.links[1].pool_b = 14, r.w.links[1].rec_b = 1;
        r.host.sounds.clear();
        r.host.calls.tethers.clear();
        wall_pass(r.c, r.w);
        CHECK(o.vx == -82);
        CHECK(o.damage == 50);
        CHECK(r.host.calls.tethers == std::vector<std::array<int, 3>>{{14, 1, kWeaponHook}});
        CHECK(r.host.sounds == std::vector<std::array<int, 4>>{{7, pool, 0, 1}});
        CHECK(o.angle == 0);
        o.state = 1;
    }
    CHECK(r.w.ships[0].tumbling == 0);
    // Pool 5's balls and whatever is fixed or out of play pass through.
    for (const int pool : {5, 11}) {
        INFO("pool " << pool);
        r.fill(pool, 2);
        for (int k = 0; k < 2; ++k) {
            ObjectRecord& o = r.w.pools.rec(pool, k);
            o.x = 21888, o.y = 4827, o.extent = 264;
            o.vx = 110, o.walled_x = 21910, o.walled_y = 4959;
            o.fixed = k == 0 ? 1 : 0;
            o.state = k == 0 || pool == 5 ? 0 : 1;
        }
        wall_pass(r.c, r.w);
        CHECK(r.w.pools.rec(pool, 0).vx == 110);
        CHECK(r.w.pools.rec(pool, 1).vx == 110);
        CHECK(r.w.pools.rec(pool, 0).walled_x == 21910);  // not stored either
    }
}

TEST_CASE("wall hit: a held object of a slot outside the three, and one without an extent, leave the pass standing [DESIGN ADR 0016 decisions 2 and 4]") {
    Race r(0);
    r.fill(11, 2);
    for (int k = 0; k < 2; ++k) {
        ObjectRecord& o = r.w.pools.rec(11, k);
        o.x = 21888, o.y = 4827, o.extent = k == 0 ? 264 : 1;
        o.vx = 110, o.walled_x = 21910, o.walled_y = 4959;
        o.max_damage = 1000, o.on_damage.set(kDamageGeneric);
    }
    r.w.pools.rec(11, 0).owner_pool = 14, r.w.pools.rec(11, 0).held_slot = 9;
    r.w.pools.rec(11, 1).x = 22100;  // its point went over the line
    wall_pass(r.c, r.w);
    CHECK(r.w.pools.rec(11, 0).vx == -82);
    CHECK(r.host.calls.tethers.empty());
    CHECK(r.w.pools.rec(11, 1).vx == 110);
    CHECK(r.w.pools.rec(11, 1).x == 22100);
}

TEST_CASE("wall hit: a wave's first pass stores the centres, and the objects after the first are tested in it already [BYTES seg12:0x43e5 seg12:0x4acc-0x4b04]") {
    Race r(0);
    r.w.race.centres_unset = 1;
    r.ship(0, 21778, 4827, 264);
    r.ship(1, 21778, 4327, 264);
    r.S(1).x = 21888, r.S(1).vx = 110;
    r.step(0, 110, 0);
    // The store comes with the last wall, 21, so wall 11 finds no centre yet for either ship.
    CHECK(r.S(0).vx == 110);
    CHECK(r.S(1).vx == 110);
    CHECK(r.S(0).walled_x == 21888 + 132);
    CHECK(r.w.race.centres_unset == 0);
    // On the last wall itself, (7056, 3056) to (22056, 3056), the second ship is tested after the first one's store.
    Race q(0);
    q.w.race.centres_unset = 1;
    q.ship(0, 15000, 3060, 264);
    q.ship(1, 15500, 3060, 264);
    q.S(1).y = 3040, q.S(1).vy = -20;
    q.step(0, 0, -20);
    CHECK(q.S(0).vy == -20);
    CHECK(q.S(1).vy == 15);
}

// ---- the computer ships at a wall

namespace {

// Ship 1 at the wall x = 22056, over and over, flying to flag `flag`; the hits that it survives.
int hits_survived(Race& r, int flag, int most) {
    for (int k = 1; k <= most; ++k) {
        r.ship(1, 21778, 4827, 264);
        r.w.ships[1].checkpoint = static_cast<std::uint8_t>(flag);
        r.step(1, 110, 0);
        REQUIRE(r.S(1).vx == -82);
        if (!r.host.calls.destroyed.empty()) return k - 1;
    }
    return most;
}

}  // namespace

TEST_CASE("wall hits: a computer ship goes at its tenth with one flag, for flag 0 of a session's first race at its ninth [BYTES seg12:0x452e-0x458c seg12:0x4b92-0x4bad]") {
    Race r(0);
    r.w.ships[1].goal_pool = 12;  // no flag and no tank: it is not sent back
    CHECK(hits_survived(r, 1, 20) == 9);
    CHECK(r.host.calls.destroyed == std::vector<std::array<int, 2>>{{14, 1}});
    // DGROUP:0x1c08 holds 0 in a fresh process, and the first hit at flag 0 counts already.
    Race first(0);
    first.w.ships[1].goal_pool = 12;
    CHECK(hits_survived(first, 0, 20) == 8);
    // Another flag in between starts the count again, hit or not.
    Race other(0);
    other.w.ships[1].goal_pool = 12;
    CHECK(hits_survived(other, 1, 9) == 9);
    other.ship(1, 12980, 4200, 264);
    other.w.ships[1].checkpoint = 2;
    wall_pass(other.c, other.w);
    CHECK(other.w.race.hits[1] == 0);
    CHECK(other.w.race.hit_flag[1] == 1);  // the flag of the last hit stays, so the next one at flag 1 counts as a further one
    CHECK(hits_survived(other, 1, 20) == 8);
    // The player's own ship is spared, but not in the demo.
    Race mine(0);
    for (int k = 0; k < 12; ++k) {
        mine.ship(0, 21778, 4827, 264);
        mine.step(0, 110, 0);
    }
    CHECK(mine.host.calls.destroyed.empty());
    CHECK(mine.w.race.hits[0] == 0);
    mine.g.player_game = 0;
    mine.w.ships[0].goal_pool = 12;
    for (int k = 0; k < 9; ++k) {
        mine.ship(0, 21778, 4827, 264);
        mine.step(0, 110, 0);
    }
    CHECK(mine.host.calls.destroyed.size() == 1);
}

TEST_CASE("wall hits: a computer ship whose goal the wall now parts from it goes back a flag, or gives up its tank [BYTES seg12:0x4707-0x4ac8]") {
    // The wall x = 22056 again. After the hit the ship stands at (21779, 4827): e = (132, 0), back = (132·200)/132 = 200,
    // K = (21779 - 200 - 22056 + 132 - 50, 4827 - 3056 + 132 - 50) = (-395, 1853); u = (1, 5000) with 1 for 0.
    // For a goal at (gx, 4827): D = (gx - 21779 + 50 + 200 - 132, 50 - 132) = (gx - 21661, -82);
    // slant = (10·-82)/5000 - 10·Dx = -10·Dx; way = (-395000 - 1853000/5000)/(-10·Dx) = 395370/(10·Dx).
    const auto after_hit = [](int goal_pool, int gx, int checkpoint) {
        Race r(0);
        r.fill(4, 1);
        r.w.pools.rec(4, 0).x = static_cast<std::int16_t>(gx);
        r.w.pools.rec(4, 0).y = 4827;
        r.w.pools.rec(4, 0).state = 1;
        r.post(checkpoint).x = static_cast<std::int16_t>(gx);
        r.post(checkpoint).y = 4827;
        for (int k = 0; k < r.course.posts; ++k)  // the wall of entry 11 alone
            if (k != 11) r.post(k).race_status = static_cast<std::uint8_t>(k + kFirstPost);
        r.ship(1, 21778, 4827, 264);
        ShipRecord& s = r.w.ships[1];
        s.checkpoint = static_cast<std::uint8_t>(checkpoint);
        s.goal_pool = static_cast<std::int16_t>(goal_pool), s.goal_rec = goal_pool == 4 ? 0 : 77;
        r.w.race.tank[1] = 0;
        r.step(1, 110, 0);
        REQUIRE(r.S(1).x == 21779);
        return std::array<int, 4>{static_cast<std::int8_t>(s.checkpoint), s.goal_pool, s.goal_rec, r.w.race.tank[1]};
    };
    const std::array<int, 4> back{2, 8, 77, 0}, on{3, 8, 77, 0};
    CHECK(after_hit(8, 21661 + 2000, 3) == back);  // 19 percent of the way, 37 along the wall; the goal record waits
    CHECK(after_hit(8, 21661 + 806, 3) == back);   // 395370/8060 = 49
    CHECK(after_hit(8, 21661 + 790, 3) == on);     // 395370/7900 = 50
    CHECK(after_hit(8, 21661 - 500, 3) == on);     // on the ship's side: a negative way
    CHECK(after_hit(8, 21661 + 2000, 0) == std::array<int, 4>{7, 8, 77, 0});  // flag 0 goes back to the last one
    CHECK(after_hit(4, 21661 + 2000, 3) == std::array<int, 4>{3, 8, 5, -1});  // the tank for the flag it flew to
    CHECK(after_hit(4, 21661 + 790, 3) == std::array<int, 4>{3, 4, 0, 0});
    CHECK(after_hit(12, 21661 + 2000, 3) == std::array<int, 4>{3, 12, 77, 0});
}

TEST_CASE("wall hits: a goal so far behind the wall that the wall is at 1 percent of the way does not count [BYTES seg12:0x4a43-0x4a73]") {
    // The wall x = 3056 from (3056, 15056) up to (3056, 7056), hit from its left: after the hit the ship stands at (2779,
    // 11000). K = (-395, -3974), u = (1, -8000), D = (gx - 2661, -82): way = (-395000 - 496)/(-10·Dx), 49 along the wall.
    const auto flag_after = [](int gx) {
        Race r(0);
        r.post(3).x = static_cast<std::int16_t>(gx), r.post(3).y = 11000;
        for (int k = 0; k < r.course.posts; ++k)  // the wall of entry 19 alone
            if (k != 19) r.post(k).race_status = static_cast<std::uint8_t>(k + kFirstPost);
        r.ship(1, 2778, 11000, 264);
        r.w.ships[1].checkpoint = 3;
        r.w.ships[1].goal_pool = kPoolGatePosts;
        r.step(1, 110, 0);
        REQUIRE(r.S(1).x == 2779);
        return static_cast<int>(r.w.ships[1].checkpoint);
    };
    CHECK(flag_after(2661 + 19774) == 2);  // 395496/197740 = 2
    CHECK(flag_after(2661 + 19775) == 3);  // 395496/197750 = 1
}

TEST_CASE("wall hits: three computer ships of a recorded Grand Prix go back a flag at the walls they flew into [BYTES seg12:0x4a75-0x4a9c] [ORACLE race-0002]") {
    // Run `gp5`, the last sample of each before its flag index fell by one with its laps and its goal record as they were:
    // ship 3 at frame 1768 (1 to 0), ship 2 at 3315 (6 to 5) and at 4035 (0 to 13). Coasting on from there each meets a wall.
    struct Sample {
        int x = 0, y = 0, vx = 0, vy = 0, flag = 0, goal_rec = 0, back = 0;
    };
    for (const Sample& k : std::vector<Sample>{{16743, 11209, -90, -43, 1, 3, 0}, {16654, 5557, 57, -5, 6, 8, 5}, {4707, 14634, 102, 17, 0, 2, 13}}) {
        INFO("at " << k.x << " " << k.y);
        Race r(2);
        r.S(0).state = 1;
        r.ship(1, k.x, k.y, 264);
        ShipRecord& s = r.w.ships[1];
        s.checkpoint = static_cast<std::uint8_t>(k.flag), s.goal_pool = 8, s.goal_rec = static_cast<std::int16_t>(k.goal_rec);
        r.w.race.hit_flag[1] = -5;
        int frames = 0;
        while (frames < 12 && r.host.sounds.empty()) {
            r.step(1, k.vx, k.vy);
            ++frames;
        }
        CHECK(frames < 12);
        CHECK(static_cast<int>(s.checkpoint) == k.back);
        CHECK(s.goal_rec == k.goal_rec);
    }
}

// ---- the finish line

TEST_CASE("finish line: two white pixels right of the gate's middle, from 3000 to 6000 [BYTES seg12:0x4d8e-0x4f44] [ORACLE race-0001]") {
    Race r(0);
    r.ship(0, 12980, 5500, 264);
    draw_finish_line(r.c, r.w);
    const FinishLineDrawn& l = r.w.race.finish_line;
    CHECK(l.drawn == 1);
    CHECK(l.x == 558);    // ((13000 - 12980) >> 4 << 1) + 512 + (22 << 1)
    CHECK(l.y0 == 33);    // ((3000 - 5500 + 50) >> 4 << 1) + 341
    CHECK(l.y1 == 409);   // ((6000 - 5500 + 50) >> 4 << 1) + 341
    REQUIRE(r.host.out.calls.size() == 1);
    CHECK(r.host.out.calls[0] == pat_blt_call(kDcWindow, l.x, 33, 2, 376, kWhiteness));
    CHECK(r.f.player_redraw == 0);
    // The ship moves on by 400 units: the old line is blacked first, and the new one cuts its cell of 33 pixels.
    r.ship(0, 13380, 5500, 264);
    r.host.out.calls.clear();
    draw_finish_line(r.c, r.w);
    CHECK(l.x == 508);  // (-380 >> 4 = -24) << 1, + 512 + 44
    REQUIRE(r.host.out.calls.size() == 2);
    CHECK(r.host.out.calls[0] == pat_blt_call(kDcWindow, 558, 33, 2, 376, kBlackness));
    CHECK(r.host.out.calls[1] == pat_blt_call(kDcWindow, 508, 33, 2, 376, kWhiteness));
    CHECK(r.f.player_redraw == 0);  // its left edge, 512, is past the line's 510
    r.ship(0, 13364, 5500, 264);
    draw_finish_line(r.c, r.w);
    CHECK(l.x == 510);
    CHECK(r.f.player_redraw == 0);
    r.ship(0, 13348, 5500, 264);
    draw_finish_line(r.c, r.w);
    CHECK(l.x == 512);
    CHECK(r.f.player_redraw == 1);
    r.f.player_redraw = 0;
    r.ship(0, 13100, 5500, 264);
    draw_finish_line(r.c, r.w);
    CHECK(l.x == 542);
    CHECK(r.f.player_redraw == 1);  // 512 + 33 > 542
}

TEST_CASE("finish line: none before the course shows, taken away once the race is over, and none off the play area [BYTES seg12:0x4d9d-0x4db5 seg12:0x4e38-0x4ea8]") {
    Race r(0);
    r.ship(0, 12980, 5500, 264);
    r.w.race.phase = kRaceNotShown;
    draw_finish_line(r.c, r.w);
    CHECK(r.host.out.calls.empty());
    CHECK(r.w.race.finish_line.drawn == 0);
    r.w.race.phase = kRaceRuns;
    draw_finish_line(r.c, r.w);
    r.w.race.phase = kRaceOver;
    r.host.out.calls.clear();
    draw_finish_line(r.c, r.w);
    REQUIRE(r.host.out.calls.size() == 1);
    CHECK(r.host.out.calls[0] == pat_blt_call(kDcWindow, 558, 33, 2, 376, kBlackness));
    CHECK(r.w.race.finish_line.drawn == 0);
    draw_finish_line(r.c, r.w);
    CHECK(r.host.out.calls.size() == 1);
    // At the play area's very edges the line is worked out and not drawn.
    Race q(0);
    q.ship(0, 13000 + (512 + 44) * 8, 5500, 264);
    draw_finish_line(q.c, q.w);
    CHECK(q.w.race.finish_line.x == 0);
    CHECK(q.w.race.finish_line.drawn == 1);
    CHECK(q.host.out.calls.empty());
}

// ---- the bounce of the gun's shots

TEST_CASE("ricochet: the first wall on a shot's way, when, and the velocity mirrored at it [BYTES seg11:0x5626-0x591c]") {
    Race r(0);
    ShotState& s = shot_state(r.w);
    s.substep = 1000;
    const auto aim = [&r, &s](int x, int y, int vx, int vy) {
        s.word(2, shot::kWorldX) = static_cast<std::int16_t>(x), s.word(2, shot::kWorldY) = static_cast<std::int16_t>(y);
        s.word(2, shot::kVx) = static_cast<std::int16_t>(vx), s.word(2, shot::kVy) = static_cast<std::int16_t>(vy);
        s.set_dword(2, shot::kRicoAt, 7);
        s.word(2, shot::kRicoVx) = s.word(2, shot::kRicoVy) = 99;
        const MoverScope scope(r.host, r.c);
        REQUIRE(r.host.with_shots([](ShotCtx& c) { aim_ricochet(c, 2); }));
        return std::array<int, 3>{static_cast<int>(s.dword(2, shot::kRicoAt)), s.word(2, shot::kRicoVx), s.word(2, shot::kRicoVy)};
    };
    // Right, at the wall from (22000, 3000) to (22000, 8000): A = (2056, -944), U = (56, 5056) with the 56 added twice, its
    // length 5056. v = (30, 1), the 0 taken for 1: det = 56 - 151680 = -151624; num = 30·-944 - 2056 = -30376;
    // along = ((-1518·5056)/-151624)·20 = 50·20 = 1000; at ((1000·56)/5056 + 2056)/30 = 68.
    // across = 151624/5056 = 29: (30 - (2·29·5056)/5056, 1 + (2·29·56)/5056) = (-28, 1).
    CHECK(aim(20000, 4000, 30, 0) == std::array<int, 3>{1068, -28, 1});
    // Nothing unless a race runs.
    r.w.race.phase = kRaceNotShown;
    CHECK(aim(20000, 4000, 30, 0) == std::array<int, 3>{7, 99, 99});
    r.w.race.phase = kRaceRuns;
    r.g.wave_kind = 3;
    CHECK(aim(20000, 4000, 30, 0) == std::array<int, 3>{7, 99, 99});
    r.g.wave_kind = kRaceWave;
    // Away from the course no wall is met, and the slot's words stay.
    CHECK(aim(23000, 1000, 30, -30) == std::array<int, 3>{7, 99, 99});
    // Down at the wall from (9000, 6000) to (19500, 6000), |vy| the larger: A = (-2944, 1056), U = (10556, 56), length
    // 10556; v = (1, 45): det = 475020 - 56 = 474964; num = 1056 + 2944·45 = 133536; along = ((6676·10556)/474964)·20 =
    // 148·20 = 2960; at ((2960·56)/10556 + 1056)/45 = 1071/45 = 23. across = (56 - 475020)/10556 = -44:
    // (1 - (2·-44·56)/10556, 45 + (2·-44·10556)/10556) = (1, -43).
    CHECK(aim(12000, 5000, 0, 45) == std::array<int, 3>{1023, 1, -43});
}

TEST_CASE("ricochet: aimed when the gun fires while the race runs, and again behind each bounce [BYTES seg11:0x53c2-0x53e5 seg8:0x3c60-0x3c6a seg13:0x2100-0x2115]") {
    // What seg11:0x5626 makes of slot 0 as it stands.
    const auto aimed = [](Race& r) {
        ShotState& s = shot_state(r.w);
        const std::array<int, 3> was{static_cast<int>(s.dword(0, shot::kRicoAt)), s.word(0, shot::kRicoVx), s.word(0, shot::kRicoVy)};
        s.set_dword(0, shot::kRicoAt, 0);
        s.word(0, shot::kRicoVx) = s.word(0, shot::kRicoVy) = 0;
        REQUIRE(r.host.with_shots([](ShotCtx& c) { aim_ricochet(c, 0); }));
        CHECK(was == std::array<int, 3>{static_cast<int>(s.dword(0, shot::kRicoAt)), s.word(0, shot::kRicoVx), s.word(0, shot::kRicoVy)});
        return was;
    };
    const auto armed = [](Race& r) {
        r.ship(0, 20000, 4000, 264);
        r.S(0).frame = 4;  // at the wall x = 22000
        ShipRecord& s = r.w.ships[0];
        s.gun_health = 100, s.alive = 1, s.barrels = 1, s.barrel0_alive = 1, s.roster_index = -1;
        r.g.game_frames = 1000;
        place_shot_slots(shot_state(r.w));
        shot_state(r.w).substep = 5000;
    };
    Race r(0);
    armed(r);
    const MoverScope scope(r.host, r.c);
    r.host.fire(0);
    ShotState& s = shot_state(r.w);
    REQUIRE(s.word(0, shot::kAge) == 0);
    const std::array<int, 3> first = aimed(r);
    CHECK(first[0] > 5000);
    CHECK(first[1] < 0);  // back from the wall
    // The bounce: the slot gets the velocity, and the next wall is looked for from there.
    s.word(0, shot::kLife) = 102;
    s.substep = static_cast<std::uint32_t>(first[0]);
    REQUIRE(r.host.with_shots([](ShotCtx& c) { (void)shot_update(c, 0, 0); }));
    CHECK(s.word(0, shot::kVx) == first[1]);
    CHECK(s.dword(0, shot::kRicoAt) > s.substep);
    // The shot of a gun that stands in the way is aimed the same [BYTES seg13:0x2100-0x2115].
    Race p(0);
    armed(p);
    p.fill(11, 1);
    ObjectRecord& gun = p.w.pools.rec(11, 0);
    gun.x = 20000, gun.y = 4000, gun.extent = 264, gun.frame = 4;
    const MoverScope third(p.host, p.c);
    REQUIRE(p.host.with_shots([](ShotCtx& c) { object_shot(c, 11, 0); }));
    REQUIRE(shot_state(p.w).word(0, shot::kAge) == 0);
    CHECK(aimed(p)[0] > 5000);
    // Before the course shows and after the race no wall is there.
    for (const std::uint8_t phase : {kRaceNotShown, kRaceOver}) {
        Race q(0);
        armed(q);
        q.w.race.phase = phase;
        const MoverScope other(q.host, q.c);
        q.host.fire(0);
        CHECK(shot_state(q.w).word(0, shot::kAge) == 0);
        CHECK(shot_state(q.w).dword(0, shot::kRicoAt) == 0u);
    }
}

// ---- the skid

namespace {

// A thrust of ship 0 flying down at 100, its nose to the right, with `thrust` of its 314 mass: what it adds is
// (16·thrust·mult)/314 to the right, all of it across the way.
struct Skid {
    Race r;
    std::uint32_t before = 0;
    Skid(int thrust_word, int mult, int speed = 100) {
        ShipRecord& s = r.w.ships[0];
        s.roster_index = -1, s.thrust = static_cast<std::int16_t>(thrust_word), s.thrust_mult = static_cast<std::int16_t>(mult);
        s.fuel = 1000, s.thruster_health = 100, s.overthrust_cool = 8, s.flame_until.set(0xffffffffu);
        r.S(0).mass = 314, r.S(0).frame = 4, r.S(0).vy = static_cast<std::int16_t>(speed);
    }
    bool drew() {
        before = r.rng.state();
        thrust(r.c.flight, 0, 0);
        return r.rng.state() != before;
    }
    int screeches() const {
        int n = 0;
        for (const std::array<int, 4>& k : r.host.sounds) n += k == std::array<int, 4>{0x28, 14, 0, 1} ? 1 : 0;
        return n;
    }
};

}  // namespace

TEST_CASE("skid: a hard thrust across the way draws once and may screech, then nothing for 1500 ms [BYTES seg11:0x6730-0x6846]") {
    // 3200/314 = 10 across, times 314 = 3140: above 2950, and 50 below the speed of 100. The roll is 3100 ... 4099.
    Skid soft(188, 1);  // 3008/314 = 9, 2826: too little
    CHECK_FALSE(soft.drew());
    CHECK(soft.r.w.race.skid_due == 0u);
    Skid hard(300, 1);  // 15, 4710: heard whatever the roll is
    CHECK(hard.drew());
    CHECK(hard.screeches() == 1);
    CHECK(hard.r.w.race.skid_due == 201500u);
    CHECK(hard.r.S(0).vx == 15);
    hard.r.S(0).vx = 0;
    CHECK_FALSE(hard.drew());  // 1500 ms have not passed
    hard.r.g.now = 201500u;
    CHECK_FALSE(hard.drew());  // at the moment itself neither
    hard.r.S(0).vx = 0;
    hard.r.g.now = 201501u;
    CHECK(hard.drew());
    // The roll decides in between, and either way the 1500 ms start.
    int heard = 0;
    for (int k = 0; k < 40; ++k) {
        Skid some(230, 1);  // 3680/314 = 11, 3454
        some.r.rng.srand(static_cast<std::uint16_t>(k * 977));
        is::shell::Rng same;
        same.srand(static_cast<std::uint16_t>(k * 977));
        const int roll = is::shell::rand_word(same) % 1000 + 3100;
        CHECK(some.drew());
        CHECK(some.r.rng.state() == same.state());
        CHECK(some.screeches() == (roll < 3454 ? 1 : 0));
        CHECK(some.r.w.race.skid_due == 201500u);
        heard += some.screeches();
    }
    CHECK(heard > 0);
    CHECK(heard < 40);
    // A third for an OverThruster's burst: 3·100: 4800/314 = 15, 4710/3 = 1570.
    Skid burst(100, 3);
    CHECK_FALSE(burst.drew());
    Skid twice(150, 2);  // the same push with a multiplier of 2 counts whole
    CHECK(twice.drew());
    // Slower than five times the push: 75 is not below 75.
    Skid slow(300, 1, 75);
    CHECK_FALSE(slow.drew());
    Skid fast(300, 1, 76);
    CHECK(fast.drew());
}

TEST_CASE("skid: only while a race runs [BYTES seg11:0x6730-0x674b]") {
    Skid line_up(300, 1);
    line_up.r.w.race.phase = kRaceNotShown;
    CHECK_FALSE(line_up.drew());
    Skid over(300, 1);
    over.r.w.race.phase = kRaceOver;
    CHECK_FALSE(over.drew());
    Skid other(300, 1);
    other.r.g.wave_kind = 3;
    CHECK_FALSE(other.drew());
}

// ---- the collisions off the screen

TEST_CASE("pairs: off the screen a race's object meets the ships there, with Detail above 1 [BYTES seg8:0x50e1-0x5221]") {
    Race r(0);
    r.fill(kPoolShips, 4);
    r.g.last_ship = 3;
    for (int i = 0; i < 4; ++i) r.ship(i, 19500, 11000, 264).on_screen = 0;
    ObjectRecord& flag = r.post(1);  // (19000, 11000)
    flag.size = 14, flag.extent = 112, flag.on_screen = 0;
    flag.scr_x = flag.scr_y = -1000;
    r.S(0).x = 19100, r.S(0).on_screen = 1;  // on the screen: not looked at
    r.S(1).x = 19100, r.S(1).state = 1;
    r.S(2).x = 19100, r.S(2).scr_x = -1000;
    r.S(3).x = 19100;
    r.view.x0l = 10000, r.view.y0l = 10000;
    const auto pair = [&r] {
        CollideCtx x = frame_collide_ctx(r.c, r.w);
        return find_pair(x, pool_rec(kPoolGatePosts, 3));
    };
    CHECK(pair() == 0x0e02u);
    CHECK(flag.scr_x == 1125);  // (19000 - 10000) >> 3: both points made anew
    CHECK(flag.scr_y == 125);
    CHECK(r.S(2).scr_x == 1137);
    CHECK(flag.collided == 1);
    CHECK(r.S(2).collided == 1);
    CHECK(pair() == 0xffffu);  // collided already
    flag.collided = 0;
    r.w.detail = 1;
    CHECK(pair() == 0xffffu);  // the list of what is on the screen, which is empty here
    r.w.detail = 2;
    r.g.wave_kind = 3;
    CHECK(pair() == 0xffffu);
}
