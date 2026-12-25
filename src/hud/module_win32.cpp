// The construction and the end of HudModule (module_win32.h), and its parts' accessors. Win32 only:
// the host build compiles this file empty.
#ifdef _WIN32
#include "hud/module_win32.h"

#include "app/app.h"
#include "hud/hud_screen_win32.h"
#include "hud/icon_column_state_win32.h"
#include "hud/visit_program_win32.h"
#include "hud/watch_windows_win32.h"
#include "hud/wave_drawing_win32.h"

namespace is::hud {

HudModule::HudModule()
    : screen(std::make_unique<HudScreen>()),
      wave(std::make_unique<WaveDrawing>()),
      visit(std::make_unique<VisitProgram>()),
      icon_column(std::make_unique<IconColumn>()),
      watch(std::make_unique<WatchWindows>()) {}

HudModule::~HudModule() = default;

HudScreen& hud_screen() { return *app::g.hud_module->screen; }
WaveDrawing& wave_drawing() { return *app::g.hud_module->wave; }
VisitProgram& visit_program() { return *app::g.hud_module->visit; }
IconColumn& icon_column() { return *app::g.hud_module->icon_column; }
WatchWindows& watch_windows_state() { return *app::g.hud_module->watch; }

}  // namespace is::hud
#endif
