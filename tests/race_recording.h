// Test helper: a recorded race of the original, race-0002 (oracle/digests/race-0002.md): the words of the race at every
// change, which the rig read from the running game, and the texts that the game drew. Portable and header-only; without
// the recording the lists are empty.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "world/race_state.h"
#include "world/world.h"

namespace is::test {

// work/oracle/race-0002/<run>, beside IS_ORIGINAL_DIR (work/extracted/game).
inline std::filesystem::path race_run(const char* run) {
    const char* const original = std::getenv("IS_ORIGINAL_DIR");
    if (!original) return {};
    return std::filesystem::path(original).parent_path().parent_path() / "oracle" / "race-0002" / run;
}

// What the rig read of one ship.
struct RecordedRacer {
    int laps = 0, checkpoint = 0, status = 0;
    std::uint32_t start = 0, crossing = 0, crossing_before = 0, best_lap = 0;
    std::int32_t gap = 0;
};
// One line of race.txt: every word as it stood from this tick on.
struct RecordedRace {
    std::uint32_t tick = 0, frame = 0;
    int last_ship = 0, laps = 0, place = 0, phase = 0;
    std::array<RecordedRacer, 4> ships{};
};

inline std::vector<RecordedRace> recorded_race(const char* run) {
    std::vector<RecordedRace> out;
    std::ifstream f(race_run(run) / "race.txt");
    for (std::string line; std::getline(f, line);) {
        if (line.rfind("E ", 0) != 0) continue;
        RecordedRace r;
        std::istringstream words(line);
        std::string tag, unix_time, name;
        words >> tag >> r.tick >> unix_time;
        RecordedRacer* ship = nullptr;
        while (words >> name) {
            if (name == "|") continue;
            if (name.size() == 2 && name[0] == 's' && name[1] >= '0' && name[1] < '4') {
                ship = &r.ships[static_cast<std::size_t>(name[1] - '0')];
                continue;
            }
            std::string value;
            if (!(words >> value)) break;
            const long v = std::strtol(value.c_str(), nullptr, 10);
            const int i = static_cast<int>(v);
            const std::uint32_t u = static_cast<std::uint32_t>(v);
            if (!ship) {
                if (name == "f") r.frame = u;
                if (name == "n") r.last_ship = i;
                if (name == "laps") r.laps = i;
                if (name == "place") r.place = i;
                if (name == "eb5") r.phase = i;
            } else {
                if (name == "lap") ship->laps = i;
                if (name == "cp") ship->checkpoint = i;
                if (name == "b51") ship->status = i;
                if (name == "t") ship->start = u;
                if (name == "ls") ship->crossing = u;
                if (name == "pl") ship->crossing_before = u;
                if (name == "best") ship->best_lap = u;
                if (name == "gap") ship->gap = static_cast<std::int32_t>(v);
            }
        }
        out.push_back(r);
    }
    return out;
}

// The words in a World: a race of the player, ship 0, on Lazy Loop.
inline void race_from(world::World& w, const RecordedRace& r) {
    w.kind = world::kRaceWave;
    w.player = 0;
    w.player_game = 1;
    w.last_ship = static_cast<std::int16_t>(r.last_ship);
    w.pools.resize(world::kPoolShips, 4);
    w.pools.set_in_use(world::kPoolShips, 4);
    w.race.laps = static_cast<std::int16_t>(r.laps);
    w.race.place = static_cast<std::int16_t>(r.place);
    w.race.phase = static_cast<std::uint8_t>(r.phase);
    w.race.started = r.ships[0].start != 0 ? 1 : 0;
    for (std::size_t i = 0; i < r.ships.size(); ++i) {
        const RecordedRacer& s = r.ships[i];
        w.ships[i].laps = static_cast<std::int16_t>(s.laps);
        w.ships[i].checkpoint = static_cast<std::uint8_t>(s.checkpoint);
        w.pools.rec(world::kPoolShips, static_cast<int>(i)).race_status = static_cast<std::uint8_t>(s.status);
        w.race.start[i] = s.start;
        w.race.timed[i] = s.status == world::kFinished;
        w.race.crossing[i] = s.crossing;
        w.race.crossing_before[i] = s.crossing_before;
        w.race.best_lap[i] = s.best_lap;
        w.race.gap[i] = s.gap;
    }
}

// A TextOut of the recorded game, at its time in milliseconds on the clock of RecordedRace::tick.
struct DrawnText {
    std::uint32_t tick = 0;
    int x = 0, y = 0;
    std::string text;
};
// The relay trace's lines `TIME:...TEXTOUT(dc,x,y,address "text",length)`.
inline std::vector<DrawnText> drawn_texts(const char* run) {
    std::vector<DrawnText> out;
    std::ifstream f(race_run(run) / "trace-min.log");
    for (std::string line; std::getline(f, line);) {
        const std::size_t call = line.find("TEXTOUT(");
        const std::size_t open = line.find('"'), close = line.rfind('"');
        if (call == std::string::npos || open == std::string::npos || close <= open) continue;
        DrawnText t;
        t.tick = static_cast<std::uint32_t>(std::lround(std::strtod(line.c_str(), nullptr) * 1000.0));
        const std::size_t x = line.find(',', call) + 1;
        t.x = static_cast<int>(std::strtol(line.c_str() + x, nullptr, 16));
        t.y = static_cast<int>(std::strtol(line.c_str() + line.find(',', x) + 1, nullptr, 16));
        t.text = line.substr(open + 1, close - open - 1);
        out.push_back(t);
    }
    return out;
}

}  // namespace is::test
