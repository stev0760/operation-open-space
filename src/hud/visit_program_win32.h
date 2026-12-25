// What the ambulance visit's hooks (hooks.cpp) keep for the program's whole run. Win32 only.
#pragma once

#ifdef _WIN32

namespace is::hud {

// HudModule::visit. No constructor written by hand (module_win32.h).
struct VisitProgram {};
VisitProgram& visit_program();

}  // namespace is::hud
#endif
