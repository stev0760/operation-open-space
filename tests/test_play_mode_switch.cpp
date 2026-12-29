// The play mode's switches (src/world/play_mode.h): the F12 toggle seg11:0x6d6c with its route
// through the key switch and against the six keys of oracle/digests/strategy-0001.md, the briefing
// entry's stores for a race and Demon's Gate, and the menu's Strategy items, which do nothing.
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "doctest.h"
#include "shell/command_table.h"
#include "world/cheats.h"
#include "world/flight.h"
#include "world/input.h"
#include "world/play_mode.h"
#include "world/shift.h"
#include "world/viruses.h"
#include "world/world.h"

using namespace is::world;

namespace {

// The program's side of the toggle: the prompt's answer, and what is called in its order.
struct ModeHost final : PlayModeHost {
    World& w;
    bool yes = true;
    std::vector<std::string> calls;
    PlayMode mode_at_text = PlayMode::kVirusedDemo;
    std::string line_at_text = "unset";

    explicit ModeHost(World& world) : w(world) {}
    bool confirm_command_mode() override {
        calls.push_back("prompt");
        return yes;
    }
    void rebuild_command_line() override {
        calls.push_back("text");
        mode_at_text = w.play_mode;
        line_at_text = w.command_line;
        w.command_line = "You Are Drifting Aimlessly.";
    }
    void request_relayout() override { calls.push_back("relayout"); }
    void post_menu_reload() override { calls.push_back("menu"); }
};

using Calls = std::vector<std::string>;

std::filesystem::path recording(const char* run, const char* file) {
    const char* v = std::getenv("IS_ORIGINAL_DIR");  // work/extracted/game, with work/oracle beside it
    if (v == nullptr || *v == '\0') return {};
    std::filesystem::path base(v);
    if (!base.has_filename()) base = base.parent_path();
    const auto p = base.parent_path().parent_path() / "oracle" / "strategy-0001" / run / file;
    return std::filesystem::is_regular_file(p) ? p : std::filesystem::path();
}

}  // namespace

TEST_CASE("F12: every mode but Action turns to Action, with no question and no text [BYTES seg11:0x6d6c-0x6d79]") {
    for (const int v : {1, 2, 3, 4, -1}) {
        CAPTURE(v);
        World w;
        w.play_mode = play_mode_from_int(v);
        w.kind = 6;  // neither the race nor Demon's Gate is asked about on this way
        w.handover.demons_gate = 1;
        w.command_line = "You Are Leaving The Wave.";
        shift_words(w).saved_mode = PlayMode::kCommand;
        ModeHost h(w);
        toggle_play_mode(w, h);
        CHECK(w.play_mode == PlayMode::kAction);
        CHECK(shift_words(w).saved_mode == PlayMode::kAction);
        CHECK(w.command_line == "You Are Leaving The Wave.");
        CHECK(h.calls == Calls{"relayout", "menu"});
    }
}

TEST_CASE("F12: Action turns to Command after a Yes, outside a race and Demon's Gate [BYTES seg11:0x6d7b-0x6dc1]") {
    struct Row {
        std::int16_t kind = 0, demons_gate = 0;
        bool yes = false;
        PlayMode want = PlayMode::kAction;
        Calls calls;
    };
    const Calls refused{"relayout", "menu"}, no{"prompt", "relayout", "menu"}, yes{"prompt", "text", "relayout", "menu"};
    const std::vector<Row> rows = {
        {0, 0, true, PlayMode::kCommand, yes},
        {0, 0, false, PlayMode::kAction, no},
        {7, 0, true, PlayMode::kCommand, yes},  // a duel is not refused [ORACLE strategy-0001]
        {6, 0, true, PlayMode::kAction, refused},
        {0, 1, true, PlayMode::kAction, refused},
        {6, 1, true, PlayMode::kAction, refused},
    };
    for (const Row& r : rows) {
        CAPTURE(r.kind);
        CAPTURE(r.demons_gate);
        CAPTURE(r.yes);
        World w;
        w.kind = r.kind;
        w.handover.demons_gate = r.demons_gate;
        w.command_line = "old";
        shift_words(w).saved_mode = PlayMode::kCommand;  // written on the refused paths too
        ModeHost h(w);
        h.yes = r.yes;
        toggle_play_mode(w, h);
        CHECK(w.play_mode == r.want);
        CHECK(shift_words(w).saved_mode == r.want);
        CHECK(h.calls == r.calls);
        if (r.want == PlayMode::kCommand) {
            CHECK(h.mode_at_text == PlayMode::kCommand);  // the text is made in the new mode
            CHECK(h.line_at_text.empty());                // from the emptied line
            CHECK(w.command_line == "You Are Drifting Aimlessly.");
        } else {
            CHECK(w.command_line == "old");
        }
    }
}

TEST_CASE("F12: six keys of a game in Command mode, as recorded [ORACLE strategy-0001]") {
    World w;
    w.play_mode = PlayMode::kCommand;
    ModeHost h(w);
    std::vector<int> modes;
    for (int k = 0; k < 6; ++k) {
        toggle_play_mode(w, h);
        modes.push_back(play_mode_int(w.play_mode));
        CHECK(shift_words(w).saved_mode == w.play_mode);
    }
    CHECK(modes == std::vector<int>{0, 1, 0, 1, 0, 1});

    // The recording's DGROUP:0x9134: "... init 01 00 = 0x0001", then one "chg" line per key.
    const auto file = recording("nf12", "watch-pm.txt");
    if (file.empty()) {
        MESSAGE("skipped: work/oracle/strategy-0001/nf12 not available");
        return;
    }
    std::ifstream in(file);
    std::vector<int> recorded;
    for (std::string line; std::getline(in, line);) {
        const auto at = line.rfind("= 0x");
        if (line.find("DGROUP:0x9134 chg") != std::string::npos && at != std::string::npos)
            recorded.push_back(std::stoi(line.substr(at + 4), nullptr, 16));
    }
    CHECK(recorded == modes);
}

