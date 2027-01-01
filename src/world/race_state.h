// The state of a race (docs/re/races.md): every word of DGROUP that a race's routines keep between two calls,
// in one struct that the World owns (World::race). A duel reads two of them, `opponent` and `difficulty`. What
// a race keeps in the records stays there: the ship's `laps`, `checkpoint` and `checkpoint_bias`, and the object
// byte `race_status` of pool 14 (records.h, pilot.h).
//
// The tables with a value for each ship have eight entries. The original has four, for the racers of a full
// race; the Interceptor that comes for crime 8 is a fifth ship, whose numbers run into the next table there
// [DESIGN ADR 0016 decision 2] [BYTES seg13:0xae7c-0xae95]. Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "base/guard.h"
#include "world/records.h"

namespace is::world {

// ---- the three state bytes (races.md "The three state bytes")

// DGROUP:0x9eb5, RaceState::phase. The view asks for kRaceOver, everything else for kRaceRuns or another, so
// kRaceNotShown counts as "not over" for the one and as "not running" for the others [BYTES seg4:0x278e
// seg12:0x3f4c].
constexpr std::uint8_t kRaceRuns = 0;         // from the line-up's end on; also outside races, before the first one
constexpr std::uint8_t kRaceOver = 1;         // a finish or ESC has ended it
constexpr std::uint8_t kRaceNotShown = 0xff;  // set up, and its course not shown yet

// `race_status` of a pool-14 object (+0x51) in a race.
constexpr std::uint8_t kRacing = 0;
constexpr std::uint8_t kRaceStopped = 1;  // the race ended before this ship had finished
constexpr std::uint8_t kFinished = 2;

// ---- the next flag, ship byte +0x148 (pw::kCheckpoint), 0 ... flags - 1, and two values that are none
constexpr std::uint8_t kCheckpointUnset = 0xff;     // the ship set-up's; the first flag routine makes it 0 [BYTES seg14:0x15d8]
constexpr std::uint8_t kCheckpointOffCourse = 0xfe;  // the race is over for the ship [BYTES seg4:0x2f3f-0x2f80]

// ---- the gaps DGROUP:0x8e08 + 4i that are no time, each a sentence of the watch (strings 1079 ... 1081)
constexpr std::int32_t kGapNone = 1000000;      // the ship set-up's: "Off And Running."
constexpr std::int32_t kGapPassedYou = -50000;  // "I Passed You."
constexpr std::int32_t kGapYouPassed = 50000;   // "You Passed Me."

// The most entries a course has: flags, wall posts, guns and tanks (race_course.h). The wall tables have as
// many, one line for a flag or a post [BYTES seg10:0x320a-0x37cf].
constexpr std::size_t kCourseEntries = 40;

// The line of wall i as the wall pass seg12:0x3e98 drew it last.
struct WallLine {
    // DGROUP:0x1bb8 + 2i: the frames until it is erased and drawn anew; at 0 and below it is not on the screen.
    std::int16_t frames_left = 0;
    std::int16_t x0 = 0, y0 = 0;  // DGROUP:0x1934 + 4i, the screen point of the wall's own end
    std::int16_t x1 = 0, y1 = 0;  // DGROUP:0x19d4 + 4i, that of its link
};

// The finish line as seg12:0x4d8e drew it last.
struct FinishLineDrawn {
    std::int16_t drawn = 0;      // DGROUP:0x1c2c: 1 while the words below are a line's
    std::int16_t x = 0;          // DGROUP:0x1c1c, and the same in DGROUP:0x1c18
    std::int16_t y0 = 0, y1 = 0;  // DGROUP:0x1c1e, 0x1c1a: its upper and lower end
};

struct RaceState {
    // ---- the options, from Navigation's RACE or DUEL box or from the generator's draw
    std::int16_t course = 0;  // DGROUP:0x9322: 0 Lazy Loop, 1 SDi Speedway, 2 Grand Prix
    // DGROUP:0x94a8: 0 "Normal", 1 "Difficult", 2 "Dangerous!". Above 0 it puts guns on the course and picks
    // their class, and it adds to the bonus. In a duel nothing reads it: the DUEL box's difficulty has no effect
    // in the original, a fault the port keeps for the remaster to settle [BYTES seg9:0x4120 seg9:0x420d
    // seg9:0x601d seg11:0x48b6 seg4:0x2eb1].
    std::int16_t difficulty = 0;
    // DGROUP:0x94aa: which designs the computer ships fly. A race: 0 "Fastest", 1 "Faster", 2 "Similar", 3 "Same
    // Ships", 4 "Slower", 5 "Slowest"; a duel the same by strength, 0 "Toughest" ... 5 "Weakest" [BYTES
    // seg14:0x2793 seg14:0x2ad6].
    std::int16_t opponent = 0;
    std::int16_t laps = 0;  // DGROUP:0x9ea0: 1, 5 or 10 laps to go; 0 before the first race

    // ---- the counts of the course in play
    std::int16_t flags = 0;  // DGROUP:0x9ea2, a lap's flags
    std::int16_t walls = 0;  // DGROUP:0x9ea4, the wall posts beside the flags
    std::int16_t guns = 0;   // DGROUP:0x9ea6, 0 without `difficulty` or with INI `Complex` below 3

