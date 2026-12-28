// What the ambulance visit's hooks (visit_hooks.cpp) keep for the program's whole run. Win32 only.
#pragma once

#ifdef _WIN32
#include <functional>
#include <memory>

#include "desk/desk.h"
#include "desk/gdi_desk.h"
#include "hud/visit_win32.h"
#include "world/purchases.h"
#include "world/visit.h"

namespace is::app {
struct App;
}
namespace is::dialogs {
struct AmbulanceEnv;
}

namespace is::hud {

// The makers of the hosts and of the launch's canvas (visit_hooks.cpp).
std::unique_ptr<world::VisitHost> make_visit_host();
std::unique_ptr<desk::Host> make_visit_desk_host();
desk::GdiDesk make_visit_desk_canvas();

// HudModule::visit. No constructor written by hand (module_win32.h).
struct VisitProgram {
    std::unique_ptr<world::WorldPurchaseHost> purchase_host;  // on the World; install_visit makes it
    std::unique_ptr<VisitGdi> screen;                         // install_visit makes it
    std::unique_ptr<world::VisitHost> host = make_visit_host();
    // The visit's desk machine (seg15:0xcb0 / seg15:0x10be in state 6) on its own canvas over the
    // program's surface, as the desk scene's (src/desk/hooks.cpp). The canvas reads the visit's ship
    // and pad images DGROUP:0x92b0, DGROUP:0x92b2 and DGROUP:0x92a8 (VisitGdi::launch_pictures; the
    // PAD track's Canvas::visit_ship and Canvas::pad_dc), and seg15:0x2a08's branch A from INI
    // MainShip (desk/hooks.h Program::ships) when the visit has no ship image [DESIGN] (M4 s6 PAD,
    // binding 6).
    std::unique_ptr<desk::Host> desk_host = make_visit_desk_host();
    desk::GdiDesk desk_canvas = make_visit_desk_canvas();
    desk::Desk desk{desk_canvas, *desk_host};
    // The Ambulance Options dialog: install_dialog_hooks (src/dialogs/hooks.cpp) fills it with
    // dialogs::run_ambulance_options (ishud does not link isdialogs, which the link order puts
    // first) [DESIGN].
    std::function<int(dialogs::AmbulanceEnv&)> options_dialog;
};
VisitProgram& visit_program();

// The hooks of state 6 and the slots of the visit and the ambulance; install_hud_hooks calls it.
void install_visit(app::App& app);

}  // namespace is::hud
#endif
