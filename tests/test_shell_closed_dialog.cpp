// What a closed box or dialog leaves the main window: its paint, by the flag DGROUP:0x8f64 and the paint
// routine seg2:0x970 (src/shell/repaint_flag.h) with the accepted commands of seg10:0x82a2
// (src/dialogs/rules.h), and the hold of the input path (src/shell/input_gate.h).
#include <initializer_list>

#include "dialogs/rules.h"
#include "doctest.h"
#include "shell/input_gate.h"
#include "shell/repaint_flag.h"

using namespace is::shell;
namespace dlg = is::dialogs;

namespace {

// The main window as far as its paints go. A repaint draws the screen and seeds rand().
struct Window final : PaintAfterClose {
    int state = kWave;
    int phase = 0;
    RepaintFlag flag;
    int repaints = 0;
    int posted = 0, presents = 0, validations = 0;

    Window(int s, bool set, int intro_phase = 0) : state(s), phase(intro_phase) { flag.set(set); }
    void paint() { (void)repaint(); }
    void post_repaint() override { ++posted; }
    bool repaint() override {
        const bool draws = flag.paint(state, phase);
        if (draws) ++repaints;
        return draws;
    }
    void present() override { ++presents; }
    void validate() override { ++validations; }
    // A dialog of command `cmd` closes: what the program does before the call of the dialog returns, the
    // command's tail, and then the messages that wait.
    void close(int cmd, int result) {
        paint_after_close({true, true, true, state}, *this);
        if (dlg::takes_accepted_block(cmd, result)) flag.clear();
        for (; posted > 0; --posted) paint();
    }
};

struct Row {
    int state = 0, phase = 0;
    bool set = false;  // DGROUP:0x8f64 before
    int repaints = 0;  // of the close
    bool set_after = false;
};

void check_rows(int cmd, int result, std::initializer_list<Row> rows) {
    for (const Row& r : rows) {
        CAPTURE(r.state);
        CAPTURE(r.phase);
        CAPTURE(r.set);
        Window w(r.state, r.set, r.phase);
        w.close(cmd, result);
        CHECK(w.repaints == r.repaints);
        CHECK(w.flag.is_set() == r.set_after);
    }
}

constexpr int kCancel = 0, kOk = 1;

}  // namespace

TEST_CASE("closed dialog: a cancelled one repaints unless DGROUP:0x8f64 left its paint out [BYTES seg2:0x97a-0x9b7]") {
    // clang-format off
    check_rows(dlg::kCmdAbort, kCancel, {
        {kWave, 0, true, 1, true},       {kWave, 0, false, 0, true},
        {kHelp, 0, true, 1, true},       {kHelp, 0, false, 0, true},
        {kIntro, 0, true, 1, true},      {kIntro, 0, false, 0, true},
        {kIntro, 3, false, 0, true},     {kIntro, 6, false, 0, true},
        {kDebriefing, 0, true, 1, true}, {kDebriefing, 0, false, 0, true},
        {kBriefing, 0, true, 1, true},   {kBriefing, 0, false, 0, true},
        {kGameOver, 0, true, 1, true},   {kGameOver, 0, false, 0, true},
        {kHighScores, 0, true, 1, true}, {kHighScores, 0, false, 0, true},
        {kEnding, 0, true, 1, true},     {kEnding, 0, false, 0, true},
        // the title's phases 4 and 5 and the states 6 and 8 leave no paint out
        {kIntro, 4, false, 1, true},     {kIntro, 5, false, 1, true},
        {kAmbulance, 0, false, 1, true}, {kJustice, 0, false, 1, true},
    });
    // clang-format on
}

TEST_CASE("closed dialog: one paint and no more, at once or by one message [BYTES seg2:0x7b5-0x7dc]") {
    for (int state = kIntro; state < kStateCount; ++state)
        for (const bool set : {false, true}) {
            CAPTURE(state);
            CAPTURE(set);
            Window w(state, set, 4);
            paint_after_close({true, true, true, state}, w);
            const bool at_once = state == 1 || state == 7;
            CHECK(w.posted == (at_once ? 0 : 1));
            CHECK(w.validations == (at_once ? 1 : 0));
            // At once the picture comes to the window either way: drawn again, or as it stands.
            CHECK(w.repaints == (at_once && set ? 1 : 0));
            CHECK(w.presents == (at_once && !set ? 1 : 0));
        }
}

TEST_CASE("closed dialog: no paint for another window's box, before the first timer, or minimised [BYTES seg2:0x7ac-0x7b3]") {
    for (int state = kIntro; state < kStateCount; ++state)
        for (const WindowAtClose& at : {WindowAtClose{false, true, true, state}, WindowAtClose{true, false, true, state},
                                        WindowAtClose{true, true, false, state}}) {
            CAPTURE(state);
            Window w(state, true);
            paint_after_close(at, w);
            CHECK(w.posted + w.repaints + w.presents + w.validations == 0);
        }
}

