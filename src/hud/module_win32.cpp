// The construction and the end of HudModule (module_win32.h), and its parts' accessors. Win32 only:
// the host build compiles this file empty.
#ifdef _WIN32
#include "hud/module_win32.h"

#include <utility>

#include "app/app.h"
#include "base/make_zeroed.h"
#include "hud/hud_screen_win32.h"
#include "hud/icon_column_state_win32.h"
#include "hud/program_win32.h"
#include "hud/visit_program_win32.h"
#include "hud/watch_windows_win32.h"
#include "hud/wave_drawing_win32.h"

namespace is::hud {

HudModule::HudModule()
    : program(base::make_zeroed<ProgramHud>()),
      screen(base::make_zeroed<HudScreen>()),
      wave(base::make_zeroed<WaveDrawing>()),
      visit(base::make_zeroed<VisitProgram>()),
      icon_column(base::make_zeroed<IconColumn>()),
      watch(base::make_zeroed<WatchWindows>()) {}

HudModule::~HudModule() = default;

HudScreen& hud_screen() { return *app::g.hud_module->screen; }
WaveDrawing& wave_drawing() { return *app::g.hud_module->wave; }
VisitProgram& visit_program() { return *app::g.hud_module->visit; }
IconColumn& icon_column() { return *app::g.hud_module->icon_column; }
WatchWindows& watch_windows_state() { return *app::g.hud_module->watch; }

// ---- program_win32.h's free functions, on the program's part

namespace {
ProgramHud& program_hud() { return *app::g.hud_module->program; }
}  // namespace

Links& links() { return program_hud().links; }
Hud* hud() { return program_hud().hud; }
void wave_start() { program_hud().wave_start(); }
void vscroll(int code, int pos) { program_hud().vscroll(code, pos); }
void set_scroll_pos(int pos) { program_hud().set_scroll_pos(pos); }
void close() { program_hud().close(); }
void post_message(int recipient, int pool, int rec, int code) { program_hud().post_message(recipient, pool, rec, code); }
void switch_info_mode(int mode) { program_hud().switch_info_mode(mode); }
void bind_messages(std::function<void(int, int, int, int)> post, std::function<void(int)> mode) {
    program_hud().bind_messages(std::move(post), std::move(mode));
}
void bind_program(Hud* hud, std::function<void(int)> scroll_pos, std::function<void()> close) {
    program_hud().bind_program(hud, std::move(scroll_pos), std::move(close));
}

}  // namespace is::hud
#endif
