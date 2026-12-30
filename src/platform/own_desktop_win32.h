// A desktop of the program's own (CreateDesktop): its windows live there as anywhere else and nobody
// sees them. They are painted, activated and sent messages as always, no input of the user reaches
// them, and the user's own windows keep the foreground. For a debug run without --window (ADR 0018
// decision 7). Win32 only.
#pragma once

#ifdef _WIN32
#include "platform/handles_win32.h"

namespace is::platform {

class OwnDesktop {
public:
    OwnDesktop() = default;
    // Moves the thread back when it still can (it holds no window), so that the desktop closes; else
    // the desktop goes with the process. Runs on the thread that entered.
    ~OwnDesktop();
    OwnDesktop(const OwnDesktop&) = delete;
    OwnDesktop& operator=(const OwnDesktop&) = delete;

    // Makes the desktop and moves the calling thread there. The thread must hold no hook and no
    // window yet, a hidden one of the system's (COM's) included. False, with the thread where it was, when the
    // system refuses. Once it is entered, another call does nothing.
    bool enter();

private:
    HDESK before_ = nullptr;  // the desktop the thread came from: the process's own, borrowed
    UniqueDesktop desktop_;
};

}  // namespace is::platform
#endif
