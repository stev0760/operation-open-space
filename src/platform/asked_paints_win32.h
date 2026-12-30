// When a debug run's windows paint (ADR 0018 decision 5). WM_PAINT is logic in this game: the main
// window's seeds the generator and the watch windows' draw from it. The system sends it for whatever its
// display uncovers, so that it hangs on the display's size and on the system. A debug run's windows
// therefore paint when the program asks, or gives a window its size or shows it, and then whatever the
// display is; a WM_PAINT of the system's own only shows the picture again. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <vector>

namespace is::platform {

class AskedPaints {
public:
    // The window is to paint; `erased`: its client is made blank first. Several asks before the paint are
    // one.
    void ask(HWND window, bool erased = false);
    // For the window's procedure, with every message: a window that is shown or takes another size is to
    // paint its whole client, erased, as the system has it for a class with CS_HREDRAW and CS_VREDRAW.
    void follow(HWND window, UINT msg, WPARAM wparam, LPARAM lparam);
    // Sends WM_PAINT to one of the windows that were asked: those over `base` first, the last asked
    // before the others, which is the system's order from the top of the windows down. A window that is
    // hidden, minimized or gone by now has no paint. False when no window is left.
    bool deliver(HWND base);
    // For the window's procedure: the WM_PAINT in hand is one that was asked for, and whether it erases.
    bool painting(HWND window) const { return window == painting_; }
    bool erases(HWND window) const;
    // The paint begins (BeginPaint): what was asked for until now is done with it, what is asked for from
    // now on is another paint.
    void begin(HWND window);

private:
    struct Asked {
        HWND window = nullptr;
        bool erased = false;
    };
    struct Sized {
        HWND window = nullptr;
        LPARAM client = 0;  // as its last WM_SIZE has it; 0 while it is minimized
    };
    std::vector<Asked> asked_;  // in the order of the asking
    std::vector<Sized> sized_;  // the windows that live
    HWND painting_ = nullptr;
    bool begun_ = false;  // the paint in hand
};

}  // namespace is::platform
#endif
