// Keeps the system's own message loops away from a thread. DefWindowProc runs one for some commands
// of a window's system menu, whichever window of the program the command reaches: the menu that Alt or
// F10 opens, moving a window and sizing it; and for a right button that goes up over a caption, whose
// menu it opens. It ends by the user's hand alone, so a debug run, which has no user, would stand still
// in it (ADR 0018 decision 6). Win32 only.
#pragma once

#ifdef _WIN32
#include "platform/handles_win32.h"

namespace is::platform {

// While it lives, SC_KEYMENU, SC_MOUSEMENU, SC_MOVE and SC_SIZE do nothing in any window of the thread
// that called refuse(), and no menu opens there: TrackPopupMenu fails at once.
class NoSystemLoops {
public:
    // False when the system sets no hook.
    bool refuse();

private:
    UniqueHook hook_;
};

}  // namespace is::platform
#endif