TEST_CASE("the briefing entry flies a race and Demon's Gate in Action mode, for good [BYTES seg9:0x5fc3-0x60a7]") {
    const auto after = [](std::int16_t kind, std::int16_t demons_gate, std::int16_t player_game) {
        World w;
        w.play_mode = PlayMode::kCommand;
        shift_words(w).saved_mode = PlayMode::kCommand;  // the placement's copy, made before
        w.kind = kind;
        w.handover.demons_gate = demons_gate;
        w.player_game = player_game;
        briefing_play_mode(w);
        CHECK(shift_words(w).saved_mode == PlayMode::kCommand);
        return w.play_mode;
    };
    CHECK(after(0, 0, 1) == PlayMode::kCommand);
    CHECK(after(7, 0, 1) == PlayMode::kCommand);
    CHECK(after(6, 0, 1) == PlayMode::kAction);
    CHECK(after(0, 1, 1) == PlayMode::kAction);
    CHECK(after(6, 0, 0) == PlayMode::kCommand);  // the demo keeps its pilot
    CHECK(after(0, 1, 0) == PlayMode::kCommand);
}

namespace {

// The key switch with F12's slot filled, and what falls to its unported cases.
struct KeyRig {
    struct Acts final : KeyActions {
        std::vector<std::string> unported_at;
        void unported(std::uint32_t, std::uint16_t, const char* address) override { unported_at.push_back(address); }
    };
    World w;
    WaveGlobals g;
    KeyState ks;
    Acts a;
    int toggles = 0;

    KeyRig() {
        g.player_game = 1;
        g.now = 1000;
        key_links(w).toggle_play_mode = [this] { ++toggles; };
    }
    KeyResult up(std::uint16_t vk, std::uint32_t lockout = 0, std::int16_t state = 0) {
        return key_message(w, kWmKeyUp, vk, g, lockout, state, false, false, ks, a);
    }
};

}  // namespace

TEST_CASE("F12: the route is the key-up in a player's game, behind the key gate [BYTES seg11:0x6c9b-0x6cd1 seg11:0x6d19-0x6d28]") {
    KeyRig r;
    CHECK(r.up(0x7b) == KeyResult::kHandled);
    CHECK(r.toggles == 1);
    CHECK(r.up(0x7b, 1000) == KeyResult::kHandled);  // the lock-out ends at now
    CHECK(r.toggles == 2);
    CHECK(r.up(0x7b, 1001) == KeyResult::kGated);
    CHECK(r.up(0x7b, 0, 1) == KeyResult::kGated);  // the player is out of play
    r.g.player_game = 0;                            // the demo, or a virus has the ship
    CHECK(r.up(0x7b) == KeyResult::kHandled);
    CHECK(r.toggles == 2);
    // The key-down is not the toggle's.
    r.g.player_game = 1;
    CHECK(key_message(r.w, kWmKeyDown, 0x7b, r.g, 0, 0, false, false, r.ks, r.a) == KeyResult::kNotMine);
    CHECK(r.toggles == 2);
    CHECK(r.a.unported_at.empty());
    // Without the program's slot the key says what is missing.
    key_links(r.w).toggle_play_mode = nullptr;
    CHECK(r.up(0x7b) == KeyResult::kHandled);
    CHECK(r.a.unported_at == std::vector<std::string>{"seg11:0x6d6c"});
}

TEST_CASE("the menu: Action Mode is the F12 key, the six Strategy items do nothing [BYTES seg2:0x14de seg2:0x1516-0x154f]") {
    KeyRig r;
    int commands = 0;
    key_links(r.w).command = [&commands](Command, int) { ++commands; };
    r.w.play_mode = PlayMode::kCommand;
    cheat_state(r.w).cheat_mode = 1;
    const KeyRemap remap = KeyRemap::from_strings("YHADTGSCDVPBWGXSIEFSCM", "NQADTGSCDVPBWGXSIEFSCM");
    const auto pick = [&](std::uint16_t item) {
        const is::shell::Action a = is::shell::command_action(item);
        REQUIRE(a.kind == is::shell::ActionKind::kPost);
        REQUIRE(a.msg == kWmKeyUp);
        return remap.map(a.wparam);
    };
    CHECK(r.up(pick(0x69)) == KeyResult::kHandled);
    CHECK(r.toggles == 1);
    // Capture, Attack, Defend, Refuel, Self-Preserve, Exit Wave: key-ups, where the orders sit on the
    // key-downs. No route of the wave takes them.
    std::string keys;
    for (std::uint16_t item = 0x6c; item <= 0x71; ++item) {
        const std::uint16_t key = pick(item);
        keys.push_back(static_cast<char>(key));
        CHECK(r.up(key) == KeyResult::kNotMine);
        CHECK(key_up_exit(key, 1, 0, 0, 0, 0, 100) == KeyUpExit::kNone);
    }
    CHECK(keys == "HADGSE");
    CHECK(commands == 0);
    CHECK(r.toggles == 1);
    CHECK(r.a.unported_at.empty());
}
