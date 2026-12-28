// What src/desk keeps for the program's whole run (hooks.cpp). Win32 only.
#pragma once

#ifdef _WIN32
#include <memory>

#include "desk/desk.h"
#include "desk/gdi_desk.h"
#include "intro/intro.h"

namespace is::desk {

// App holds one Program (app.h), made by App::make_parts() and alive to the program's end. It has
// no constructor written by hand: only then does std::make_unique<Program>() zero the object
// before its initialisers run, as a static object is.
struct Program {
    // The program's MainShip lookup (hooks.cpp ship_art), which install_desk_hooks fills, for the
    // visit's launch canvas and seg15:0x4c76's new body (src/hud/visit_hooks.cpp) [DESIGN: the slot
    // stands for the far call across the port's libraries].
    ShipSource ships;
    // The desk scene of state 0 phase 6, made by install_desk_hooks; the scene refers to the two
    // above it, and the intro to the scene.
    std::unique_ptr<Host> host;
    std::unique_ptr<GdiDesk> canvas;
    std::unique_ptr<intro::DeskScene> scene;
};

}  // namespace is::desk
#endif
