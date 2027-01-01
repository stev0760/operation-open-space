// What the game-start flow hands the briefing (Win32 side of src/briefing). The Navigation
// window's Enter (seg6:0x301a) stores the selected directory in DGROUP:0x38c8 before it
// requests state 1; the save loader sets the wave DGROUP:0x91f8. Until those exist, the
// briefing takes the INI Drive root and wave 0. Program is what src/briefing keeps for the
// program's whole run. Win32 only.
#pragma once

#ifdef _WIN32
#include <functional>
#include <memory>
#include <string>

#include "briefing/briefing.h"
#include "briefing/debriefing.h"
#include "briefing/gdi_canvas.h"

namespace is::briefing {

// DGROUP:0x38c8: the directory the next wave enters, as the original writes it ("D:\GAMES\",
// cp1252, with a trailing backslash). Empty clears the selection.
void set_selection(const std::string& dos_path);
// DGROUP:0x92e8 (Demon's Gate), DGROUP:0x94e (race) and DGROUP:0x950 (duel) as the Navigation
// window's Enter left them (src/nav/enter.h Handover); the briefing entry picks its text by
// them (text_resource, seg9:0x5ee7-0x5f46). All 0 for an ordinary directory.
void set_handover(int demons_gate, int race, int duel);
// DGROUP:0x91f8 before the next briefing entry (0 for a new game).
void set_wave(int wave);
int wave();

// State 5, GAME OVER's high scores (seg6:0x5d58, seg6:0x5f7a, seg6:0x626c): the score list, the
// .ded save and the table are the saved game's (src/dialogs/save_game.h); the program binds them
// here (install_dialog_hooks). Unset, the entry plays track 5 by score alone and logs.
struct HighScoreLinks {
    // seg6:0x6576 with the table block: DGROUP:0x93a2, the running game's rank, afterwards.
    std::function<int()> build_list;
    // seg6:0x5d58 steps 7 to 9: the .ded save seg6:0x885c(1, 1) unless from state 9, the
    // deadline DGROUP:0x6b00 and the first seg6:0x5f7a(1).
    std::function<void(bool from_ending)> after_music;
    // seg6:0x5f7a(first): the tick's (first = 0) and the repaint's (first = 1).
    std::function<void(bool first)> frame;
    // seg6:0x626c: the list and the table freed (the shell's save_scores hook).
    std::function<void()> free;
};
HighScoreLinks& high_score_links();

// App holds one Program (app.h), made by App::make_parts() and alive to the program's end. No
// constructor written by hand (base/make_zeroed.h).
struct Program {
    // Made by install_briefing_hooks; the machines refer to the host and the canvas above them.
    std::unique_ptr<Host> host;
    std::unique_ptr<GdiCanvas> canvas;
    std::unique_ptr<Briefing> briefing;
    std::unique_ptr<Debriefing> debriefing;  // state 2
    std::string selection;  // DGROUP:0x38c8 as the game-start flow set it (set_selection)
    WaveFlags handover;     // DGROUP:0x92e8, 0x94e, 0x950 as Navigation's Enter set them
    bool handoff = false;   // state 3 is live: the next state-1 entry is seg9:0x60bc
    int logged_phase = -1;  // the phase of the log's last line
    HighScoreLinks high_scores;     // high_score_links()
    // seg3:0x1542(caps, pool, rec, buf, mode), an object's name with its article, for the debriefing's lines
    // about ships; src/hud fills it (hud/watch.h program_object_name). Empty: the ships have no names.
    std::function<std::string(int caps, int pool, int rec, int mode)> object_name;
    bool test_start_asked = false;  // IS_TEST_BRIEFING has requested its state 1
};

}  // namespace is::briefing
#endif
