#include "hud/program.h"

#include <utility>

namespace is::hud {

void ProgramHud::bind_messages(std::function<void(int, int, int, int)> dispatch, std::function<void(int)> switch_mode) {
    post = std::move(dispatch);
    mode = std::move(switch_mode);
}

void ProgramHud::post_message(int recipient, int pool, int rec, int code) {
    if (post) post(recipient, pool, rec, code);
}

void ProgramHud::switch_info_mode(int info_mode) {
    if (mode) mode(info_mode);
}

void ProgramHud::bind_program(Hud* program_hud, std::function<void(int)> set_pos, std::function<void()> close_hud) {
    hud = program_hud;
    scroll_pos = std::move(set_pos);
    close_windows = std::move(close_hud);
}

// seg9:0x60bc's HUD part: seg3:0x45a(2) picks the first icon target, then DGROUP:0xa76 = 2
// (shell.md "Game-start dialogs", world.md "Retarget"; M3 s3 fixer) [BYTES seg9:0x64ac
// seg9:0x64ae seg9:0x64c2] [ORACLE wave-0001: BRAVO.EXE "Icon 1" at wave start]. seg8:0x4d94
// before it is not ported [OPEN seg8:0x4d94].
void ProgramHud::wave_start() {
    if (!hud) return;
    hud->info().select_target(2);
    hud->info().set_mode(kModeTarget);
}

void ProgramHud::vscroll(int code, int pos) {
    if (links.vscroll) links.vscroll(code, pos);
}

void ProgramHud::set_scroll_pos(int pos) {
    if (scroll_pos) scroll_pos(pos);
}

void ProgramHud::close() {
    if (close_windows) close_windows();
}

}  // namespace is::hud