    // ---- the race as a whole
    std::uint8_t phase = kRaceRuns;  // DGROUP:0x9eb5
    std::uint8_t started = 0;        // DGROUP:0x9eb4: 1 from the gun on
    std::int16_t countdown = 0;      // DGROUP:0x186a: the steps of the line-up's countdown, 17 at the gun
    // DGROUP:0x9684, the player's place. Only the race display counts it, and only while the left display shows
    // the target (seg11:0x4274), so the finish can read an older one, as in the original.
    std::int16_t place = 0;
    std::int16_t won = 0;        // DGROUP:0x967c, the races won while icons were left (globals.md); saved with the game
    std::int16_t last_wave = 0;  // DGROUP:0x94ca, the number of the last race's wave; saved with the game

    // ---- each ship's times, in frames (DGROUP:0x1e68)
    std::array<std::uint32_t, kShipCount> start{};     // DGROUP:0x9e60 + 4i: the gun's frame; from the ship's finish on its time
    // Whether `start` is the ship's time: from its finish until the next gun. Esc takes the mark of its finish from a ship
    // (race.h end_race_by_key) and leaves it its time, and the original has no other word for it [DESIGN ADR 0019 decision 1].
    std::array<bool, kShipCount> timed{};
    std::array<std::uint32_t, kShipCount> crossing{};  // DGROUP:0x9e70 + 4i: its last crossing of the line, the gun before the first
    std::array<std::uint32_t, kShipCount> crossing_before{};  // DGROUP:0x9e80 + 4i: the one before that
    std::array<std::uint32_t, kShipCount> best_lap{};         // DGROUP:0x9e90 + 4i, 0 for none
    // DGROUP:0x8e08 + 4i: how far ship i is behind the player at the last flag that both have passed, negative
    // when it is ahead, or one of the kGap values.
    std::array<std::int32_t, kShipCount> gap{};
    // The far table DGROUP:0x3d4c (handle DGROUP:0x92e0): the frame at which each ship passed each flag of each
    // lap. Read and written through the members below.
    std::vector<std::uint32_t> passages;

    // ---- each ship on the course
    std::array<std::int16_t, kShipCount> flag_distance{};  // DGROUP:0x8e48 + 2i: to its flag or tank, in the pixels of Size 1
    // DGROUP:0x8e34 + 2i: the fuel tank a computer ship heads for, -1 for none. The briefing entry stores -1 for the
    // original's four ships; the rest hold it from the start.
    std::array<std::int16_t, kShipCount> tank{0, 0, 0, 0, -1, -1, -1, -1};
    // DGROUP:0x8e3c + 2i: how well a computer ship flies, lower is better, from its gap to the player at each flag.
    // No race's start sets it back: a ship keeps the last race's until its first flag [BYTES seg4:0x20c8-0x2153].
    std::array<std::int16_t, kShipCount> handicap{};
    std::int16_t base_handicap = 0;  // DGROUP:0x9348, 1 ... 3 by INI `Complex` and the level, from the load of a race

    // ---- the walls (seg12:0x3e98)
    std::array<WallLine, kCourseEntries> lines{};
    std::uint32_t flicker_until = 0;  // DGROUP:0x1bb4: until then the lines run through the ropes' four pens
    // DGROUP:0x1c08 + 2i and DGROUP:0x1c10 + 2i: a computer ship's flag at its last wall hit, and the further hits with
    // that flag. Neither is cleared at a wave's start [BYTES seg12:0x452e-0x458c].
    std::array<std::int16_t, kShipCount> hit_flag{};
    std::array<std::int16_t, kShipCount> hits{};
    // DGROUP:0x9496: 1 until a wall pass has stored an object's centre; no hit counts before. Every briefing entry
    // stores 1, and nothing reads it before the first [BYTES seg9:0x5dba seg12:0x4acc-0x4b00].
    std::int16_t centres_unset = 1;

    // ---- what is drawn and heard
    FinishLineDrawn finish_line;
    std::uint32_t skid_due = 0;  // DGROUP:0x1c3e: no tyre squeal before it
    std::string place_line;      // DGROUP:0x9628, the race display's line of the place as it stands on the panel

    // The passage table made anew and empty [BYTES seg9:0x4174-0x41aa]. It has room for eight ships, where the
    // original has it for the racers alone [DESIGN ADR 0016 decision 2].
    void make_passages() {
        const int laps_most = laps > 0 ? laps : 0;
        const int flags_most = flags > 0 ? flags : 0;
        passages.assign(static_cast<std::size_t>(laps_most) * static_cast<std::size_t>(flags_most) * kShipCount + 1, 0u);
    }
    // The frame at which ship i passed flag f of its lap l (from 0), 0 for not yet: entry (laps·i + l)·flags + f + 1
    // [BYTES seg4:0x2b10-0x2b38 seg4:0x1f75-0x1f9c]. Outside the table, as in a race of 0 laps, a read gives 0 and a
    // write is dropped [DESIGN ADR 0016 decision 2].
    std::uint32_t passage(int i, int l, int f) const {
        const std::size_t k = passage_index(i, l, f);
        return k < passages.size() ? passages[k] : 0u;
    }
    void set_passage(int i, int l, int f, std::uint32_t frame) {
        const std::size_t k = passage_index(i, l, f);
        if (k >= passages.size()) return base::guard_todo_site("a flag's passage outside the race's table is dropped", "seg4:0x2b38");
        passages[k] = frame;
    }

private:
    // Entry 0 is never used; the size of the table for an index that lies outside it.
    std::size_t passage_index(int i, int l, int f) const {
        if (i < 0 || l < 0 || f < 0 || laps <= 0 || l >= laps || f >= flags) return passages.size();
        return static_cast<std::size_t>((laps * i + l) * flags + f + 1);
    }
};

}  // namespace is::world
