#include "debug/race_wave.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>

#include "base/index.h"
#include "debug/keys.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "shell/game_state.h"
#include "world/record_checks.h"
#include "world/world.h"

namespace is::debug {

namespace {

using world::RaceCourse;
using world::World;

constexpr std::uint32_t kPauseMs = 300;  // while the ship does not obey
constexpr std::uint32_t kEscapeMs = 2000;  // for the race to end after an Esc
constexpr int kMostEscapes = 3;

// How long each part may take.
constexpr int kToTheGunS = 120;
constexpr int kLapS = 130, kRaceS = 60;             // of a race at half the normal speed, and so much more
constexpr std::uint32_t kNextFlagMs = 90'000;
constexpr std::uint32_t kToGateMs = 60'000;
constexpr int kWaitS = 40;                          // for the others, behind its own finish,
constexpr int kOthersS = 140;                       // and for the race to end, whatever the ship does for it

constexpr int kEarliestStepS = 5;
constexpr int kLineUpS = 15, kFastLapS = 18;  // what comes before the gun, and a good lap
constexpr std::uint32_t kAsideMs = 12'000, kAsideSpreadMs = 25'000;

// The flight, in units of the world.
constexpr int kBeside = 900;      // from a flag to the point beside it: a corridor is some 3000 wide
constexpr int kAtFlag = 700;      // so near to that point the ship turns to the next leg,
constexpr int kBeyond = 1000;     // to a point so far along it
constexpr int kPastPost = 800;
constexpr std::array<Delta, 8> kAroundPost = {{{kPastPost, 0}, {-kPastPost, 0}, {0, kPastPost}, {0, -kPastPost}, {kPastPost, kPastPost}, {kPastPost, -kPastPost}, {-kPastPost, kPastPost}, {-kPastPost, -kPastPost}}};
constexpr int kLongDetour = 100'000;  // more than any way in the world
constexpr int kLeftOfLine = 1500, kRightOfLine = 3000;  // of the line's x, to fly to
constexpr int kLineMissed = 1800;            // here the ship is past the line (races.md "The finish line")
constexpr std::uint32_t kHeldUpMs = 25'000, kBackMs = 4000;
constexpr int kTankReach = 9000;                            // a tank so near is worth the way off the course,
constexpr std::uint32_t kTankMs = 15'000, kNoTankMs = 40'000;  // for so long; then the ship flies on for a while

// The direction of `d` with the length `to`.
Delta scaled(const Delta& d, int to) {
    std::int64_t far = std::int64_t{d.x} * d.x + std::int64_t{d.y} * d.y, root = far;
    while (root > 0 && root * root > far) root = (root + far / root) / 2;  // Newton's root, whole numbers alone
    if (root == 0) return {};
    return {static_cast<int>(std::int64_t{d.x} * to / root), static_cast<int>(std::int64_t{d.y} * to / root)};
}
Delta between(const world::CourseEntry& from, const world::CourseEntry& to) { return {to.x - from.x, to.y - from.y}; }

// The program's own tracks; a race in a directory, which has icons, keeps its Esc for the exit box [BYTES seg11:0x6b72].
bool on_test_track(const World& w) { return w.handover.directory.size() < 2 || w.handover.directory[1] != ':'; }
bool runs(const World& w) { return w.race.started != 0 && w.race.phase == world::kRaceRuns; }

// The direction from flag `f` to the next one, 1000 long.
Delta next_leg(const RaceCourse& course, int f) {
    return scaled(between(course.entry(f), course.entry(f + 1 == course.flags ? 0 : f + 1)), 1000);
}

// Which side of the line through `a` and `b` the point `p` is on: below 0, on it or above 0.
std::int64_t side(const Point& a, const Point& b, const Point& p) {
    return std::int64_t{b.x - a.x} * (p.y - a.y) - std::int64_t{b.y - a.y} * (p.x - a.x);
}
bool cross(const Point& a, const Point& b, const Point& p, const Point& q) {
    return (side(a, b, p) > 0) != (side(a, b, q) > 0) && (side(p, q, a) > 0) != (side(p, q, b) > 0);
}
bool wall_between(const RaceCourse& course, const Point& from, const Point& to) {
    for (int i = 0; i < course.posts; ++i) {
        const world::CourseEntry &post = course.entry(i), &end = course.entry(post.link);
        if (course.has_wall(i) && cross(from, to, {post.x, post.y}, {end.x, end.y})) return true;
    }
    return false;
}

}  // namespace

Point beside_flag(const RaceCourse& course, int f) {
    if (f < 0 || f >= course.flags) return {};
    const world::CourseEntry& flag = course.entry(f);
    const Delta in = next_leg(course, f == 0 ? course.flags - 1 : f - 1), out = next_leg(course, f);
    // The flag stands on the side to which the course turns, and y grows downward.
    const Delta along{in.x + out.x, in.y + out.y};
    const bool left_turn = course.turns[ix(f)] != 0;
    const Delta beside = scaled(left_turn ? Delta{-along.y, along.x} : Delta{along.y, -along.x}, kBeside);
    return {flag.x + beside.x, flag.y + beside.y};
}

Point round_the_walls(const RaceCourse& course, const Point& from, const Point& to) {
    if (!wall_between(course, from, to)) return to;
    Point best = to;
    int least = std::numeric_limits<int>::max();
    for (int i = 0; i < course.posts; ++i) {
        for (const Delta& step : kAroundPost) {
            const Point past{course.entry(i).x + step.x, course.entry(i).y + step.y};
            if (wall_between(course, from, past)) continue;
            const int detour = wall_between(course, past, to) ? kLongDetour : 0;  // and another post behind it
            const int far = length({past.x - from.x, past.y - from.y}) + length({to.x - past.x, to.y - past.y}) + detour;
            if (far >= least) continue;
            least = far;
            best = past;
        }
    }
    return best;
}

std::string RaceWave::words_of(After after) {
    switch (after) {
    case After::kWait: return "a wait";
    case After::kAgain: return "the line again";
    case After::kEscape: return "Esc";
    case After::kExitBox: return "the exit box";
    }
    return "";
}

void RaceWave::begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) {
    constexpr std::array<Plan, 12> kPlans = {Plan::kFinish, Plan::kFinish, Plan::kFinish, Plan::kFinish, Plan::kFinish, Plan::kFinish, Plan::kFinish, Plan::kFinish, Plan::kFinish, Plan::kEscape, Plan::kEscape, Plan::kDies};
    constexpr std::array<After, 4> kAfters = {After::kWait, After::kAgain, After::kEscape, After::kExitBox};
    *this = RaceWave();
    plan_ = kPlans[random.below(static_cast<std::uint32_t>(kPlans.size()))];
    after_ = kAfters[random.below(static_cast<std::uint32_t>(kAfters.size()))];
    const int laps = view.world != nullptr ? std::max<int>(view.world->race.laps, 0) : 0;
    step_s_ = kEarliestStepS + static_cast<int>(random.below(static_cast<std::uint32_t>(kLineUpS + kFastLapS * laps)));
    if (last) after_ = After::kExitBox;
    progress_at_ = view.tick;
    weapons_.begin(view.tick);
    asides_.begin(view.tick);
    aside_after_ = view.tick + kAsideMs;
    std::string text = "race: wave " + std::to_string(view.wave);
    if (view.world != nullptr) {
        const World& w = *view.world;
        text += ": course " + std::to_string(w.race.course) + ", " + std::to_string(w.race.laps) + " laps, " +
                std::to_string(w.last_ship + 1) + " ships";
    }
    const std::string step = " after " + std::to_string(step_s_) + " s";
    switch (plan_) {
    case Plan::kFinish: text += ", to the finish, then " + words_of(after_); break;
    case Plan::kEscape: text += ", Esc" + step; break;
    case Plan::kDies: text += ", self-destruction" + step; break;
    }
    hand.note(text + (last ? ", the last of the game" : ""));
}

