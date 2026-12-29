// What the shell does with the play mode, on the host: the rule and the text of the Command-mode
// prompt (dialogs/rules.h), the relayout's rectangles seg2:0xba4 (shell/geometry.h) and the calls
// around the briefing entry (shell/game_state.h). The prompt's box is tests/test_strategy_shell_win32.cpp.
#include <string>
#include <vector>

#include "dialogs/rules.h"
#include "doctest.h"
#include "shell/game_state.h"
#include "shell/geometry.h"

using namespace is::shell;
using is::dialogs::command_mode_question;
using is::dialogs::f12_asks;
using is::dialogs::kF12Yes;
using is::dialogs::kNewGameYes;
using is::dialogs::new_game_writes;
using is::dialogs::strat_ask;

TEST_CASE("the Command-mode prompt: F12 and New Game each ask until their first Yes [BYTES seg10:0xa990-0xa995]") {
    CHECK(f12_asks(0));
    CHECK(f12_asks(1));
    for (const int v : {-1, 2, 9, 10, 11, 12}) {
        CAPTURE(v);
        CHECK_FALSE(f12_asks(v));
    }
    // The two digits: whichever is answered first, the other still asks, and 11 silences both.
    CHECK(strat_ask(1, 0 + kF12Yes));
    CHECK_FALSE(f12_asks(0 + kF12Yes));
    CHECK(f12_asks(0 + kNewGameYes));
    CHECK_FALSE(strat_ask(1, 0 + kNewGameYes));
    CHECK(kF12Yes + kNewGameYes == 11);  // [ORACLE strategy-0001]
    CHECK_FALSE(strat_ask(1, 11));
}

TEST_CASE("the Command-mode prompt: its text is strings 2850 to 2853 in a row") {
    CHECK(command_mode_question([](int id) { return "<" + std::to_string(id) + ">"; }) == "<2850><2851><2852><2853>");
    CHECK(command_mode_question(nullptr).empty());
}

TEST_CASE("New Game: a PLAY combo with nothing selected writes -1 and asks as Command mode does [BYTES ISPACE.DLL seg10:0x26ab-0x26d2]") {
    const auto w = new_game_writes(false, "TRANSFORMER", "C: X", 1, "P", -1);
    REQUIRE_FALSE(w.empty());
    CHECK(w.back().key == "PlayMode");
    CHECK(w.back().value == "-1");
    CHECK(strat_ask(-1, 0));
    CHECK_FALSE(strat_ask(-1, 11));
}

TEST_CASE("the relayout: the player's square, then the message line or the play area [BYTES seg2:0xc08-0xc86]") {
    const PlayArea a = play_area_from_client(1024, 768, 1024, 768);
    // The player's object of 70 pixels at (477, 306), the middle of 1024 x 683 less half its size.
    Relayout r = relayout_plan(a, true, true, 477, 306, 70);
    CHECK(r.area.w == 1024);
    CHECK(r.area.play_h == 683);
    CHECK(r.player_square == Box{457, 286, 110, 110});
    CHECK(r.clip.play == Rect{68, 78, 956, 643});  // Command mode: 20 rows less at the bottom
    CHECK(r.blackout == Box{68, 643, 888, 20});    // the line those rows are for
    r = relayout_plan(a, true, false, 477, 306, 70);
    CHECK(r.clip.play == Rect{68, 78, 956, 663});
    CHECK(r.blackout == Box{68, 643, 888, 20});  // the old line goes, now inside the play area
    r = relayout_plan(a, false, true, 477, 306, 70);
    CHECK(r.clip.play == Rect{0, 0, 1024, 663});
    CHECK(r.clip.text_line == Box{0, 663, 1024, 20});
    CHECK(r.blackout == Box{0, 0, 1024, 683});
    r = relayout_plan(a, false, false, 477, 306, 70);
    CHECK(r.clip.play == Rect{0, 0, 1024, 683});
    CHECK(r.blackout == Box{0, 0, 1024, 683});
    // 16-bit words: 32767 + 40 wraps.
    r = relayout_plan(a, false, false, -32768, 0, 32767);
    CHECK(r.player_square == Box{32748, -20, -32729, -32729});
}

TEST_CASE("state: a clock sampled in an entry hook holds until the next pass (GameState::sample)") {
    GameState g;
    g.hooks().enter[kBriefing] = [](GameState& s) { s.sample(s.now() + 2040); };
    g.request(kWave);
    CHECK(g.change_step(1000));
    CHECK(g.now() == 3040);
    g.pass(3056);
    CHECK(g.now() == 3056);
}

TEST_CASE("state: a game's start loads its menu bar, and each briefing lays out the screen first [BYTES seg9:0xc39 seg9:0x5d14]") {
    std::vector<std::string> calls;
    const auto note = [&calls](const char* what) {
        return [&calls, what](GameState& s) { calls.push_back(what + std::to_string(s.state())); };
    };
    GameState g;
    g.hooks().enter[kWave] = note("set-up ");
    g.hooks().game_start = note("menu ");
    g.hooks().briefing_head = note("layout ");
    g.hooks().enter[kBriefing] = note("briefing ");
    g.request(kWave);
    CHECK(g.change_step(1000));
    CHECK(calls == std::vector<std::string>{"set-up 1", "menu 1", "layout 1", "briefing 3"});
    // The next wave comes from the debriefing's deadline: no menu bar is loaded, so an F12's stays.
    calls.clear();
    g.enter_debriefing(false);
    g.deadlines().debrief_next = 2000;
    g.pass(2000);
    CHECK(calls == std::vector<std::string>{"layout 2", "briefing 3"});
    // Any other state asked for starts no game.
    calls.clear();
    g.request(kIntro);
    CHECK(g.change_step(3000));
    CHECK(calls.empty());
}
