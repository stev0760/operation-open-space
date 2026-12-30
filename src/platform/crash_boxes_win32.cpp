#ifdef _WIN32
#include "platform/crash_boxes_win32.h"

#include <windows.h>

#include <cstdlib>

namespace is::platform {

void end_without_crash_boxes() {
    SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
}

}  // namespace is::platform
#endif
