// What the system does when the program fails: as it comes, a fault or an assertion may open a box, or
// offer a debugger, and wait for a click. Win32 only.
#pragma once

#ifdef _WIN32

namespace is::platform {

// From now on the process ends at once, with its exit code: 3 for abort() (an assertion of the
// standard library), the exception's code for a fault. For a run that nobody watches.
void end_without_crash_boxes();

}  // namespace is::platform
#endif
