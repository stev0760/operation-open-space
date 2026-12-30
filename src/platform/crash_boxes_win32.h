// What the system does when the program fails: as it comes, a fault or an assertion may open a box, or
// offer a debugger, and wait for a click. Win32 only.
#pragma once

#ifdef _WIN32
#include <string>

namespace is::platform {

// From now on the process ends at once, with its exit code: 3 for abort() (an assertion of the
// standard library), the exception's code for a fault. For a run that nobody watches.
void end_without_crash_boxes();

// The program's own functions that are being called, the innermost first, by the address each goes on
// at: " 0x140001234 0x14000abcd". addr2line gives their names and lines.
std::string program_callers();

}  // namespace is::platform
#endif
