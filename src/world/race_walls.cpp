// The walls of a race, the finish line and the bounce of the gun's shots (race_walls.h).
#include "world/race_walls.h"

#include <array>
#include <cstdint>

#include "base/arith16.h"
#include "base/index.h"
#include "world/collide.h"
#include "world/flight.h"
#include "world/line.h"
#include "world/race_course.h"
#include "world/shots.h"
#include "world/sprite.h"
#include "world/tank.h"
#include "world/tether.h"
#include "world/update.h"
#include "world/view.h"
#include "world/world.h"

namespace is::world {

namespace {

// Entry i of the course is pool-8 record i + 2, whatever the number of gates: a race has one gate [BYTES seg12:0x4077
// seg12:0x40ac seg12:0x4b57].
constexpr int kFirstPost = 2;
// A wall runs between the middles of its posts, as far from their corners as half a flag is wide [BYTES
// seg12:0x4b82-0x4b8e seg11:0x579e].
constexpr std::int16_t kPostMiddle = 0x38;

constexpr std::int16_t kWallsSeenFrom = 1500;       // units past the view's edge, 0x5dc [BYTES seg12:0x4190 seg12:0x41c0]
constexpr std::int16_t kWallReach = 300;            // units between an object's box and a wall's, 0x12c [BYTES seg12:0x4bda seg12:0x4c1c]
constexpr std::int16_t kWallDamage = 50;            // what a wall does to an object that is no ship [BYTES seg12:0x4596]
constexpr std::int16_t kSlowestRebound = 4;         // the normal speed taken for one of 3 or less [BYTES seg12:0x44ed seg12:0x4518-0x4529]
constexpr std::int16_t kHitsToDestroy = 8;          // more further hits at one flag destroy a computer ship [BYTES seg12:0x455c]
constexpr std::uint32_t kWallTumbleMs = 300;        // [BYTES seg12:0x46e0]
constexpr std::int16_t kBehindWall = 200;           // how far back from the wall the way to the goal is looked at from [BYTES seg12:0x470d]
constexpr int kSoundBounce = 7;                     // [BYTES seg12:0x469f]
constexpr int kFinishLineAt = 22;                   // << Size pixels right of the gate's middle [BYTES seg12:0x4df6]
constexpr std::int16_t kFinishLineWidth = 2;        // pixels [BYTES seg12:0x4e88 seg12:0x4f05]
constexpr std::int32_t kFarthestBounce = 50000;     // sub-steps, 0xc350 [BYTES seg11:0x5635]

// The pools whose objects the walls stop: 4 ... 14 without the snowballs and fireballs, the posts and the gate's
// middles [BYTES seg12:0x4d71 seg12:0x4d2a-0x4d40].
constexpr std::array<int, 8> kStoppedPools = {kPool4, 6, kPool7, kPool9, kPool10, 11, 13, kPoolShips};

const ObjectRecord& post(const World& w, int entry) { return obj(w, kPoolGatePosts, entry + kFirstPost); }
// The entry that the wall of entry i runs to, from the record's byte +0x51; i itself for no wall.
int wall_link(const World& w, int i) { return s8(post(w, i).race_status) - kFirstPost; }

// ---- the lines

void line(const UpdateCtx& c, Blitter* out, const WallLine& l) {
    if (out) draw_clipped_line(*out, kDcWindow, c.view.play_w, c.view.play_h, l.x0, l.y0, l.x1, l.y1);
}

// The lines whose time is up, in black at the ends they were drawn with [BYTES seg12:0x3ee8-0x3f47]. The counters run
// in every frame, before the start and after the end of the race too.
void erase_due_lines(const UpdateCtx& c, World& w, int walls) {
    Blitter* out = c.host.blitter();
    const PenId old = out ? out->select_pen(kDcWindow, kPenBlack) : kPenNone;
    for (int i = 0; i < walls; ++i) {
        WallLine& l = w.race.lines[ix(i)];
        l.frames_left = sub16(l.frames_left, 1);
        if (l.frames_left == 0) line(c, out, l);
    }
    if (out) out->select_pen(kDcWindow, old);
}

// The walls' pen [BYTES seg12:0x3f8d-0x3fe0]: white with INI `Bright`; for 300 ms after a ship on the screen has hit a
// wall the ropes' four in turn, which the ropes' own count DGROUP:0x915a picks; else the first of them, the red one.
PenId wall_pen(const UpdateCtx& c, World& w) {
    if (w.bright != 0) return kPenWhite;
    TetherState& ropes = tether_state(w);
    if (!(w.race.flicker_until > c.flight.g.now)) return ropes.pens[0];
    ropes.pen_phase = add16(ropes.pen_phase, 1);
    if (ropes.pen_phase > 3) ropes.pen_phase = 0;
    return ropes.pens[ix(ropes.pen_phase & 3)];
}

// One axis of a wall's end on the screen [BYTES seg12:0x40ac-0x40d3]: its distance from the player in pixels, from the
// player's place on the screen, and `lead`, which moves it on by the player's speed and half a flag.
std::int16_t line_end(std::int16_t end, std::int16_t player, std::int16_t player_scr, std::int16_t lead, int size) {
    return add16(add16(shl16(sar16(sub16(end, player), 4), size), player_scr), lead);
}
// [BYTES seg12:0x3ec3-0x3ee1]
std::int16_t line_lead(std::int16_t v, int size) { return add16(shl16(sar16(v, 4), size), shl16(3, size)); }

// Whether [low, high] comes within kWallsSeenFrom units of the view round `at`, on one axis: its upper end in 32 bits,
// its lower one in 16 [BYTES seg12:0x4161-0x41c8 seg12:0x41ca-0x4218]. The half width is that of the view, which the
// port keeps no larger than the world [DESIGN ADR 0006 decision 6].
bool near_view(std::int16_t at, std::int16_t play, std::int16_t shift, std::int16_t low, std::int16_t high) {
    const std::int16_t half = half16(shl16(view_span(play, shift), shift & 15));
    if (!(add32(add32(at, half), kWallsSeenFrom) > low)) return false;
    return sub16(sub16(at, half), kWallsSeenFrom) < high;
}

// How many frames a line stays as it is: fewer the faster the player flies, `speed` in pixels a frame [BYTES
// seg12:0x421d-0x4235 seg12:0x3fef-0x4023].
std::int16_t frames_of_line(std::int16_t speed, std::int16_t detail) {
    if (mul16(sub16(4, detail), 5) < speed) return 1;
    if (sub16(0, sub16(mul16(detail, 3), 10)) < speed) return 2;
    return speed > 0 ? std::int16_t{3} : std::int16_t{4};
}

// The walls drawn anew [BYTES seg12:0x3f56-0x4235]. A wall too far from the view gets the count -1, so that the next
// frame looks at it again.
void draw_walls(const UpdateCtx& c, World& w, const RaceCourse& course) {
    const WaveGlobals& g = c.flight.g;
    const ObjectRecord& P = obj(w, g.ship_pool, g.player);
    const int size = g.size & 15;
    const std::int16_t speed = sar16(shl16(add16(abs16(P.vx), abs16(P.vy)), size), 4);
    const std::int16_t lead_x = line_lead(P.vx, size), lead_y = line_lead(P.vy, size);
    Blitter* out = c.host.blitter();
    const PenId pen = wall_pen(c, w);
    const PenId old = out ? out->select_pen(kDcWindow, pen) : kPenNone;
    for (int i = 0; i < course.posts; ++i) {
        const int link = wall_link(w, i);
        WallLine& l = w.race.lines[ix(i)];
        if (link == i || l.frames_left > 0) continue;
        const ObjectRecord& A = post(w, i);
        const ObjectRecord& B = post(w, link);
        l.x0 = line_end(A.x, P.x, P.scr_x, lead_x, size);
        l.y0 = line_end(A.y, P.y, P.scr_y, lead_y, size);
        l.x1 = line_end(B.x, P.x, P.scr_x, lead_x, size);
        l.y1 = line_end(B.y, P.y, P.scr_y, lead_y, size);
        const WallBox box = wall_box(course, i);
        if (near_view(P.x, c.view.play_w, c.view.shift, box.min_x, box.max_x) &&
            near_view(P.y, c.view.play_h, c.view.shift, box.min_y, box.max_y)) {
            l.frames_left = frames_of_line(speed, g.detail);
            line(c, out, l);
        } else {
            l.frames_left = -1;
        }
    }
    if (out) out->select_pen(kDcWindow, old);
}

// ---- the collisions

// A wall from a to b, and the vector between them.
struct Wall {
    std::int16_t ax = 0, ay = 0, bx = 0, by = 0;
    std::int32_t ux = 0, uy = 0;
    std::int32_t length = 1;  // seg8:0x35d0, never 0 for a wall of the three courses
    bool last = false;        // the course's last: its pass stores the objects' centres
};

Wall wall_between(const ObjectRecord& A, const ObjectRecord& B) {  // [BYTES seg12:0x4b4b-0x4b8e seg12:0x4c7f-0x4cad]
    Wall wall;
    wall.ax = add16(A.x, kPostMiddle);
    wall.ay = add16(A.y, kPostMiddle);
    wall.bx = add16(B.x, kPostMiddle);
    wall.by = add16(B.y, kPostMiddle);
    wall.ux = sub16(wall.bx, wall.ax);
    wall.uy = sub16(wall.by, wall.ay);
    wall.length = magnitude(wall.ux, wall.uy);
    return wall;
}

// What the walls test and push.
struct Loose {
    int pool = 0, rec = 0;
    ObjectRecord& o;
    std::int32_t half = 0;  // half its extent
};

// The object's box, grown by kWallReach, against the wall's on one axis: the upper end in 32 bits, the lower in 16
// [BYTES seg12:0x4bc5-0x4c2f seg12:0x4c32-0x4c7c].
bool reaches(std::int16_t at, std::int32_t half, std::int16_t a, std::int16_t b) {
    if (!(add32(at, mul32(add32(half, kWallReach / 2), 2)) > min16(a, b))) return false;
    return sub16(at, kWallReach) < max16(a, b);
}

// An object's way over a wall's line: the edge that faces the wall, from its centre, and how far that edge is past the
// line (times the wall's length, and with the side as its sign).
struct Crossing {
    std::int16_t ex = 0, ey = 0;
    std::int32_t past = 0;
    bool over = false;
};

// [BYTES seg12:0x4cb0-0x4d24 seg12:0x4240-0x4416]: the side the centre stood on at the end of the last pass (on the line
// counts as the one side), the edge half an extent from the centre across to the wall, and where that edge is now. It has
// gone over when it stands on the other side, between the wall's ends.
Crossing cross_wall(const Wall& wall, const Loose& l) {
    const ObjectRecord& o = l.o;
    const std::int32_t wx = sub16(o.walled_x, wall.ax), wy = sub16(o.walled_y, wall.ay);
    const std::int32_t side = sub32(mul32(wall.ux, wy), mul32(wx, wall.uy)) < 0 ? -1 : 1;
    Crossing x;
    x.ex = lo16(div32_or_zero(mul32(mul32(side, wall.uy), l.half), wall.length));
    x.ey = sub16(0, lo16(div32_or_zero(mul32(mul32(side, wall.ux), l.half), wall.length)));
    const std::int32_t qx = add32(sub32(add32(o.x, x.ex), wall.ax), l.half);
    const std::int32_t qy = add32(sub32(add32(o.y, x.ey), wall.ay), l.half);
    x.past = sub32(mul32(wall.ux, qy), mul32(wall.uy, qx));
    const std::int32_t along = div32_or_zero(add32(mul32(wall.uy, qy), mul32(wall.ux, qx)), wall.length);
    x.over = mul32(x.past, side) < 0 && along > 0 && along < wall.length;
    return x;
}

// The object moved back by 8/7 of the way its edge has gone past the wall [BYTES seg12:0x4419-0x44aa].
void push_back(const Wall& wall, const Crossing& x, const Loose& l) {
    const std::int32_t depth = div32(shl32(abs32(div32_or_zero(x.past, wall.length)), 3), 7);
    l.o.x = sub16(l.o.x, lo16(div32_or_zero(mul32(x.ex, depth), l.half)));
    l.o.y = sub16(l.o.y, lo16(div32_or_zero(mul32(x.ey, depth), l.half)));
}

// The speed across the wall, toward the edge [BYTES seg12:0x44ae-0x4529].
std::int32_t speed_at_wall(const Crossing& x, const Loose& l) {
    const std::int32_t across = add32(mul32(l.o.vx, x.ex), mul32(l.o.vy, x.ey));
    const std::int32_t v = div32_or_zero(across, l.half);
    if (abs32(v) > 3) return v;
    return across > 0 ? kSlowestRebound : -kSlowestRebound;
}

// Three quarters of it turned round [BYTES seg12:0x45b3-0x4657]; an object never stays still at a wall.
void rebound(const Crossing& x, const Loose& l, std::int32_t speed) {
    ObjectRecord& o = l.o;
    const auto change = [&](std::int16_t e) { return lo16(div32(div32_or_zero(mul32(mul32(e, speed), 7), l.half), 4)); };
    o.vx = sub16(o.vx, change(x.ex));
    o.vy = sub16(o.vy, change(x.ey));
    if (o.vx == 0 && o.vy == 0) o.vx = 2;
}

// Whether ship i is the player's in a player's game: the walls neither destroy it nor send it back a flag [BYTES
// seg12:0x4534-0x4541 seg12:0x46f5-0x4702].
bool spared_by_walls(const WaveGlobals& g, int i) { return i == g.player && g.player_game != 0; }

// A computer ship's hit counted [BYTES seg12:0x4543-0x458c]: RaceState::hits holds the further hits with the flag of the
// last one, and more than kHitsToDestroy destroy the ship. So it goes at the tenth hit at one flag, at the ninth when
// `hit_flag` held that flag's number before the first, as it does for flag 0 in the first race of a session.
void count_hit(UpdateCtx& c, World& w, int i) {
    const std::int16_t flag = s8(ship_at(w, i).checkpoint);
    std::int16_t& hits = w.race.hits[ix(i)];
    if (flag == w.race.hit_flag[ix(i)]) {
        hits = add16(hits, 1);
        if (hits > kHitsToDestroy) c.host.collide_host().ship_destroyed(kPoolShips, i);
    } else {
        hits = 0;
    }
    w.race.hit_flag[ix(i)] = s8(ship_at(w, i).checkpoint);
}

// A tether's hold on the object broken: its holder uses the GRAPPLING HOOK again, which lets go [BYTES
// seg12:0x466d-0x4694]. A held object whose slot lies outside the three has no holder [DESIGN ADR 0016 decision 2].
void break_hold(UpdateCtx& c, const World& w, const ObjectRecord& o) {
    if (o.owner_pool == -1) return;
    if (o.held_slot < 0 || o.held_slot >= kLinkSlots) {
        base::guard_todo_site("an object at a race's wall is held by no slot of the link table", "seg12:0x467e");
        return;
    }
    const LinkSlot& hold = w.links[ix(o.held_slot)];
    if (hold.pool_b != -1) c.host.collide_host().tether_use(hold.pool_b, hold.rec_b, kWeaponHook);
}

// The ship out of control [BYTES seg12:0x46b2-0x46f1]. A ship off the screen gets no lock-out, so that it tumbles for
// one step only.
void tumble(UpdateCtx& c, World& w, const Loose& l) {
    ship_at(w, l.rec).tumbling = 1;
    l.o.angle = 1;
    if (l.o.on_screen == 0) return;
    const std::uint32_t until = c.flight.g.now + kWallTumbleMs;
    set_lockout(ship_at(w, l.rec), until);
    w.race.flicker_until = until;
}

// One of the two terms that compare the way to the goal with the wall, n·v / u, 32-bit.
std::int32_t over_wall(std::int32_t n, std::int32_t v, std::int32_t u) { return div32_or_zero(mul32(v, n), u); }

// Whether the wall lies between the ship and its goal [BYTES seg12:0x4707-0x4a73]: the way from kBehindWall units behind
// the ship's edge to the goal meets the wall's line at 2 to 49 percent of its length, and there 1 to 99 percent along
// the wall. The goal is the ship's next flag when its goal is a post; any other is read at the pool and the record the
// ship holds [DESIGN ADR 0016 decision 2].
bool goal_behind_wall(const World& w, const Wall& wall, const Crossing& x, const Loose& l) {
    const ShipRecord& S = ship_at(w, l.rec);
    const ObjectRecord& o = l.o;
    const ObjectRecord& G = S.goal_pool == kPoolGatePosts
                                ? obj(w, kPoolGatePosts, add16(s8(S.checkpoint), add16(w.gates, w.gates)))
                                : obj(w, S.goal_pool, S.goal_rec);
    const std::int32_t back_x = div32_or_zero(mul16(x.ex, kBehindWall), l.half);
    const std::int32_t back_y = div32_or_zero(mul16(x.ey, kBehindWall), l.half);
    const std::int32_t kx = sub32(add32(sub32(sub32(o.x, back_x), wall.ax), l.half), 50);
    const std::int32_t ky = sub32(add32(sub32(sub32(o.y, back_y), wall.ay), l.half), 50);
    const std::int32_t dx = sub32(add32(add16(sub16(G.x, o.x), 50), back_x), l.half);
    const std::int32_t dy = sub32(add32(add16(sub16(G.y, o.y), 50), back_y), l.half);
    const std::int32_t ux = wall.ux == 0 ? 1 : wall.ux, uy = wall.uy == 0 ? 1 : wall.uy;
    std::int32_t slant = sub32(over_wall(10, dy, uy), over_wall(10, dx, ux));
    if (slant == 0) slant = 1;
    const std::int32_t way = div32(sub32(over_wall(1000, kx, ux), over_wall(1000, ky, uy)), slant);
    const std::int32_t along = abs32(uy) >= abs32(ux)
                                   ? div32(add32(mul32(way, dy), mul32(ky, 100)), uy)
                                   : div32(add32(mul32(way, dx), mul32(kx, 100)), ux);
    return way > 1 && way < 50 && along > 0 && along < 100;
}

// A ship on the wrong side of the wall is sent back [BYTES seg12:0x4a75-0x4ac8]: to the flag before the one it flies to,
// its goal record left to its next step, or, on its way to a tank, to the flag, the tank given up.
void send_back(World& w, int i) {
    ShipRecord& S = ship_at(w, i);
    if (S.goal_pool == kPoolGatePosts) {
        S.checkpoint = s8(S.checkpoint) > 0 ? lo8(S.checkpoint - 1) : lo8(w.race.flags - 1);
    } else if (S.goal_pool == kPool4) {
        w.race.tank[ix(i)] = -1;
        S.goal_pool = kPoolGatePosts;
        S.goal_rec = add16(s8(S.checkpoint), add16(w.gates, w.gates));
    }
}

// An object that has gone over a wall [BYTES seg12:0x4419-0x4ac8].
void hit_wall(UpdateCtx& c, World& w, const Wall& wall, const Crossing& x, const Loose& l) {
    if (l.half == 0) {
        // The original divides by it; the object passes [DESIGN ADR 0016 decision 4].
        base::guard_todo_site("an object without an extent goes over a race's wall", "seg12:0x446d");
        return;
    }
    const WaveGlobals& g = c.flight.g;
    const bool ship = l.pool == kPoolShips;
    push_back(wall, x, l);
    const std::int32_t speed = speed_at_wall(x, l);
    if (ship && !spared_by_walls(g, l.rec)) count_hit(c, w, l.rec);
    if (!ship) {
        CollideCtx cx = frame_collide_ctx(c, w);
        call_on_damage(cx, l.pool, l.rec, kWallDamage);  // [BYTES seg12:0x4590-0x45b0]
    }
    rebound(x, l, speed);
    break_hold(c, w, l.o);
    c.host.sound(kSoundBounce, l.pool, l.rec, 1);  // [BYTES seg12:0x4697-0x46a1]
    if (!ship) return;
    tumble(c, w, l);
    if (!spared_by_walls(g, l.rec) && goal_behind_wall(w, wall, x, l)) send_back(w, l.rec);
}

// One object against one wall [BYTES seg12:0x4b1e-0x4d24 seg12:0x4acc-0x4b04]. The pass over the last wall stores its
// centre, hit or not. Before the first store of a wave no hit counts; the objects after it are tested in that pass
// already, with the words that their records held [BYTES seg12:0x43e5 seg9:0x5dba].
void test_object(UpdateCtx& c, World& w, const Wall& wall, int pool, int rec) {
    RaceState& race = w.race;
    const Loose l{pool, rec, w.pools.rec(pool, rec), half16(w.pools.rec(pool, rec).extent)};
    if (pool == kPoolShips && s8(ship_at(w, rec).checkpoint) != race.hit_flag[ix(rec)]) race.hits[ix(rec)] = 0;  // [BYTES seg12:0x4b92-0x4bad]
    if (reaches(l.o.x, l.half, wall.ax, wall.bx) && reaches(l.o.y, l.half, wall.ay, wall.by)) {
        const Crossing x = cross_wall(wall, l);
        if (x.over && race.centres_unset == 0) hit_wall(c, w, wall, x, l);
    }
    if (!wall.last) return;
    l.o.walled_x = add16(l.o.x, lo16(l.half));
    l.o.walled_y = add16(l.o.y, lo16(l.half));
    race.centres_unset = 0;
}

// Every wall against every loose object, the walls outermost [BYTES seg12:0x4238-0x4d76]. The in-use count is read at
// every step; a ship past the eight is none.
void collide_walls(UpdateCtx& c, World& w, const RaceCourse& course) {
    for (int i = 0; i < course.posts; ++i) {
        const int link = wall_link(w, i);
        if (link == i) continue;
        Wall wall = wall_between(post(w, i), post(w, link));
        wall.last = sub16(add16(sub16(w.race.flags, static_cast<std::int16_t>(i)), w.race.walls), 1) == 0;  // [BYTES seg12:0x4acc-0x4ad7]
        for (const int pool : kStoppedPools) {
            const int most = pool == kPoolShips && w.pools.records(pool) > kShipCount ? kShipCount : w.pools.records(pool);
            for (int rec = 0; rec < w.pools.in_use(pool) && rec < most; ++rec) {
                const ObjectRecord& o = w.pools.rec(pool, rec);
                if (o.state == 0 && o.fixed == 0) test_object(c, w, wall, pool, rec);
            }
        }
    }
}

}  // namespace

// seg12:0x3e98 [BYTES seg12:0x3ea8-0x4d8c]
void wall_pass(UpdateCtx& c, World& w) {
    if (c.flight.g.wave_kind != kRaceWave) return;
    MoverScope scope(c.host, c);
    return_race_tanks(c, w);
    const RaceCourse& course = race_course(w.race.course);
    erase_due_lines(c, w, course.posts);
    if (w.race.phase != kRaceRuns) return;  // [BYTES seg12:0x3f4c-0x3f53]
    draw_walls(c, w, course);
    collide_walls(c, w, course);
}

namespace {

// Whether a line of kFinishLineWidth pixels at x from y0 to y1 shows, by the test the original makes before each of its
// two draws: strict on all four sides, and with the line's left edge only [BYTES seg12:0x4e38-0x4e7a
// seg12:0x4ecc-0x4efb].
bool line_shows(const FinishLineDrawn& l, std::int16_t w, std::int16_t h) {
    return l.x < w && l.x > 0 && min16(l.y0, l.y1) < h && max16(l.y0, l.y1) > 0;
}

void fill_line(Blitter* out, const FinishLineDrawn& l, std::uint32_t rop) {
    if (out) out->pat_blt(kDcWindow, l.x, l.y0, kFinishLineWidth, sub16(l.y1, l.y0), rop);
}

}  // namespace

// seg12:0x4d8e [BYTES seg12:0x4d9d-0x4f44]
void draw_finish_line(UpdateCtx& c, World& w) {
    FinishLineDrawn& drawn = w.race.finish_line;
    const std::uint8_t phase = w.race.phase;
    if (phase == kRaceOver && drawn.drawn == 0) return;
    if (phase == kRaceNotShown) return;
    const WaveGlobals& g = c.flight.g;
    const ObjectRecord& P = obj(w, g.ship_pool, g.player);
    const ObjectRecord& gate = obj(w, kPoolGateCentres, 1);
    const RaceCourse& course = race_course(w.race.course);
    const int size = g.size & 15;
    const auto y_of = [&](std::int16_t y) { return add16(shl16(sar16(add16(sub16(y, P.y), 50), 4), size), P.scr_y); };
    FinishLineDrawn now;
    now.drawn = 1;
    now.x = add16(add16(shl16(sar16(sub16(gate.x, P.x), 4), size), P.scr_x), shl16(kFinishLineAt, size));
    now.y0 = y_of(course.line_top);
    now.y1 = y_of(course.line_bottom);
    Blitter* out = c.host.blitter();
    if (line_shows(drawn, c.view.play_w, c.view.play_h)) fill_line(out, drawn, kBlackness);
    if (phase != kRaceRuns) {  // the race is over: the line stays away [BYTES seg12:0x4e9b-0x4ea8]
        drawn.drawn = 0;
        return;
    }
    drawn = now;
    if (!line_shows(now, c.view.play_w, c.view.play_h)) return;
    fill_line(out, now, kWhiteness);
    // The player's sprite is drawn again where the line may cut it, by its x alone [BYTES seg12:0x4f17-0x4f3e].
    if (add16(P.size, P.scr_x) > now.x && P.scr_x < add16(now.x, 2)) c.f.player_redraw = 1;
}

namespace {

// A shot's velocity per sub-step and its way to one wall, 32-bit as in seg11:0x5626.
struct ShotWay {
    std::int32_t vx = 1, vy = 1;
};

// A wall as the shot sees it: its own end from the shot, the vector to its other end, and its length.
struct WallAhead {
    std::int32_t ax = 0, ay = 0, ux = 0, uy = 0, length = 1;
};

// [BYTES seg11:0x5781-0x57fc]. The 56 units to the posts' middles are added to the difference of the two ends too, so
// that the wall the shots bounce off ends 56 units right of and below the one on the screen: a slip of the original, kept.
WallAhead wall_ahead(const ObjectRecord& A, const ObjectRecord& B, std::int16_t shot_x, std::int16_t shot_y) {
    WallAhead wall;
    wall.ax = add16(sub16(A.x, shot_x), kPostMiddle);
    wall.ay = add16(sub16(A.y, shot_y), kPostMiddle);
    wall.ux = add16(sub16(B.x, A.x), kPostMiddle);
    wall.uy = add16(sub16(B.y, A.y), kPostMiddle);
    wall.length = magnitude(wall.ux, wall.uy);
    return wall;
}

// The sub-step at which the shot meets the wall, or a negative number for never: where along the wall first, in steps
// of 20 units, then from the larger part of the velocity when [BYTES seg11:0x57ff-0x58f8 seg11:0x56a1-0x56c5].
std::int32_t meets_wall_at(const WallAhead& wall, const ShotWay& v) {
    std::int32_t det = sub32(mul32(wall.ux, v.vy), mul32(wall.uy, v.vx));
    if (det == 0) det = 1;
    const std::int32_t num = sub32(mul32(v.vx, wall.ay), mul32(v.vy, wall.ax));
    const std::int32_t along = mul32(div32(mul32(div32(num, 20), wall.length), det), 20);
    if (along < 0 || along > wall.length) return -1;
    if (abs32(v.vy) >= abs32(v.vx)) return div32_or_zero(add32(div32_or_zero(mul32(along, wall.uy), wall.length), wall.ay), v.vy);
    return div32_or_zero(add32(div32_or_zero(mul32(along, wall.ux), wall.length), wall.ax), v.vx);
}

}  // namespace

// seg11:0x5626 [BYTES seg11:0x5635-0x591c]
void aim_ricochet(ShotCtx& c, int j) {
    const World& w = c.x.w;
    if (c.x.g.wave_kind != kRaceWave || w.race.phase != kRaceRuns) return;
    ShotState& s = c.s;
    ShotWay v{s.word(j, shot::kVx), s.word(j, shot::kVy)};
    if (v.vx == 0) v.vx = 1;
    if (v.vy == 0) v.vy = 1;
    const RaceCourse& course = race_course(w.race.course);
    std::int32_t soonest = kFarthestBounce;
    for (int i = 0; i < course.posts; ++i) {
        if (!course.has_wall(i)) continue;  // by the table's links, where the walls' pass reads the records'
        const WallAhead wall =
            wall_ahead(post(w, i), post(w, course.entry(i).link), s.word(j, shot::kWorldX), s.word(j, shot::kWorldY));
        const std::int32_t at = meets_wall_at(wall, v);
        if (at < 0 || at >= soonest) continue;
        soonest = at;
        // The velocity mirrored at the wall [BYTES seg11:0x56e1-0x575b].
        const std::int32_t across = div32_or_zero(sub32(mul32(wall.uy, v.vx), mul32(wall.ux, v.vy)), wall.length);
        const auto twice = [&](std::int32_t u) { return lo16(div32_or_zero(mul32(mul32(across, u), 2), wall.length)); };
        s.word(j, shot::kRicoVx) = sub16(lo16(v.vx), twice(wall.uy));
        s.word(j, shot::kRicoVy) = add16(lo16(v.vy), twice(wall.ux));
    }
    if (soonest != kFarthestBounce) s.set_dword(j, shot::kRicoAt, add32u(s.substep, soonest));  // [BYTES seg11:0x58fb-0x591c]
}

}  // namespace is::world