void RaceWave::resume(const StateView& view) {
    progress_at_ = view.tick;
    if (out_until_) out_until_ = view.tick + kToGateMs;
    if (handed_over_) way_out_.resume(view);
}

void RaceWave::ended(const StateView& view, DriverHand& hand) {
    const World* const w = view.world;
    std::string text = "race: over: course " + std::to_string(w != nullptr ? w->race.course : 0) + ": ";
    if (finished_s_) text += "finished, place " + std::to_string(place_) + " after " + std::to_string(*finished_s_ - gun_s_.value_or(0)) + " s";
    else if (!stopped_.empty()) text += "not finished in its time";
    else if (view.state == shell::kDebriefing) text += "left by the gate";
    else if (view.state == shell::kGameOver || view.state == shell::kHighScores) text += "died";
    else text += "left by the exit box";
    hand.note(text + (stopped_.empty() ? "" : ", " + stopped_));
}

// ---- how far it has come

void RaceWave::look(const StateView& view) {
    const World& w = *view.world;
    const world::ObjectRecord* const own = own_object(w);
    if (own == nullptr || !world::ship_ok(w.player)) return;
    const world::ShipRecord& ship = w.ships[ix(w.player)];
    if (w.race.started != 0 && !gun_s_) {
        gun_s_ = view.seconds;
        progress_at_ = view.tick;
    }
    if (ship.laps != laps_ || ship.checkpoint != flag_) {
        laps_ = ship.laps;
        flag_ = ship.checkpoint;
        progress_at_ = view.tick;
        back_until_.reset();
    }
    if (own->race_status == world::kFinished && !finished_s_) {
        finished_s_ = view.seconds;
        place_ = w.race.place;
    }
}

