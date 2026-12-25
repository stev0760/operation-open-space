// The Ambulance Options and Sell dialogs themselves; their rules are ambulance_options.h. Win32
// only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include "dialogs/ambulance_options.h"
#include "dialogs/dialogs_win32.h"

namespace is::dialogs {

// The dialog's program side: the shop's environment and the HUD font.
struct AmbulanceEnv {
    Env env;              // instance, owner DGROUP:0x16, store, strings, sound, todo, dialogs
    ShopEnv* shop = nullptr;
    // DGROUP:0x90fe, borrowed from the program (app::g.font, deleted at step 9 of the
    // teardown); the controls get it through WM_SETFONT while the modal dialog runs.
    HFONT font = nullptr;
};

// DialogBox(DGROUP:0x9212, 0xc2, DGROUP:0x16, seg16:0x4104): the Options dialog, modal; its
// result is ignored by the visit (verified claim 28) [BYTES seg16:0x1339-0x1344].
int run_ambulance_options(AmbulanceEnv& a);
// The same dialog modeless, for the tests; close_ambulance_options() destroys it.
HWND open_ambulance_options(AmbulanceEnv& a);
void close_ambulance_options();

}  // namespace is::dialogs
#endif
