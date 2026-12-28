// What src/hall keeps for the program's whole run (hooks.cpp). Win32 only.
#pragma once

#ifdef _WIN32
#include <functional>
#include <memory>

#include "app/todo_once.h"
#include "gfx/launch_ship.h"
#include "hall/hall.h"
#include "hall/hall_gdi.h"

namespace is::hall {

// App holds one Program (app.h), made by App::make_parts() and alive to the program's end. It has
// no constructor written by hand: only then does std::make_unique<Program>() zero the object
// before its initialisers run, as a static object is.
struct Program {
    // seg15:0x20ca's inputs for the player's ship, as the visit's (src/hud/visit_hooks.cpp
    // visit_ship_look fills this slot: binding request) [DESIGN: the slot stands for the far call
    // across the port's libraries]; empty: no ship.
    std::function<gfx::VisitShipArt()> ship_look;
    app::TodoOncePerSite todos;
    // State 8, made by install_hall_hooks; the Hall refers to the two above it and to the World.
    std::unique_ptr<HallGdi> screen;
    std::unique_ptr<Host> host;
    std::unique_ptr<Hall> hall;
};

}  // namespace is::hall
#endif