std::optional<std::string> RaceWave::too_long(const StateView& view) const {
    const World& w = *view.world;
    if (!gun_s_) {
        if (view.seconds < kToTheGunS) return std::nullopt;
        return "no gun in " + std::to_string(kToTheGunS) + " s";
    }
    if (out_until_) {
        if (!shell::tick_reached(view.tick, *out_until_)) return std::nullopt;
        return "no way through the gate in " + std::to_string(kToGateMs / 1000) + " s";
    }
    if (!runs(w)) return std::nullopt;
    if (finished_s_) {
        if (view.seconds - *finished_s_ < kOthersS) return std::nullopt;
        return "the race goes on " + std::to_string(kOthersS) + " s after the finish";
    }
    if (shell::tick_reached(view.tick, progress_at_ + kNextFlagMs))
        return "flag " + std::to_string(flag_) + " of lap " + std::to_string(std::abs(laps_)) + " not passed in " +
               std::to_string(kNextFlagMs / 1000) + " s";
    if (view.seconds - *gun_s_ >= kRaceS + kLapS * std::max<int>(w.race.laps, 1)) return "lap " + std::to_string(std::abs(laps_)) + " too late";
    return std::nullopt;
}

// ---- a decision

std::optional<std::uint32_t> RaceWave::act(const StateView& view, DriverHand& hand, DriverRandom& random) {
    if (handed_over_) return way_out_.act(view, hand, random);
    if (view.world == nullptr || view.seconds < kQuietSeconds) return kPauseMs;
    look(view);
    if (leaving_) return leave(view, *leaving_, hand, random);
    if (const std::optional<std::string> why = too_long(view)) {
        stopped_ = *why;
        hand.note("race: stopped: " + stopped_);
        return leave(view, StrategyWave::Way::kDropGame, hand, random);
    }
    if (!own_ship(*view.world, view.tick).obeys) {
        helm_.let_go(hand);
        return kPauseMs;
    }
    if (const auto wait = next_step(view, hand, random)) return wait;
    if (!out_until_ && shell::tick_reached(view.tick, aside_after_)) {
        aside_after_ = view.tick + kAsideMs + random.below(kAsideSpreadMs);
        helm_.let_go(hand);
        return asides_.act(view, hand, random);
    }
    fly(view, hand, random);
    return kGlanceMs;
}

std::optional<std::uint32_t> RaceWave::next_step(const StateView& view, DriverHand& hand, DriverRandom& random) {
    const World& w = *view.world;
    if (out_until_) return std::nullopt;
    if (gun_s_ && w.race.phase == world::kRaceOver) {
        if (after_ == After::kExitBox) return leave(view, StrategyWave::Way::kDropGame, hand, random);
        hand.note("race: to the gate");
        out_until_ = view.tick + kToGateMs;
        return std::nullopt;
    }
    if (finished_s_) {
        if (after_ == After::kExitBox) return leave(view, StrategyWave::Way::kDropGame, hand, random);
        return after_ == After::kEscape ? end_race(w, hand) : std::nullopt;
    }
    if (plan_ == Plan::kFinish || view.seconds < step_s_) return std::nullopt;
    if (plan_ == Plan::kDies) return leave(view, StrategyWave::Way::kSelfDestruct, hand, random);
    if (!gun_s_ || !on_test_track(w)) return leave(view, StrategyWave::Way::kDropGame, hand, random);
    return end_race(w, hand);
}

std::optional<std::uint32_t> RaceWave::end_race(const World& w, DriverHand& hand) {
    if (!runs(w) || !on_test_track(w) || escapes_ == kMostEscapes) return std::nullopt;
    ++escapes_;
    hand.note("race: Esc");
    hand.tap(static_cast<std::uint16_t>(shell::kVkEscape));
    return kEscapeMs;
}

std::optional<std::uint32_t> RaceWave::leave(const StateView& view, StrategyWave::Way first, DriverHand& hand,
                                             DriverRandom& random) {
    helm_.let_go(hand);
    leaving_ = first;
    if (first == StrategyWave::Way::kDropGame)
        if (const auto wait = end_race(*view.world, hand)) return wait;
    handed_over_ = true;
    way_out_.leave_by(view, first);
    return way_out_.act(view, hand, random);
}

// ---- the flight

