// The play mode, DGROUP:0x9134 (src/world/play_mode.h): the five values and the predicates against
// the original's compares, what a virus and its end make of each, the integer of the INI key and of
// the saved game's byte +0x16e, and the readers that see the World's one word at once.
#include <array>
#include <chrono>
#include <filesystem>
#include <string>

#include "doctest.h"
#include "settings/settings.h"
#include "shell/rng.h"
#include "world/flight.h"
#include "world/input.h"
#include "world/play_mode.h"
#include "world/world.h"

using namespace is::world;

namespace {

// Every value the original gives the word.
constexpr std::array<PlayMode, 5> kModes = {PlayMode::kAction, PlayMode::kCommand, PlayMode::kVirusedAction,
                                            PlayMode::kVirusedCommand, PlayMode::kVirusedDemo};

}  // namespace

TEST_CASE("play mode: the five values and the original's compares of each") {
    struct Row {
        PlayMode mode = PlayMode::kAction;
        int value = 0;
        bool flies = false;        // `cmp [0x9134], 0; je` [BYTES seg11:0x4dba]
        bool virused = false;      // `cmp [0x9134], 2; jl` [BYTES seg4:0x107-0x10c]
        bool under_pilot = false;  // `> 2` [BYTES seg13:0x1963]
    };
    const std::array<Row, 5> rows = {{{PlayMode::kAction, 0, true, false, false},
                                      {PlayMode::kCommand, 1, false, false, false},
                                      {PlayMode::kVirusedAction, 2, false, true, false},
                                      {PlayMode::kVirusedCommand, 3, false, true, true},
                                      {PlayMode::kVirusedDemo, 4, false, true, true}}};
    for (const Row& r : rows) {
        CAPTURE(r.value);
        CHECK(play_mode_int(r.mode) == r.value);
        CHECK(play_mode_from_int(r.value) == r.mode);
        CHECK(player_flies(r.mode) == r.flies);
        CHECK(computer_flies(r.mode) == !r.flies);
        CHECK(is_virused(r.mode) == r.virused);
        CHECK(is_virused_under_pilot(r.mode) == r.under_pilot);
        // The Strategy player needs a player's game too (DGROUP:0x95bc != 0).
        CHECK(flies_by_orders(r.mode, 1) == !r.flies);
        CHECK_FALSE(flies_by_orders(r.mode, 0));
    }
}

TEST_CASE("play mode: a value outside the five compares as the signed word it is") {
    // An INI or a saved game can hold any number; the compares are signed [BYTES seg4:0x107-0x10c].
    const PlayMode below = play_mode_from_int(-1), above = play_mode_from_int(7);
    CHECK(play_mode_int(below) == -1);
    CHECK(computer_flies(below));
    CHECK_FALSE(is_virused(below));
    CHECK(play_mode_int(above) == 7);
    CHECK(is_virused(above));
    CHECK(is_virused_under_pilot(above));
    // The end of a virus knows 2, 3 and 4 only.
    CHECK(mode_after_virus(above) == above);
    CHECK_FALSE(returns_to_player(above));
}

TEST_CASE("play mode: a virus and its end [BYTES seg13:0x1905-0x195d seg4:0x4a4-0x4cc seg4:0x5d2-0x5de]") {
    CHECK(virused_mode(PlayMode::kAction, 1) == PlayMode::kVirusedAction);
    CHECK(virused_mode(PlayMode::kCommand, 1) == PlayMode::kVirusedCommand);
    CHECK(virused_mode(PlayMode::kCommand, 0) == PlayMode::kVirusedDemo);
    CHECK(virused_mode(PlayMode::kAction, 0) == PlayMode::kAction);  // no store
    CHECK(mode_after_virus(PlayMode::kVirusedAction) == PlayMode::kAction);
    CHECK(mode_after_virus(PlayMode::kVirusedCommand) == PlayMode::kCommand);
    CHECK(mode_after_virus(PlayMode::kVirusedDemo) == PlayMode::kCommand);
    CHECK(mode_after_virus(PlayMode::kAction) == PlayMode::kAction);
    CHECK(mode_after_virus(PlayMode::kCommand) == PlayMode::kCommand);
    // DGROUP:0x95bc comes back to 1 for the player's ship and stays 0 for the demo's.
    CHECK(returns_to_player(PlayMode::kVirusedAction));
    CHECK(returns_to_player(PlayMode::kVirusedCommand));
    CHECK_FALSE(returns_to_player(PlayMode::kVirusedDemo));
    CHECK_FALSE(returns_to_player(PlayMode::kCommand));
}

TEST_CASE("play mode: the INI key holds the integer") {
    // A name of its own, so that two runs of the tests do not share the file.
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("is_play_mode_" + std::to_string(stamp) + ".ini");
    for (const PlayMode m : kModes) {
        CAPTURE(play_mode_int(m));
        is::settings::IniFile ini(path);
        ini.set_int(is::settings::kGameSection, "PlayMode", play_mode_int(m));
        const auto text = ini.get(is::settings::kGameSection, "PlayMode");
        REQUIRE(text);
        CHECK(*text == std::to_string(play_mode_int(m)));
        CHECK(play_mode_from_int(ini.get_int(is::settings::kGameSection, "PlayMode", 0)) == m);
    }
    std::filesystem::remove(path);
}

TEST_CASE("play mode: the flight model sees the World's word in the pass that writes it") {
    World w;
    WaveGlobals g;
    KeyLatch keys;
    FlightHost host;
    is::shell::Rng rng;
    const FlightCtx c{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race};
    CHECK(c.action_player(0));
    CHECK_FALSE(c.action_player(1));  // not the player
    w.play_mode = PlayMode::kCommand;
    CHECK_FALSE(c.action_player(0));
    w.play_mode = PlayMode::kVirusedAction;
    CHECK_FALSE(c.action_player(0));
    w.play_mode = PlayMode::kAction;
    CHECK(c.action_player(0));
}

TEST_CASE("play mode: only the player's own mode takes the stick's steering [BYTES seg11:0x765e]") {
    for (const PlayMode m : kModes) {
        CAPTURE(play_mode_int(m));
        WaveGlobals g;
        steer(g, m, 0, 0, true);  // the target is the heading: thrust
        CHECK(g.joy_thrust == (player_flies(m) ? 1 : 0));
    }
}
