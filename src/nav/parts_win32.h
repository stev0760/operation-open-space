// Enter, the boxes and the demo pilot plugged into the IS_NAV window (enter.h, nav_win32.h Parts),
// in parts_win32.cpp. Win32 only.
#pragma once

#ifdef _WIN32
#include "nav/enter.h"

namespace is::nav {

// Plugs the boxes, Enter and the demo pilot into the window (nav_win32.h set_parts and
// set_pilot_target), in src/nav/parts_win32.cpp:
//   - Parts::create_boxes, layout_boxes and show_box: boxes_win32.h create_boxes, place_boxes and
//     show_boxes;
//   - Parts::enter: check() on nav::directory() with read_boxes(), the state kept here, then
//     EnterHost::handover and nav::accept(handover.directory);
//   - Parts::initial: DGROUP:0x94e and DGROUP:0x950 from the initial selection (0 unless a
//     DEMO or PLAY command line set them), so every fill clears them as seg6:0x37ca does;
//   - Parts::demo_pilot(1): pilot_open(now, tick); the state-0 frame calls pilot_frame(tick).
void install_parts(const EnterHost& host);
// The state Enter keeps (DGROUP:0xe32 and the hand-over globals).
EnterState& enter_state();

}  // namespace is::nav
#endif
