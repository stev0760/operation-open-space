// The times of a race written into the record files (docs/re/races.md "Race records", formats/race_records.h). The
// debriefing posts them, and the wave's end does when no debriefing will be read. The pages of the Online Help that list
// the records, seg17:0x6b8b and seg17:0x772e, are unported with their window [OPEN M8]. Portable.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace is::world {

class World;

// What the posting takes from the program (race_post_win32.cpp).
struct RaceRecordFiles {
    bool quick_intro = false;  // INI `QuickIntro`, DGROUP:0x8f70
    std::string officer;       // string 788, the name of a ship without a roster record (roster.h ship_pilot_name)
    // The record file of a course by its name in the course table, and its new bytes put in its place. Without a file,
    // or without the function, the course has no records; a write that fails loses this race's, without a word, as in
    // the original [BYTES seg6:0x8c0b seg6:0x8e54].
    using Read = std::function<std::optional<std::vector<std::uint8_t>>(const std::string& course)>;
    Read read = {};
    std::function<bool(const std::string& course, const std::vector<std::uint8_t>& file)> write = {};
};
RaceRecordFiles program_race_records();

// A course's file as `first` finds it, or else as `second` does.
RaceRecordFiles::Read first_found(RaceRecordFiles::Read first, RaceRecordFiles::Read second);

// The best times that a course's table holds, by the slot (fmt::kRaceSlotPlayer, kRaceSlotAny), 0 for none: the lowest
// of every ship's, and the ones of the player's design alone. `race` and `ship_race` are of the category of the race just
// flown, 0 after a race of one lap [BYTES seg9:0x747e-0x759e].
struct CourseBests {
    std::array<std::uint16_t, 2> race{}, lap{};
    std::array<std::uint16_t, 2> ship_race{}, ship_lap{};
};

// What a posting found and left.
struct RacePosting {
    int category = 0;  // the time of the whole race goes to it: 1 for 5 laps, 2 for 10; 0 for a race that has none
    CourseBests before, after;
};

// The number of the last ship that set out on the course, from the race's code: (DGROUP:0x94e - 1) mod 4 [BYTES
// seg9:0x71dc-0x71e6]. An Interceptor that comes later has a higher one.
int last_racer(const World& w);

// The category of a race of that many laps. The original leaves the word unwritten for any number but 1, 5 and 10,
// which an INI `DLaps` above 3 leaves standing; it reads 0 [DESIGN ADR 0016 decision 1] [BYTES seg9:0x71f4-0x723e
// seg9:0x289d-0x28ca].
int race_category(int laps);

// The debriefing's posting: the times of the ships that set out into the course's file, which is read first and written
// back, and the best times before and after [BYTES seg9:0x71ea-0x7226 seg9:0x747e-0x769b seg9:0x7a81-0x7ba1
// seg9:0x7da6-0x7db0]. A ship that did not finish posts the frame of the gun as its time, a fault of the original that
// is kept until the user decides on it (race_post.cpp post_ships).
RacePosting post_race(const World& w, const RaceRecordFiles& files);

// seg9:0x2872-0x29c5, in seg9:0x2828 at the end of a wave that was played: the same posting for every ship of the wave, only
// with `QuickIntro` or in the demo.
void post_race_at_wave_end(const World& w, const RaceRecordFiles& files);

}  // namespace is::world