Point RaceWave::line_point(const World& w, const RaceCourse& course, const Point& own) {
    const int line = world::rec_ok(w.pools, world::kPoolGateCentres, 1) ? w.pools.rec(world::kPoolGateCentres, 1).x : 0;
    const int middle = (course.line_top + course.line_bottom) / 2;
    if (own.x > line + kLineMissed) past_line_ = true;
    if (own.x < line) past_line_ = false;
    return {past_line_ ? line - kLeftOfLine : line + kRightOfLine, middle};
}

std::optional<Point> RaceWave::goal(const StateView& view, const Point& own) {
    const World& w = *view.world;
    const RaceCourse& course = world::race_course(w.race.course);
    if (out_until_) {
        const std::optional<int> gate = nearest_gate(w);
        if (!gate) return std::nullopt;
        const world::ObjectRecord& middle = w.pools.rec(world::kPoolGateCentres, *gate);
        return Point{middle.x, middle.y};
    }
    // Behind its finish a crossing counts again after a while, by a word of laps below 0 (races.md "The finish line").
    if (finished_s_ && (laps_ >= 0 || (after_ != After::kAgain && view.seconds - *finished_s_ < kWaitS))) return std::nullopt;
    if (const std::optional<Point> tank = tank_point(view, own)) return tank;
    if (laps_ < 0) return line_point(w, course, own);
    if (flag_ < 0 || flag_ >= course.flags) return std::nullopt;
    return flag_point(course, own);
}

std::optional<Point> RaceWave::tank_point(const StateView& view, const Point& own) {
    const World& w = *view.world;
    if (!low_on_fuel(w)) tank_from_.reset();
    if (!low_on_fuel(w) || (tank_from_ && !shell::tick_reached(view.tick, *tank_from_))) return std::nullopt;
    if (!tank_from_) tank_from_ = view.tick;
    if (shell::tick_reached(view.tick, *tank_from_ + kTankMs)) {
        tank_from_ = view.tick + kNoTankMs;
        return std::nullopt;
    }
    const RaceCourse& course = world::race_course(w.race.course);
    std::optional<Point> nearest;
    int reach = kTankReach;
    for (int t = 0; t < course.tanks && t < w.pools.in_use(world::kPool4); ++t) {
        if (!in_play(w, world::kPool4, t)) continue;
        const world::ObjectRecord& tank = w.pools.rec(world::kPool4, t);
        const Point at{tank.x, tank.y};
        // The course has each tank beside the way to one flag, its link; another one stands behind a wall, or not.
        if (course.entry(course.first_tank() + t).link != flag_ && wall_between(course, own, at)) continue;
        const int far = length({at.x - own.x, at.y - own.y});
        if (far >= reach) continue;
        reach = far;
        nearest = at;
    }
    return nearest;
}

Point RaceWave::flag_point(const RaceCourse& course, const Point& own) const {
    if (back_until_) return beside_flag(course, (flag_ + course.flags - 1) % course.flags);
    const Point beside = beside_flag(course, flag_);
    if (length({beside.x - own.x, beside.y - own.y}) > kAtFlag) return beside;
    const Delta beyond = scaled(next_leg(course, flag_), kBeyond);
    return {beside.x + beyond.x, beside.y + beyond.y};
}

void RaceWave::fly(const StateView& view, DriverHand& hand, DriverRandom& random) {
    const World& w = *view.world;
    const world::ObjectRecord* const own = own_object(w);
    if (back_until_ && shell::tick_reached(view.tick, *back_until_)) {
        back_until_.reset();
    } else if (!back_until_ && !out_until_ && shell::tick_reached(view.tick, progress_at_ + kHeldUpMs) &&
               (view.tick - progress_at_) % kHeldUpMs < kBackMs) {
        back_until_ = view.tick + kBackMs;
    }
    const std::optional<Point> to = own != nullptr && gun_s_ ? goal(view, {own->x, own->y}) : std::nullopt;
    if (!to) return helm_.let_go(hand);
    const Point at{own->x, own->y};
    // A wall holds a ship only while the race runs [BYTES seg12:0x3f4c-0x3f53].
    const Point next = runs(w) ? round_the_walls(world::race_course(w.race.course), at, *to) : *to;
    const Delta d{next.x - at.x, next.y - at.y};
    const Course course = course_along(*own, d);
    Controls c = course.controls;
    c.held[kThrust] = course.on_course();
    c.held[kOverThrust] = course.on_course() && length(d) > 4000 && random.one_in(12);
    c.held[kFire] = random.one_in(40);
    helm_.set(c, view.joystick, hand);
    if (random.one_in(50)) weapons_.use(view.tick, hand, random);
}

}  // namespace is::debug
