// What the wave's drawing side (wave_win32.cpp) keeps for the program's whole run. Win32 only.
#pragma once

#ifdef _WIN32

namespace is::hud {

// HudModule::wave. No constructor written by hand (module_win32.h).
struct WaveDrawing {};
WaveDrawing& wave_drawing();

}  // namespace is::hud
#endif
