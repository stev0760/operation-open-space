// The state of the game as a row of numbers, one per part of the World, for the state log of a debug
// run (ADR 0018 decision 5; src/debug/state_log.h): two runs that differ say so in the first part and
// frame where they do. A digest reads values, field by field or through records whose bytes are all
// values: never an address, a pad byte or the store of a handle. It changes nothing. Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "world/debris.h"

namespace is::world {

class World;
class KeyLatch;
struct WaveGlobals;
struct FrameGlobals;
struct ViewState;
struct KeyState;
struct CollideGlobals;
struct RepairState;
struct JoyState;
struct JoyButtons;

// The words the frame's side keeps beside the World (flight_hooks.h flight_words).
struct FlightWords {
    const WaveGlobals& wave;
    const FrameGlobals& frame;
    const ViewState& view;
    const KeyState& keys;
    const KeyLatch& latch;
    const CollideGlobals& collide;
    const RepairState& repair;
    const DebrisTable& debris;
    const JoyState& stick;
    const JoyButtons& stick_buttons;  // with the state each had before, which says what a press does
};

// The parts, in the order of the log's columns.
enum class DigestPart : std::uint8_t {
    kRandom,       // the state of the game's generator itself, not a digest
    kObjects,      // the pools: their counts and records, the missile entries
    kShips,        // the ship records
    kEffects,      // the effect table and the effects' words
    kWave,         // the World's single words: the wave's values, the score, the deadlines, the settings
    kRoster,       // the roster, the design tables, the relations
    kDirectories,  // the directory records and Enter's hand-over, without the program's own path
    kIcons,        // the wave's icons and the strip's cells
    kScenery,      // gates, places, blocks, links, smoke, particles, stars, a race on its course
    kShots,        // the shot slots, the missiles' and the bolt's state, the tethers
    kPilots,       // the pilots' words, the steer, the commands, the calls for help, the law
    kModules,      // the other words of world_parts.h
    kFlight,       // FlightWords
    kVisit,        // the ambulance's visit, the shop
    kCount
};
constexpr std::size_t kDigestParts = static_cast<std::size_t>(DigestPart::kCount);
// The columns' names in the log.
inline constexpr std::array<const char*, kDigestParts> kDigestPartNames = {
    "random", "objects", "ships", "effects", "wave", "roster", "directories",
    "icons", "scenery", "shots", "pilots", "modules", "flight", "visit"};

using WorldDigest = std::array<std::uint32_t, kDigestParts>;
WorldDigest digest(const World& w, const FlightWords& f);

// The values a wave's record in the log and a check of a script name (src/debug/event_source.h).
struct WaveSummary {
    int wave = 0;
    int seconds = 0;
    std::int64_t score = 0;
    std::int64_t credit = 0;  // the player's, in hundredths of an icon
    int violence = 0;
    int ships_alive = 0;
    int icons_left = 0;
    int icons_captured = 0;
    int icons_destroyed = 0;
    int roster = 0;       // records
    int directories = 0;  // records
};
WaveSummary summary(const World& w);

}  // namespace is::world