TEST_CASE("closed dialog: an accepted one repaints first in a wave, and elsewhere not at all [BYTES seg10:0x844a]") {
    // clang-format off
    check_rows(dlg::kCmdAbort, kOk, {
        // the paint has run when the flag is cleared: the next one is left out
        {kWave, 0, true, 1, false},      {kWave, 0, false, 0, false},
        {kHelp, 0, true, 1, false},      {kHelp, 0, false, 0, false},
        // the posted 0x978 comes after the flag was cleared and only sets it again
        {kIntro, 0, true, 0, true},      {kIntro, 6, true, 0, true},
        {kDebriefing, 0, true, 0, true}, {kBriefing, 0, true, 0, true},
        {kGameOver, 0, true, 0, true},   {kHighScores, 0, true, 0, true},
        {kEnding, 0, true, 0, true},
        // but in the states and phases that leave none out
        {kIntro, 4, true, 1, true},      {kIntro, 5, true, 1, true},
        {kAmbulance, 0, true, 1, true},  {kJustice, 0, true, 1, true},
    });
    // clang-format on
}

TEST_CASE("closed dialog: Save Game after an accepted abort finds the paint left out [BYTES seg10:0x844a seg2:0x9b7]") {
    Window w(kWave, true);
    w.close(dlg::kCmdAbort, dlg::kExitSave);
    CHECK(w.repaints == 1);
    w.close(dlg::kCmdSaveGame, kCancel);  // seg10:0x8568 has no tail of its own on the flag
    CHECK(w.repaints == 1);
    CHECK(w.flag.is_set());
    w.paint();
    CHECK(w.repaints == 2);
}

TEST_CASE("closed dialog: the exit dialog and the ship body's leave the flag alone, whatever the result [BYTES seg10:0x840c-0x8426]") {
    for (const int cmd : {dlg::kCmdExit, dlg::kCmdAmbulance, dlg::kCmdBenefits})
        for (const int result : {0, 1, dlg::kExitSave}) {
            CAPTURE(cmd);
            CAPTURE(result);
            CHECK_FALSE(dlg::takes_accepted_block(cmd, result));
            Window w(kWave, true);
            w.close(cmd, result);
            CHECK(w.repaints == 1);
            CHECK(w.flag.is_set());
        }
    for (const int cmd : {dlg::kCmdGameStart, dlg::kCmdNewDemo, dlg::kCmdAbort, dlg::kCmdOrder, dlg::kCmdImportant,
                          dlg::kCmdPlusPack}) {
        CAPTURE(cmd);
        CHECK(dlg::takes_accepted_block(cmd, 1));
        CHECK(dlg::takes_accepted_block(cmd, dlg::kExitSave));
        CHECK_FALSE(dlg::takes_accepted_block(cmd, 0));
    }
}

TEST_CASE("closed dialog: the paints between the closes [BYTES seg11:0x3e57 seg11:0x3e5f seg2:0xb61]") {
    Window w(kWave, true);
    w.paint();
    w.paint();
    CHECK(w.repaints == 2);  // a repaint leaves the flag set
    w.flag.set(false);       // a wave has begun whose watch windows stand already
    w.paint();
    CHECK(w.repaints == 2);
    w.paint();
    CHECK(w.repaints == 3);
    CHECK_FALSE(RepaintFlag().is_set());  // the program starts with the word 0
}

TEST_CASE("closed dialog: WM_PAINT runs the repaint itself in the states 1 and 7 alone [BYTES seg2:0x7b5-0x7c1]") {
    for (int state = kIntro; state < kStateCount; ++state) CHECK(paints_at_once(state) == (state == 1 || state == 7));
}

TEST_CASE("input gate: a dialog's 500 ms end with the first pass that has reached them [BYTES seg2:0x758-0x761]") {
    InputGate g;
    g.calibrated = g.running = true;
    g.held_until = input_held_until(10'000);
    CHECK(g.held_until == 10'500);
    g.frame = 9'990;  // the pass before the dialog
    CHECK_FALSE(input_passes(g));
    g.frame = 10'499;
    CHECK_FALSE(input_passes(g));
    g.frame = 10'500;  // equal passes
    CHECK(input_passes(g));
    g.frame = 20'000;
    CHECK(input_passes(g));
}

TEST_CASE("input gate: the times compare unsigned, and the hold wraps with the clock [BYTES seg2:0x75c-0x761 seg10:0x83fb-0x8404]") {
    InputGate g;
    g.calibrated = g.running = true;
    g.held_until = 0x80000001u;
    g.frame = 0x7fffffffu;
    CHECK_FALSE(input_passes(g));
    g.frame = 0x80000001u;
    CHECK(input_passes(g));
    CHECK(input_held_until(0xffffff00u) == 0xf4u);
    g.held_until = input_held_until(0xffffff00u);
    g.frame = 0xffffff00u;
    CHECK(input_passes(g));  // the original's compare, too, lets go of the hold there
}

TEST_CASE("input gate: before the measurement and in a pause no input passes, whatever the time [BYTES seg2:0x74a-0x756]") {
    InputGate g;
    g.frame = 1000;
    CHECK_FALSE(input_passes(g));
    g.calibrated = true;
    CHECK_FALSE(input_passes(g));
    g.running = true;
    CHECK(input_passes(g));
    g.calibrated = false;
    CHECK_FALSE(input_passes(g));
}
