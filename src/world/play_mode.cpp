// The switches of the play mode that are not the virus's or the shift's (play_mode.h).
#include "world/play_mode.h"

#include "world/shift.h"
#include "world/world.h"

namespace is::world {

void toggle_play_mode(World& w, PlayModeHost& h) {
    if (computer_flies(w.play_mode)) {
        w.play_mode = PlayMode::kAction;  // [BYTES seg11:0x6d6c-0x6d79]
    } else if (w.kind != kRaceWave && w.handover.demons_gate == 0 && h.confirm_command_mode()) {
        w.play_mode = PlayMode::kCommand;  // [BYTES seg11:0x6d7b-0x6d92]
        w.command_line.clear();            // lstrcpy of the empty string DGROUP:0x1110 [BYTES seg11:0x6d98-0x6da0]
        h.rebuild_command_line();          // [BYTES seg11:0x6da5-0x6da9]
    }
    h.request_relayout();                       // [BYTES seg11:0x6dae]
    shift_words(w).saved_mode = w.play_mode;    // [BYTES seg11:0x6db4-0x6db7]
    h.post_menu_reload();                       // [BYTES seg11:0x6dba-0x6dc1]
}

void briefing_play_mode(World& w) {
    if (w.player_game == 0) return;
    if (w.kind == kRaceWave || w.handover.demons_gate != 0) {
        w.play_mode = PlayMode::kAction;
    }
}

}  // namespace is::world
