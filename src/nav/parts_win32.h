// Enter, the boxes and the demo pilot plugged into the IS_NAV window (enter.h, nav_win32.h Parts),
// in parts_win32.cpp. Win32 only.
#pragma once

#ifdef _WIN32
#include <memory>
#include <string>

#include "nav/enter.h"

namespace is::nav {

class NavWindow;    // nav_win32.h
class PilotTarget;  // pilot.h

// The boxes, Enter and the demo pilot of one NavWindow, and what they keep between its openings.
// App holds one (app.h), made by App::make_parts() after the window it refers to and alive to the
// program's end; a test makes its own. The window's Parts hold its address, so it is neither
// copied nor moved.
class EnterParts {
public:
    explicit EnterParts(NavWindow& nav);
    ~EnterParts();
    EnterParts(const EnterParts&) = delete;
    EnterParts& operator=(const EnterParts&) = delete;

    // Plugs the boxes, Enter and the demo pilot into the window (NavWindow::set_parts and
    // set_pilot_target):
    //   - Parts::create_boxes, layout_boxes and show_box: boxes_win32.h create_boxes, place_boxes
    //     and show_boxes;
    //   - Parts::enter: check() on NavWindow::directory() with read_boxes(), the state kept here,
    //     then EnterHost::handover and NavWindow::accept(handover.directory);
    //   - Parts::initial: DGROUP:0x94e and DGROUP:0x950 from the initial selection (0 unless a
    //     DEMO or PLAY command line set them), so every fill clears them as seg6:0x37ca does;
    //   - Parts::demo_pilot(1): pilot_open(now, tick); the state-0 frame calls pilot_frame(tick).
    void install(const EnterHost& host);
    // The state Enter keeps (DGROUP:0xe32 and the hand-over globals).
    EnterState& state() { return state_; }

private:
    void log(const std::string& s);
    int enter_part();

    NavWindow& nav_;
    EnterHost host_;
    EnterState state_;
    int box_extent_ = 0;                   // DGROUP:0x94b8
    std::unique_ptr<PilotTarget> target_;  // the window as the demo pilot sees it
};

}  // namespace is::nav
#endif
