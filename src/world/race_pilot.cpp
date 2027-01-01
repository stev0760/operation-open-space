// The computer pilot of a race (race_pilot.h): seg4:0x144c in the original's order. Its rand() draws are, in order, the
// flag test's % 5, the OverThruster's % 110 and the next tank's % 27.
#include "world/race_pilot.h"

#include "base/arith16.h"
#include "base/index.h"
#include "world/collide.h"
#include "world/flight.h"
#include "world/hazard_blocks.h"
#include "world/pilot.h"
#include "world/race.h"
#include "world/record_checks.h"
#include "world/tank.h"
#include "world/update.h"
#include "world/world.h"

namespace is::world {

namespace {

// The goal's words +0x38 and +0x3c (pilot.h kGoalAct, kGoalApp) as a race uses them.
constexpr std::int16_t kFlyTo = 2;      // both: go for the goal
constexpr std::int16_t kDrift = 5;      // +0x38: the steer lets the ship drift [BYTES seg4:0x10c8]
constexpr std::int16_t kHardLeft = 3;   // +0x3c: round a flag where the course turns left
constexpr std::int16_t kHardRight = 4;  // +0x3c: and where it turns right

constexpr std::int16_t kNoTank = -1;  // RaceState::tank

// 128·n / d, the product in the low 32 bits. d is the product of two lengths (flight.h magnitude), neither of them 0.
std::int32_t in_128ths(std::int32_t n, std::int32_t d) { return div32(shl32(n, 7), d); }

std::int32_t dot(Point16 a, Point16 b) { return add32(std::int32_t{a.x} * b.x, std::int32_t{a.y} * b.y); }

// Pool-8 record of flag f: the flags follow the gates' posts.
int flag_record(const World& w, int f) { return add16(lo16(f), add16(w.gates, w.gates)); }

std::int16_t& tank_of_ship(World& w, int i) { return w.race.tank[ix(i)]; }
std::int16_t handicap_of(const World& w, int i) { return w.race.handicap[ix(i)]; }

// The ship's fuel in percent of its tank; a Ship Factory design without a tank has none of it, where the original stops
// with a division error [DESIGN ADR 0016 decision 4] [BYTES seg4:0x1c9a seg4:0x221f seg4:0x23d1].
std::int32_t percent_of_tank(const World& w, int i) { return fuel_percent(w, i).value_or(0); }

// After the race [BYTES seg4:0x1460-0x14f7]: the winner of a race for icons has one as its goal and goes from each that
// is gone to the first still in play; with none left, and for every other ship, the goal is the gate.
void keep_goal_off_course(World& w, ShipRecord& S) {
    if (S.goal_pool == kPoolIcons) {
        if (obj(w, kPoolIcons, S.goal_rec).state != 0) {
            for (int k = 0; k < w.pools.in_use(kPoolIcons); ++k)  // DGROUP:0x9406
                if (obj(w, kPoolIcons, k).state == 0) {
                    S.goal_rec = static_cast<std::int16_t>(k);
                    break;
                }
            if (obj(w, kPoolIcons, S.goal_rec).state != 0) {
                S.goal_pool = kPoolGateCentres;
                S.goal_rec = 0;
            }
        }
    } else {
        S.goal_pool = kPoolGateCentres;
        S.goal_rec = 0;
    }
    S.goal_act = kFlyTo;
    S.goal_app = kFlyTo;
}

// The screen points a call reckons with [BYTES seg4:0x150e-0x1628].
struct CoursePoints {
    Point16 ship;      // [bp-6], [bp-4]: the ship's centre
    Point16 target;    // [bp-0xe], [bp-0xc]: its tank, or else its flag
    Point16 next;      // [bp-0x16], [bp-0x14]: the flag after its flag
    Point16 previous;  // [bp-0x1a], [bp-0x18]: the flag before it
};

CoursePoints course_points(UpdateCtx& c, World& w, int i) {
    const ToScreen on_screen = frame_to_screen(c);
    const auto place = [&](int pool, int rec) {
        const ObjectRecord& o = obj(w, pool, rec);
        return on_screen(o.x, o.y);
    };
    const int f = s8(w.ship(i).checkpoint);
    const std::int16_t last = sub16(w.race.flags, 1);
    CoursePoints at;
    const ObjectRecord& own = obj(w, kPoolShips, i);
    at.ship = on_screen(own.x, own.y);
    at.ship.x = add16(at.ship.x, half16(own.size));
    at.ship.y = add16(at.ship.y, half16(own.size));
    at.target = tank_of_ship(w, i) != kNoTank ? place(kPool4, tank_of_ship(w, i)) : place(kPoolGatePosts, flag_record(w, f));
    // 112 world units to the right and down, which is a flag's width: the ship flies by the flag's far corner, and a tank
    // gets the same [BYTES seg4:0x1590-0x159c].
    const std::int16_t width = shl16(7, shift_count(c.flight.g.size));
    at.target.x = add16(at.target.x, width);
    at.target.y = add16(at.target.y, width);
    at.next = place(kPoolGatePosts, flag_record(w, f < last ? f + 1 : 0));
    at.previous = place(kPoolGatePosts, flag_record(w, f > 0 ? f - 1 : last));
    return at;
}

// The approach +0x3c and the heading's bias, byte +0x149, which the steer adds or takes away by the flag's turn
// [BYTES seg4:0x174b-0x1bdc seg13:0xe54-0xeaa]. Before the gun the bias is 0.
void line_up_on_flag(World& w, int i, const RunUp& r) {
    ShipRecord& S = w.ship(i);
    const std::int16_t h = handicap_of(w, i);
    const bool left_turn = obj(w, kPoolGatePosts, flag_record(w, s8(S.checkpoint))).course_turn != 0;
    std::int16_t bias = 0;  // [bp-0x3e]
    if (w.race.started != 0) {
        bias = flag_bias(r, left_turn, h);
        if (bias == kBiasBrake) {  // five sixths of the velocity, at once [BYTES seg4:0x18ae-0x18d1]
            ObjectRecord& own = obj(w, kPoolShips, i);
            own.vx = idiv16(mul16(own.vx, 5), 6);
            own.vy = idiv16(mul16(own.vy, 5), 6);
        }
    }
    const bool hard = turns_hard(r, h) && tank_of_ship(w, i) == kNoTank;
    S.goal_app = hard ? (left_turn ? kHardLeft : kHardRight) : kFlyTo;
    set_ship_b(S, pw::kCheckpointBias, hard ? std::uint8_t{0} : lo8(bias));
}

// A ship with a tank chosen measures again, now to its flag, and gives up a tank that is gone, or that it has passed with
// more than a fifth of its fuel left [BYTES seg4:0x1be2-0x1caa]. `ahead` and `side` stay those towards the tank. This
// point of the flag is its place and not its far corner; when the tank is given up, the flag test of the same call works
// with it, as in the original.
void reconsider_tank(UpdateCtx& c, World& w, int i, CoursePoints& at, RunUp& r) {
    std::int16_t& tank = tank_of_ship(w, i);
    if (tank == kNoTank) return;
    const ObjectRecord& flag = obj(w, kPoolGatePosts, flag_record(w, s8(w.ship(i).checkpoint)));
    at.target = frame_to_screen(c)(flag.x, flag.y);
    r.off = course_leg(at.target, at.ship, c.flight.g.size);
    r.distance = magnitude(r.off.x, r.off.y);
    w.race.flag_distance[ix(i)] = lo16(r.distance);
    if (obj(w, kPool4, tank).state != 0) tank = kNoTank;
    if (r.ahead < 0 && percent_of_tank(w, i) > 20) tank = kNoTank;
}

// The goal, and the drift to a flag close ahead [BYTES seg4:0x1cb0-0x1d4f].
void set_course_goal(World& w, int i, const RunUp& r) {
    ShipRecord& S = w.ship(i);
    const std::int16_t tank = tank_of_ship(w, i);
    S.goal_pool = tank != kNoTank ? kPool4 : kPoolGatePosts;
    S.goal_rec = tank != kNoTank ? tank : lo16(flag_record(w, s8(S.checkpoint)));
    S.goal_act = kFlyTo;
    if (drifts_to_flag(r, handicap_of(w, i)) && S.goal_app == kFlyTo && tank == kNoTank) S.goal_act = kDrift;
}

// Whether the ship passes its flag in this call. Away from it the test runs in one call of five, by a draw that a ship on
// its way to a tank makes too [BYTES seg4:0x1d55-0x1f21].
bool passes_flag(UpdateCtx& c, World& w, int i, const CoursePoints& at, const RunUp& r) {
    if (r.distance >= kFlagNear && imod16(static_cast<std::int16_t>(c.flight.rng.rand()), 5) != 0) return false;
    if (tank_of_ship(w, i) != kNoTank) return false;
    const std::int16_t size = c.flight.g.size;
    return rounds_flag(r, course_leg(at.target, at.previous, size), course_leg(at.target, at.next, size), handicap_of(w, i));
}

// The OverThruster out of the flag just passed, when the next is far and the fuel allows it [BYTES seg4:0x21ab-0x23a6].
// The ship's handicap is the one this flag has given it.
void burst_from_flag(UpdateCtx& c, World& w, int i, const CoursePoints& at, const RunUp& r) {
    const ShipRecord& S = w.ship(i);
    const std::int16_t h = handicap_of(w, i), size = c.flight.g.size;
    const Point16 to_ship = course_leg(at.next, at.ship, size);
    if (magnitude(to_ship.x, to_ship.y) <= add16(mul16(h, 40), 700)) return;
    const std::int32_t percent = percent_of_tank(w, i);
    if (lo16(percent) <= imod16(static_cast<std::int16_t>(c.flight.rng.rand()), 110)) return;
    const ObjectRecord& own = obj(w, kPoolShips, i);
    const bool clear = clear_of_flag(course_leg(at.ship, at.target, size), own.frame, own.vx, own.vy, r.speed, h);
    if (own.race_status == kRacing && S.fuel > 200 && clear) thrust_step(c.flight, 2, i);  // seg11:0x5ab6(i, 2)
}

// The ship's next tank: with little fuel, the last of the course's tanks in play that is linked with the flag it now
// flies to [BYTES seg4:0x23ab-0x244c].
void choose_tank(UpdateCtx& c, World& w, int i) {
    const ShipRecord& S = w.ship(i);
    std::int16_t& tank = tank_of_ship(w, i);
    tank = kNoTank;
    const std::int32_t percent = percent_of_tank(w, i);
    const std::int16_t least = add16(imod16(static_cast<std::int16_t>(c.flight.rng.rand()), 27), 20);
    if (percent >= least) return;
    const RaceCourse& course = race_course(w.race.course);
    for (int t = 0; t < course.tanks; ++t)
        if (obj(w, kPool4, t).state == 0 && course.entry(course.first_tank() + t).link == s8(S.checkpoint)) tank = lo16(t);
}

}  // namespace

// ---- the reckoning

Point16 course_leg(Point16 from, Point16 to, std::int16_t size) {
    const int s = shift_count(size);
    return Point16{sar16(shl16(sub16(to.x, from.x), 1), s), sar16(shl16(sub16(to.y, from.y), 1), s)};
}

RunUp run_up(Point16 ship, Point16 target, std::int16_t vx, std::int16_t vy, std::int16_t size) {
    RunUp r;
    r.off = course_leg(target, ship, size);
    r.distance = magnitude(r.off.x, r.off.y);
    r.speed = magnitude(vx, vy);
    const std::int32_t both = mul32(r.speed, r.distance);
    r.ahead = neg32(in_128ths(dot(Point16{vx, vy}, r.off), both));
    r.side = in_128ths(sub32(std::int32_t{vy} * r.off.x, std::int32_t{vx} * r.off.y), both);
    return r;
}

std::int16_t flag_bias(const RunUp& r, bool left_turn, std::int16_t h) {
    // The flag's place beside the ship's course, positive on the side to which the course turns there.
    const std::int32_t z = left_turn ? neg32(r.side) : r.side;
    if (z < 0) {  // the wrong side [BYTES seg4:0x17b8-0x18a9]
        if (neg32(z) > r.distance / 7 - 5 && r.distance < 400) return kBiasBrake;
        return z < -35 ? 3 : 2;
    }
    const std::int16_t h6 = mul16(h, 6);
    std::int16_t bias = 0;  // [BYTES seg4:0x18d8-0x1b19]
    if (1000 / r.distance + h6 + 14 > z && r.distance < 800)
        bias = 2;
    else if (add16(h6, 40) > z && r.distance < 1000)
        bias = 1;
    if (r.distance > 70) {
        if (add16(h6, 52) < z) bias = -1;
        if (add16(h6, 65) < z) bias = -2;
    }
    return bias;
}

bool turns_hard(const RunUp& r, std::int16_t h) {
    return r.distance / 4 - mul16(h, 7) + 80 < r.ahead && 140 - r.speed / 2 > r.distance;
}

bool drifts_to_flag(const RunUp& r, std::int16_t h) {
    return r.speed / 3 - mul16(h, 5) + 37 < r.ahead && add16(mul16(h, 15), 130) > r.distance;
}

bool rounds_flag(const RunUp& r, Point16 behind, Point16 beyond, std::int16_t h) {
    const std::int32_t from_behind = in_128ths(dot(behind, r.off), mul32(r.distance, magnitude(behind.x, behind.y)));
    if (from_behind >= sub16(h, 2)) return false;
    // The original also works out the sine towards `beyond` and keeps it at DGROUP:0x1cca + 4i, which nothing reads
    // [BYTES seg4:0x1ea6-0x1ef3 seg4:0x244e-0x245e].
    const std::int32_t from_beyond = in_128ths(dot(beyond, r.off), mul32(r.distance, magnitude(beyond.x, beyond.y)));
    return from_beyond > r.speed / -24 + from_behind - 2;
}

bool clear_of_flag(Point16 back, std::int16_t heading, std::int16_t vx, std::int16_t vy, std::int32_t speed, std::int16_t h) {
    const std::int32_t e = magnitude(back.x, back.y);
    const Point16 nose{wrapped_heading_dx(heading), wrapped_heading_dy(heading)};
    const std::int32_t pointing = div32(mul32(dot(back, nose), 10), 8 * e / 5);  // 100: the nose on the flag
    const std::int32_t way = mul32(e, speed) / 10;
    if (way == 0) {  // a ship at rest on top of its flag, where the original stops with a division error
        static LogOnce once;
        guard_todo(once, "a ship at rest at the flag it passes: its course reads 0", "seg4:0x2354");
    }
    const std::int32_t running = div32_or_zero(mul32(dot(back, Point16{vx, vy}), 10), way);  // [DESIGN ADR 0016 decision 4]
    return pointing < mul16(sub16(8, h), 7) && running < sub16(38, mul16(h, 5));
}

// ---- seg4:0x144c

void race_pilot(UpdateCtx& c, World& w, int i, bool full) {
    if (!ship_ok(i)) return;  // [DESIGN] both callers pass 0 ... DGROUP:0x9316
    ShipRecord& S = w.ship(i);
    if (S.checkpoint == kCheckpointOffCourse) return keep_goal_off_course(w, S);
    if (s8(S.checkpoint) < 0) {  // the ship set-up's kCheckpointUnset [BYTES seg4:0x14fe-0x1508]
        S.checkpoint = 0;
        S.laps = 0;
    }
    CoursePoints at = course_points(c, w, i);
    const ObjectRecord& own = obj(w, kPoolShips, i);
    RunUp r = run_up(at.ship, at.target, own.vx, own.vy, c.flight.g.size);
    w.race.flag_distance[ix(i)] = lo16(r.distance);
    if (full) {
        line_up_on_flag(w, i, r);
        reconsider_tank(c, w, i, at, r);
        set_course_goal(w, i, r);
    }
    if (passes_flag(c, w, i, at, r)) {
        pass_flag(c, w, i);
        burst_from_flag(c, w, i, at, r);
        choose_tank(c, w, i);
    }
    cross_line(c, w, i);
}

}  // namespace is::world
