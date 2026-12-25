// The RACE and DUEL boxes: the window side (boxes.h has the control table, the geometry and the
// INI selection), in boxes_win32.cpp. nav_win32.cpp reaches it through Parts from WM_CREATE,
// WM_SIZE and the selection handler. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <functional>
#include <string>

#include "nav/boxes.h"

namespace is::nav {

// ---- the window side (boxes_win32.cpp)

// seg6:0x23d4's part for the boxes, after the two list boxes: creates the RACE and DUEL group
// boxes (WM_SETFONT font, lParam 1), measures DGROUP:0x94b8 with GetTextExtentPoint32 of "Test"
// in `font`, creates the seven combos (WM_SETFONT font, lParam 0), adds their strings from
// `lang` (ENG_LANG.DLL, cp1252, cut to 39 bytes) and selects initial_index(). Returns
// DGROUP:0x94b8, which place_boxes() needs. The CTL3D subclass call after each control
// (seg2:0x1a7a) does nothing in the port, as for the other children (nav_win32.cpp).
int create_boxes(HWND nav, HINSTANCE instance, HFONT font,
                 const std::function<std::string(int)>& lang, const settings::IniFile* ini);
// WM_SIZE: moves the nine controls to size_box().
void place_boxes(HWND nav, int cw, int ch, int ext);
// seg6:0x2dba(kind).
void show_boxes(HWND nav, BoxKind kind);
// Enter's CB_GETCURSEL of the seven combos.
BoxValues read_boxes(HWND nav);

}  // namespace is::nav
#endif
