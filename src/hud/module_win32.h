// What src/hud keeps for the program's whole run, one part per window or subject. App holds one
// HudModule (app.h). Win32 only.
#pragma once

#ifdef _WIN32
#include <memory>

namespace is::hud {

struct ProgramHud;
struct HudScreen;
struct WaveDrawing;
struct VisitProgram;
struct IconColumn;
struct WatchWindows;

// Made by App::make_parts() and alive to the program's end; no part is ever empty, reset or
// replaced. It holds pointers only, so its constructor can leave no value unset. What they point to
// has no constructor written by hand: only then does std::make_unique<T>() zero the object before
// its initialisers run, as a static object is.
struct HudModule {
    HudModule();
    ~HudModule();

    std::unique_ptr<ProgramHud> program;      // links(), hud(), post_message() ... (program.h)
    std::unique_ptr<HudScreen> screen;        // hud_screen() (hud_screen_win32.h)
    std::unique_ptr<WaveDrawing> wave;        // wave_drawing() (wave_drawing_win32.h)
    std::unique_ptr<VisitProgram> visit;      // visit_program() (visit_program_win32.h)
    std::unique_ptr<IconColumn> icon_column;  // icon_column() (icon_column_state_win32.h)
    std::unique_ptr<WatchWindows> watch;      // watch_windows_state() (watch_windows_win32.h)
};

}  // namespace is::hud
#endif
