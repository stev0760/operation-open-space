// The race (race.h). 16-bit arithmetic as the original's (ADR 0013 decision 7).
#include "world/race.h"

#include "base/arith16.h"
#include "base/index.h"
#include "world/capture.h"
#include "world/flight.h"
#include "world/pilot.h"
#include "world/race_pilot.h"
#include "world/race_walls.h"
#include "world/record_checks.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/update.h"
#include "world/view.h"
#include "world/world.h"

namespace is::world {

namespace {

// The sounds of a race (sound.md).
constexpr int kSoundFlag = 0x02;         // a flag passed
constexpr int kSoundCourse = 0x14;       // the course appears and goes
constexpr int kSoundGun = 0x1f;          // the start gun
constexpr int kSoundCrowd = 0x42;        // a finish that is no win; the crowd for a computer ship
constexpr int kSoundFinalLap = 0x4f;     // "Final lap."
constexpr int kSoundResetPriority = 0x69;  // a stop command: what comes next is heard
constexpr int kSoundStopAll = 0x6e;      // the other stop command
constexpr int kSoundLine = 0x72;         // the finish line crossed
constexpr int kSoundWin = 0x74;          // the crowd and a voice
constexpr int kSoundCount = 0x75;        // the countdown's beep
constexpr int kMusicRace = 4;            // the track from the gun on

// The messages of a race for icons, from the ambulance (pool 7) [BYTES seg4:0x2e33-0x2e66].
constexpr int kMessageWon = 0xba;
constexpr int kMessageLost = 0xbb;

// A ship's nose on the start, to the right along every course's first straight [BYTES seg13:0x5db].
constexpr std::int16_t kStartHeading = 4;

// A player who has finished may end the race for everybody once this many frames have gone by since his last crossing
// [BYTES seg4:0x2c42].
constexpr std::uint32_t kFramesUntilClose = 600;

// The last ship of the wave that the port holds a record for.
int last_ship_held(const World& w) {
    int last = w.last_ship;
    if (last >= kShipCount) last = kShipCount - 1;
    if (last >= w.pools.records(kPoolShips)) last = w.pools.records(kPoolShips) - 1;
    return last;
}

bool ship_held(const World& w, int i) { return i >= 0 && i <= last_ship_held(w); }

// The middle of the race's one gate, pool-12 record 1, from which the line-up, the finish line and the countdown's place are
// measured. A race has it from its placement on; without it the gate stands at (0, 0) [DESIGN ADR 0016 decision 2].
const ObjectRecord& race_gate(const World& w) {
    static const ObjectRecord kNoGate{};
    if (rec_ok(w.pools, kPoolGateCentres, 1)) return w.pools.rec(kPoolGateCentres, 1);
    base::guard_todo_site("a race without its gate's record", "seg13:0x545");
    return kNoGate;
}

// The finished laps that the lap word stands for, whichever side of the line the ship is on (ShipRecord::laps) [BYTES
// seg4:0x2df4-0x2e02].
std::int16_t laps_done(std::int16_t laps) { return laps < 0 ? sub16(-1, laps) : laps; }

// How far ship i has got: its laps, a lap with the line still ahead counted whole, times the flags, and its flag
// [BYTES seg4:0x8ba8-0x8bd7 seg4:0x8be7-0x8c06 seg4:0x8c9d-0x8cbc].
std::int16_t progress(const World& w, int i) {
    const ShipRecord& s = w.ships[ix(i)];
    const std::int16_t laps = s.laps < 0 ? sub16(0, s.laps) : s.laps;
    return add16(mul16(laps, w.race.flags), ship_sb(s, pw::kCheckpoint));
}

// Whether ship i counts for the place and the lead: alive and in play [BYTES seg4:0x8c3a-0x8c55 seg4:0x8cfb-0x8d16].
bool in_the_race(const World& w, int i) {
    return w.ships[ix(i)].alive != 0 && w.pools.rec(kPoolShips, i).state == 0;
}

// ---- the flags

// The cosine of the angle between two legs (race_pilot.h course_leg), 128 for the same direction. A length is at least 1; the guard is for a
// product whose low 32 bits are 0 [DESIGN ADR 0016 decision 4] [BYTES seg4:0x2993-0x29bd seg4:0x2a04-0x2a6b].
std::int32_t cosine128(Point16 a, Point16 b) {
    const std::int32_t dot = add32(mul32(a.x, b.x), mul32(a.y, b.y));
    return div32_or_zero(shl32(dot, 7), mul32(magnitude(a.x, a.y), magnitude(b.x, b.y)));
}

// The pool-8 record of flag f, 0 ... flags - 1, the one after the last being the first again and the other way round
// [BYTES seg4:0x2859-0x28db].
int flag_record_round(const World& w, int f) {
    const int flags = w.race.flags;
    if (f >= flags) f = 0;
    if (f < 0) f = flags - 1;
    return 2 * w.gates + f;
}

// A course's post on the screen. A record that the pool does not hold stands at (0, 0) [DESIGN ADR 0016 decision 2].
Point16 post_on_screen(const ViewState& view, const World& w, int rec) {
    std::int16_t x = 0, y = 0;
    if (rec_ok(w.pools, kPoolGatePosts, rec)) {
        const ObjectRecord& post = w.pools.rec(kPoolGatePosts, rec);
        x = post.x;
        y = post.y;
    } else {
        base::guard_todo_site("a race flag without a record stands at (0, 0)", "seg4:0x27d4");
    }
    const ScreenPoint at = world_to_screen(view, x, y, w.kind, w.race.phase, w.inner_demon);
    return Point16{at.x, at.y};
}

// Whether the player has passed his flag: he has it behind him, seen from the flag before, and points more to the next
// one than to that one. No wall, side or distance counts, so a flag can be passed from far off. The distance to the
// flag goes into RaceState::flag_distance; from 350 on, a number is drawn and the flag asked for only when it divides
// by 5, so a player away from his flag draws one number a frame, before the gun too [BYTES seg4:0x27b6-0x295a
// seg4:0x295e-0x2acf].
bool player_passes_flag(UpdateCtx& c, World& w) {
    const ObjectRecord& o = w.ship_object(w.player);
    const int f = ship_sb(w.ship(w.player), pw::kCheckpoint);
    const int here = flag_record_round(w, f);
    // The view stands on the flag for the time of the test. Only differences are read, so its margins fall out, and its
    // span decides how an odd side of the play area rounds [BYTES seg4:0x27d4-0x27fe].
    ViewState view = c.view;
    if (rec_ok(w.pools, kPoolGatePosts, here)) {
        const ObjectRecord& flag = w.pools.rec(kPoolGatePosts, here);
        const int half = shift_count(view.shift - 1);
        view.x0l = sub16(flag.x, shl16(view_span(view.play_w, view.shift), half));
        view.y0l = sub16(flag.y, shl16(view_span(view.play_h, view.shift), half));
    }
    const ScreenPoint ship = world_to_screen(view, o.x, o.y, w.kind, w.race.phase, w.inner_demon);
    const Point16 flag = post_on_screen(view, w, here);
    const Point16 to_ship = course_leg(flag, Point16{ship.x, ship.y}, w.size);
    const std::int32_t distance = magnitude(to_ship.x, to_ship.y);
    w.race.flag_distance[ix(w.player)] = lo16(distance);
    if (distance >= kFlagNear && mod16_or_zero(static_cast<std::int16_t>(c.flight.rng.rand()), 5) != 0) return false;
    const std::int32_t before = cosine128(course_leg(flag, post_on_screen(view, w, flag_record_round(w, f - 1)), w.size), to_ship);
    if (before >= 0) return false;
    const std::int32_t after = cosine128(course_leg(flag, post_on_screen(view, w, flag_record_round(w, f + 1)), w.size), to_ship);
    // The sine toward the next flag goes to DGROUP:0x1d02, which nothing reads [BYTES seg4:0x2a72-0x2c14].
    return after > before;
}

// The ship's entry in the table of the passages, and the gaps that it shows: the player's passage gives every other ship
// one, a computer ship's only its own (races.md "The gaps") [BYTES seg4:0x2aed-0x2bdd seg4:0x1f59-0x20bf].
void note_passage(World& w, int i, std::uint32_t frame) {
    RaceState& r = w.race;
    const int lap = laps_done(w.ship(i).laps);
    const int f = ship_sb(w.ship(i), pw::kCheckpoint);
    r.set_passage(i, lap, f, frame);
    if (i != w.player) {
        std::int32_t& gap = r.gap[ix(i)];
        const std::uint32_t players = r.passage(w.player, lap, f);
        if (players != 0)
            gap = to_i32(r.passage(i, lap, f) - players);
        else if (gap > 0)
            gap = kGapPassedYou;
        return;
    }
    for (int k = 0; k <= last_ship_held(w); ++k) {
        std::int32_t& gap = r.gap[ix(k)];
        const bool other = k != i && w.pools.rec(kPoolShips, k).state == 0;
        const std::uint32_t theirs = other ? r.passage(k, lap, f) : 0u;
        if (theirs != 0)
            gap = to_i32(theirs - r.passage(i, lap, f));
        else if (gap < 0)
            gap = kGapYouPassed;
    }
}

// The handicap of a computer ship after a flag: one behind the player flies better, one ahead worse. In the demo every
// ship flies its best. The original has a last step, 2 below the base for a gap above 100, behind the test that takes
// every gap above 40, so nothing reaches it [BYTES seg4:0x20c8-0x2153].
std::int16_t handicap_after_flag(std::int32_t gap, std::int16_t base, bool player_game) {
    if (!player_game) return 0;
    if (gap < -210) return add16(base, 3);
    if (gap < -90) return add16(base, 2);
    if (gap < -10) return add16(base, 1);
    return gap > 40 ? sub16(base, 1) : base;
}

// The ship's next flag; after the last one the first, with the line ahead of it. A ship that passes all flags again
// without the line has the lap to do once more, because the same step takes the lap word back [BYTES seg4:0x2be0-0x2c0c
// seg4:0x2157-0x21a7].
void head_for_next_flag(const World& w, ShipRecord& s) {
    if (ship_sb(s, pw::kCheckpoint) < w.race.flags - 1) {
        s.checkpoint = lo8(s.checkpoint + 1);
    } else {
        s.checkpoint = 0;
        s.laps = sub16(-1, s.laps);
    }
}

// ---- the finish line

// Whether ship i, its last flag behind it, goes over the line: it reaches into the strip between the line and 1650 units
// right of it, at the height of the line, and flies to the right; a finished player ends the race from either side
// [BYTES seg4:0x2c5f-0x2cdd seg4:0x24a7-0x2523].
bool crosses_line(const World& w, int i) {
    const ShipRecord& s = w.ships[ix(i)];
    if (s.laps >= 0) return false;
    const ObjectRecord& o = w.pools.rec(kPoolShips, i);
    const std::int16_t gate_x = race_gate(w).x;
    const RaceCourse& course = placed_course(w);
    if (add16(o.x, o.extent) <= add16(gate_x, 350) || o.x >= add16(gate_x, 2000)) return false;
    if (add16(o.y, o.extent) <= course.line_top || o.y >= course.line_bottom) return false;
    return o.vx > 0 || add16(add16(s.laps, w.race.laps), 1) == 0;
}

// The crossing of a ship that still races: its time, and its best lap when none was faster [BYTES seg4:0x2cf9-0x2d48
// seg4:0x2547-0x2594].
void note_crossing(RaceState& r, int i, std::uint32_t frame) {
    const std::size_t k = ix(i);
    r.crossing_before[k] = r.crossing[k];
    r.crossing[k] = frame;
    const std::uint32_t lap = frame - r.crossing_before[k];
    if (r.best_lap[k] == 0 || lap < r.best_lap[k]) r.best_lap[k] = lap;
}

// Whether the player, finished for some time, may end the race with his next crossing [BYTES seg4:0x2c18-0x2c45
// seg4:0x246a-0x2495].
bool may_close_race(const UpdateCtx& c, const World& w) {
    return w.pools.rec(kPoolShips, w.player).race_status != kRacing &&
           c.flight.g.game_frames - w.race.crossing[ix(w.player)] > kFramesUntilClose;
}

// ---- the end

// Whether a ship in play has laps to go. A finished computer ship's word holds its speed cap, which is more than any
// race's laps (ShipRecord::laps) [BYTES seg4:0x2db5-0x2e02 seg4:0x25bd-0x260a].
bool someone_still_races(const World& w) {
    for (int k = 0; k <= last_ship_held(w); ++k)
        if (w.pools.rec(kPoolShips, k).state == 0 && laps_done(w.ships[ix(k)].laps) < w.race.laps) return true;
    return false;
}

// The course goes with the race: its walls off the map, and off the screen by one pass over the walls for each of them
// [BYTES seg4:0x2f07-0x2f3d seg4:0x26c5-0x26fb seg11:0x6bb7-0x6bf2].
void take_course_away(UpdateCtx& c, World& w) {
    c.host.play(kSoundCourse);
    w.race.phase = kRaceOver;
    c.host.race_map(false);
    const int posts = w.race.flags + w.race.walls;
    for (int k = 0; k < posts; ++k) wall_pass(c, w);
}

// The ship leaves the course by the gate [BYTES seg4:0x2f46-0x2f56 seg4:0x2718-0x2722 seg11:0x6c06-0x6c10].
void send_to_gate(ShipRecord& s) {
    s.checkpoint = kCheckpointOffCourse;
    s.goal_pool = kPoolGateCentres;
    s.goal_rec = 0;
}

// The race is over after a finish: every ship leaves, but a winner who has the icons for his goal, and one that had not
// finished is stopped. Its start stays the gun's frame and is no time, so that it posts none (race_post.cpp post_ships)
// [BYTES seg4:0x2f3f-0x2f80 seg4:0x26fd-0x2752].
void end_race(UpdateCtx& c, World& w, int winner_with_icons) {
    take_course_away(c, w);
    for (int k = 0; k <= last_ship_held(w); ++k) {
        ShipRecord& s = w.ship(k);
        if (k == winner_with_icons && s.goal_pool == kPoolIcons) continue;
        send_to_gate(s);
        s.goal_act = 2;
        s.goal_app = 2;
        std::uint8_t& status = w.ship_object(k).race_status;
        if (status == kRacing) status = kRaceStopped;
    }
}

// From the gun's frame to the ship's time [BYTES seg4:0x2e6e-0x2e88 seg4:0x2667-0x2680].
void stop_clock(const UpdateCtx& c, RaceState& r, int i) {
    r.start[ix(i)] = c.flight.g.game_frames - r.start[ix(i)];
    r.timed[ix(i)] = true;
}

// What the player's place in a race is worth, in 16 bits; 0 for a place that earns nothing [BYTES seg4:0x2e98-0x2eef].
std::int16_t place_bonus(const World& w) {
    const RaceState& r = w.race;
    const std::int16_t others = w.last_ship;
    if (r.place == 1 && others != 0)
        return mul16(add16(mul16(sub16(9, r.opponent), others), shl16(add16(r.difficulty, 5), 2)), 500);
    if (r.place == 2 && others > 1)
        return add16(mul16(mul16(sub16(8, r.opponent), others), 200), mul16(add16(r.difficulty, 8), 500));
    return 0;
}

// The finish of a ship that the computer flies, a player's ship included, which then gets the sounds of his place and no
// message, bonus or win [BYTES seg4:0x25b8-0x2752].
void finish_by_pilot(UpdateCtx& c, World& w, int i) {
    RaceState& r = w.race;
    ShipRecord& s = w.ship(i);
    r.phase = someone_still_races(w) ? kRaceRuns : kRaceOver;
    if (i == w.player) {
        if (sub16(s.laps, r.laps) == 1) {  // the crossing after his finish
            r.phase = kRaceOver;
        } else {
            c.host.play(r.place == 1 ? kSoundWin : kSoundCrowd);
            stop_clock(c, r, i);
        }
    } else if (s.laps == r.laps) {
        c.host.play(kSoundResetPriority);
        c.host.sound(kSoundCrowd, kPoolShips, i, 1);
        stop_clock(c, r, i);
    }
    if (w.icons_b != 0) {  // the first to finish gets the icons, one after the other [BYTES seg4:0x2684-0x26aa]
        s.checkpoint = kCheckpointOffCourse;
        s.goal_pool = kPoolIcons;
        s.goal_rec = 0;
        s.goal_act = 2;
        s.goal_app = 2;
        r.phase = kRaceOver;
    }
    w.ship_object(i).race_status = kFinished;
    if (r.phase != kRaceRuns) end_race(c, w, i);
}

}  // namespace

const RaceCourse& placed_course(const World& w) { return race_course(w.race.course); }

bool is_course_gun(const World& w, int rec) {
    return add16(race_course(w.race.course).posts, add16(w.gates, w.gates)) <= rec;
}

// ---- the start

namespace {

// Whether ship i, which began the frame at the height `from_y`, was above its place in the line: 90 pixels of Size 0 above
// the gate for the last ship, 40 above the next one's for every other, which are 1440 and 640 world units at every Size
// [BYTES seg13:0x577-0x58a].
//
// The original compares the gate's height on the screen with the one that the ship's last picture left in its object,
// which is where it stood at the frame's begin. A ship outside the activity box has no picture and stands at -1000, and
// one above the view's upper edge fails a test of its own, so a ship whose place lies out there flew on past it, pushed
// the ships before it upward and, as the last one, kept the gun from coming. The port projects the ship's place in the
// world as it does the gate's: the same pixels wherever the ship has a picture, and an answer wherever it has none
// [DESIGN ADR 0019 decision 5] [BYTES seg13:0x56e-0x591 seg8:0x4ec6-0x4ef4 seg8:0xc2d-0xc45] [ORACLE race-0001].
bool above_its_place(const UpdateCtx& c, const World& w, int i, std::int16_t from_y) {
    const ObjectRecord& gate = race_gate(w);
    const auto height_on_screen = [&](std::int16_t y) {
        return world_to_screen(c.view, gate.x, y, w.kind, w.race.phase, w.inner_demon).y;
    };
    const std::int16_t up = sub16(mul16(sub16(lo16(i), w.last_ship), 40), 90);
    return add16(shl16(up, shift_count(w.size)), height_on_screen(gate.y)) > height_on_screen(from_y);
}

// Whether ship i waits off the world for its turn at the gate. An Interceptor there waits for a call and may never come
// [BYTES seg7:0x1d80-0x1d99 seg7:0x1e85-0x1eb9].
bool comes_in_later(const World& w, int i) {
    const ShipRecord& s = w.ships[ix(i)];
    return w.pools.rec(kPoolShips, i).state == kStateOffWorld && s.alive != 0 &&
           !(ship_team(w, i) == kTeamEnforcers && ship_sb(s, pw::kClass) == 1);
}

// The ship that the countdown goes by: the last of the line that is still in play, or -1 while one behind it has still to
// come in, or when none is left. The original asks for the wave's last ship alone, so that one destroyed in the line-up
// stopped the count for good [BYTES seg11:0x4630-0x463e] [DESIGN ADR 0019 decision 5].
int last_in_line(const World& w) {
    for (int k = last_ship_held(w); k >= 0; --k) {
        if (in_the_race(w, k)) return k;
        if (comes_in_later(w, k)) return -1;
    }
    return -1;
}

}  // namespace

void line_up_ship(UpdateCtx& c, World& w, int i, std::int16_t from_y) {
    if (!ship_held(w, i)) return;
    ObjectRecord& o = w.ship_object(i);
    if (!above_its_place(c, w, i, from_y)) {
        if (o.vy > -20) o.vy = -20;
        return;
    }
    o.vy = 0;
    o.vx = 0;
    if (o.vanish_state != 0 || c.flight.g.game_frames % 5u != 0) return;
    o.frame = min16(add16(o.frame, 1), kStartHeading);
    if (i == w.player) c.host.player_sprite();
    ship_touched(c.flight, i);
}

namespace {

// The gun: the clocks of every ship start [BYTES seg11:0x476a-0x487a].
void fire_gun(UpdateCtx& c, World& w) {
    RaceState& r = w.race;
    c.host.music(kMusicRace, 1);
    c.host.play(kSoundGun);
    r.started = 1;
    r.timed.fill(false);
    const std::uint32_t frame = c.flight.g.game_frames;
    for (int k = 0; k <= last_ship_held(w); ++k) {
        r.start[ix(k)] = frame;
        r.crossing[ix(k)] = frame;
        r.crossing_before[ix(k)] = frame;
        r.best_lap[ix(k)] = 0;
    }
}

// What a count shows: 3, 2 and 1 a second apart, GO three quarters of a second later, and nothing from the gun on
// [BYTES seg11:0x4668-0x4689 seg11:0x46fd-0x471d].
CountdownShown::What shown_at(std::int16_t count) {
    switch (count) {
    case 5: return CountdownShown::What::kThree;
    case 9: return CountdownShown::What::kTwo;
    case 13: return CountdownShown::What::kOne;
    case 16: return CountdownShown::What::kGo;
    case 17: return CountdownShown::What::kErase;
    default: return CountdownShown::What::kNothing;
    }
}

}  // namespace

CountdownShown step_countdown(UpdateCtx& c, World& w) {
    using What = CountdownShown::What;
    RaceState& r = w.race;
    CountdownShown shown;
    if (r.started != 0 || !ship_held(w, w.player)) return shown;  // [BYTES seg11:0x45f6]
    // The last ship is not in line yet: its nose is not to the right [BYTES seg11:0x4630-0x463e].
    const int last = last_in_line(w);
    if (last < 0 || w.ship_object(last).frame != kStartHeading) {
        r.countdown = 0;
        return shown;
    }
    // The original counts while it has a window's DC, as every call has it that comes this way; a run without a window
    // counts the same [DESIGN ADR 0018] [BYTES seg11:0x4642-0x4649].
    r.countdown = add16(r.countdown, 1);
    if (r.phase != kRaceRuns) {  // the first count: the course stands, its walls and guns too [BYTES seg11:0x464d-0x4663]
        c.host.play(kSoundCourse);
        c.host.race_map(true);
    }
    r.phase = kRaceRuns;
    shown.what = shown_at(r.countdown);
    if (shown.what == What::kNothing) return shown;
    c.host.play(kSoundStopAll);
    // Beside the finish line, at the height of the player's ship [BYTES seg11:0x469e-0x46f9].
    const ObjectRecord& me = w.ship_object(w.player);
    const int size = shift_count(w.size);
    const std::int16_t from_ship = shl16(sar16(sub16(race_gate(w).x, me.x), 4), size);
    shown.x = add16(add16(from_ship, me.scr_x), shl16(25, size));
    shown.y = add16(quarter16(me.size), me.scr_y);
    const std::int16_t middle = half16(w.H);
    // The beep comes from the left, from the right and from the middle [BYTES seg11:0x471f-0x4733 seg11:0x478c-0x47a5
    // seg11:0x47b4-0x47cf].
    if (shown.what == What::kThree) c.host.sound(kSoundCount, -80, middle, 4);
    if (shown.what == What::kTwo) c.host.sound(kSoundCount, add16(w.W, 40), middle, 4);
    if (shown.what == What::kOne) c.host.sound(kSoundCount, half16(w.W), middle, 4);
    if (shown.what == What::kErase) fire_gun(c, w);
    return shown;
}

// ---- the run

void race_player_flags(UpdateCtx& c, World& w) {
    RaceState& r = w.race;
    if (r.phase == kRaceOver || !ship_held(w, w.player)) return;  // [BYTES seg4:0x2789]
    ShipRecord& s = w.ship(w.player);
    const ObjectRecord& o = w.ship_object(w.player);
    if (ship_sb(s, pw::kCheckpoint) < 0) {  // the race's first frame [BYTES seg4:0x2798-0x27a4]
        s.checkpoint = 0;
        s.laps = 0;
    }
    if (player_passes_flag(c, w)) {
        c.host.play(kSoundFlag);  // a finished player beyond the first flag hears it in every frame [BYTES seg4:0x2ad3]
        if (o.race_status == kRacing) {
            note_passage(w, w.player, c.flight.g.game_frames);
            head_for_next_flag(w, s);
        }
    }
    if (r.phase == kRaceRuns && may_close_race(c, w)) s.laps = sub16(-1, r.laps);  // [BYTES seg4:0x2c47-0x2c5b]
    if (!crosses_line(w, w.player)) return;
    c.host.play(kSoundLine);
    if (o.race_status == kRacing) note_crossing(r, w.player, c.flight.g.game_frames);
    s.laps = sub16(0, s.laps);  // [BYTES seg4:0x2d4d-0x2d59]
    if (add16(sub16(s.laps, r.laps), 1) == 0) c.host.play(kSoundFinalLap);
    if (s.laps >= r.laps && r.phase == kRaceRuns) finish_player(c, w);
}

void pass_flag(UpdateCtx& c, World& w, int i) {
    if (!ship_held(w, i)) return;
    ShipRecord& s = w.ship(i);
    c.host.sound(kSoundFlag, kPoolGatePosts, 2 * w.gates + ship_sb(s, pw::kCheckpoint), 1);
    if (w.ship_object(i).race_status == kRacing) {
        note_passage(w, i, c.flight.g.game_frames);
        w.race.handicap[ix(i)] =
            handicap_after_flag(w.race.gap[ix(i)], w.race.base_handicap, c.flight.g.player_game != 0);
    }
    // A computer ship flies on round the course after its finish, unlike the player's count [BYTES seg4:0x1f55].
    head_for_next_flag(w, s);
    s.goal_pool = kPoolGatePosts;
    s.goal_rec = lo16(2 * w.gates + ship_sb(s, pw::kCheckpoint));
}

void cross_line(UpdateCtx& c, World& w, int i) {
    if (!ship_held(w, i)) return;
    RaceState& r = w.race;
    ShipRecord& s = w.ship(i);
    // The player's rule holds for his ship alone, and here in a race that is over too [BYTES seg4:0x2462-0x24a3].
    if (i == w.player && may_close_race(c, w)) s.laps = sub16(-1, r.laps);
    if (crosses_line(w, i)) {
        c.host.sound(kSoundLine, kPoolShips, i, 1);
        if (w.ship_object(i).race_status == kRacing) note_crossing(r, i, c.flight.g.game_frames);
        s.laps = sub16(0, s.laps);
        if (s.laps >= r.laps && r.phase == kRaceRuns) finish_by_pilot(c, w, i);
    }
    s.replan_at.set(c.flight.g.now + 60u);  // [BYTES seg4:0x2754-0x276a]
}

void count_place(World& w) {
    if (!ship_held(w, w.player) || w.ship_object(w.player).race_status != kRacing) return;
    RaceState& r = w.race;
    const std::int16_t mine = progress(w, w.player);
    r.place = 1;
    for (int k = 0; k <= last_ship_held(w); ++k) {
        if (k == w.player || !in_the_race(w, k)) continue;
        const std::int16_t theirs = progress(w, k);
        // At the same flag the nearer ship is ahead; at the same distance none is.
        const bool nearer = theirs == mine && r.flag_distance[ix(k)] < r.flag_distance[ix(w.player)];
        if (theirs > mine || nearer) r.place = add16(r.place, 1);
    }
}

std::int16_t race_leader(const World& w) {
    std::int16_t most = -1;
    std::int16_t leader = -1;
    for (int k = 0; k <= last_ship_held(w); ++k) {
        if (!in_the_race(w, k)) continue;
        const std::int16_t theirs = progress(w, k);
        if (theirs > most) {
            most = theirs;
            leader = static_cast<std::int16_t>(k);
        }
        // A ship that has not been to its first flag test stands at -1, as the search does at its start. With no leader
        // yet the original then reads the word before the distances, DGROUP:0x8e46, which nothing writes: it is 0, and no
        // ship is nearer [DESIGN ADR 0016 decision 2] [BYTES seg4:0x8cd3-0x8ce5].
        if (theirs == most && leader >= 0 && w.race.flag_distance[ix(leader)] > w.race.flag_distance[ix(k)])
            leader = static_cast<std::int16_t>(k);
    }
    return leader;
}

// ---- the end

void finish_player(UpdateCtx& c, World& w) {
    if (!ship_held(w, w.player)) return;
    RaceState& r = w.race;
    const ShipRecord& s = w.ship(w.player);
    const bool for_icons = w.icons_b != 0;
    r.phase = someone_still_races(w) ? kRaceRuns : kRaceOver;
    if (sub16(s.laps, r.laps) == 1) {  // the crossing after his finish ends the race and is worth nothing
        r.phase = kRaceOver;
    } else {
        // The place as the race display counted it last, which can be frames old (RaceState::place).
        const bool first = r.place == 1;
        c.host.play(first ? kSoundWin : kSoundCrowd);
        if (for_icons) c.host.collide_host().message(w.player, 7, 0, first ? kMessageWon : kMessageLost);
        if (for_icons && first) r.won = add16(r.won, 1);
        stop_clock(c, r, w.player);
        if (for_icons) r.phase = kRaceOver;  // the first to finish ends a race for icons
        const std::int32_t bonus = place_bonus(w);
        w.rating = add32u(w.rating, bonus);
        w.score = add32u(w.score, bonus);
    }
    if (r.phase != kRaceRuns) end_race(c, w, -1);
    w.ship_object(w.player).race_status = kFinished;
}

void end_race_by_key(UpdateCtx& c, World& w) {
    take_course_away(c, w);
    // Two things differ from the end that a finish makes, and the port keeps both: the words are the estimate's, not the
    // goal's, and a ship that has finished counts as stopped too [BYTES seg11:0x6bfe-0x6c31].
    for (int k = 0; k <= last_ship_held(w); ++k) {
        ShipRecord& s = w.ship(k);
        send_to_gate(s);
        s.est_act = 2;
        s.est_app = 2;
        w.ship_object(k).race_status = kRaceStopped;
    }
}

std::int16_t race_winner(const World& w) {
    std::uint32_t least = 1000000;  // [BYTES seg4:0x8d47]
    std::int16_t winner = -1;
    for (int k = 0; k <= last_ship_held(w); ++k) {
        if (!in_the_race(w, k) || w.pools.rec(kPoolShips, k).race_status != kFinished) continue;
        if (w.race.start[ix(k)] >= least) continue;
        least = w.race.start[ix(k)];
        winner = static_cast<std::int16_t>(k);
    }
    if (winner >= 0) return winner;
    static LogOnce once;
    guard_todo(once, "the race winner: no finished ship, [bp-0xa] reads 0", "seg4:0x8d3a");
    return 0;
}

void credit_race_icons(World& w) {
    for (int k = 0; k <= last_ship_held(w); ++k) {
        ShipRecord& s = w.ship(k);
        if (s.goal_pool != kPoolIcons || k == w.player) continue;
        for (int j = 0; j < w.pools.in_use(kPoolIcons) && j < w.pools.records(kPoolIcons); ++j) {
            const ObjectRecord& icon = w.pools.rec(kPoolIcons, j);
            if (icon.state != 0) continue;
            s.resources = add16(s.resources, add16(idiv16(mul16(icon.damage, -90), 210), 100));
            s.captured = add16(s.captured, 1);
            icon_counted(w, j, 1, w.roles.ships);  // seg7:0x5ae8(j, 1)
        }
    }
}

}  // namespace is::world
