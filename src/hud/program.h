// The program's HUD (src/hud/hooks.cpp): the one Hud on the surface, the scrollbar, and the slots through which the other modules hand the HUD their data and calls.
// The repaint hook of states 1 and 7, the HUD's part of the state-1 entry (seg11:0x0), the
// panels' flush after each wave frame and seg11:0x2f0 at the end of the wave states are
// installed by install_hud_hooks (src/app/app.h). Portable; the layer reaches the program's one HUD
// through the free functions of program_win32.h.
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "hud/host.h"
#include "hud/hud.h"

namespace is::hud {

// What other modules provide. For an empty slot its reader in the program's hosts (hud_host_win32.cpp,
// message_host_win32.cpp) answers, from the World where the World holds the word.
struct Links {
    // The wave's flags (the set-up's and the world's).
    std::function<bool()> race;        // DGROUP:0x94e
    std::function<bool()> inner_demon;  // DGROUP:0x9130
    std::function<bool()> autopilot;   // DGROUP:0x951a
    std::function<int()> player;       // DGROUP:0x9646
    std::function<int()> ship_pool;    // DGROUP:0x9324
    std::function<int()> served_ship;  // DGROUP:0x952e
    std::function<int()> amb_state;    // DGROUP:0x9e49
    std::function<bool()> blink;       // DGROUP:0x93fe
    // The panels' data.
    std::function<std::uint32_t()> score;       // DGROUP:0x1e58
    std::function<bool()> score_alt;            // DGROUP:0x951c
    std::function<bool()> god_mode;             // DGROUP:0x104c
    std::function<ShipView(int)> ship;
    std::function<WeaponView()> weapon;
    std::function<void(int, int)> message;      // seg3:0x6ec(ship, 7, 0, id)
    // The target and message displays.
    std::function<std::string()> target_title, target_name, target_affiliation, message_sender, message_line1,
        message_line2;  // DGROUP:0x9628, 0x8718, 0x960a, 0x8740, 0x8768, 0x87b8
    std::function<bool(int, int, CellInputs&)> cell;  // seg13:0x5a6a's record fields
    // seg11:0x41bc(hdc, 1, 1), the race display in the target display's place: unported, so no part
    // fills the slot; empty: nothing is drawn [OPEN M6].
    std::function<void(Canvas&)> draw_race;
    std::function<int()> player_target_pool, player_target_rec;  // ship +0x3e, +0x40
    std::function<int()> next_target;                          // seg13:0x2206
    std::function<void(int, int, int)> set_target;             // seg3:0xf4
    std::function<int(int, int)> direction16;                  // seg8:0x19b0
    std::function<int(int)> in_use;                            // DGROUP:0x9406
    std::function<int(int, int, int, int)> distance;           // seg8:0x285a
    std::function<bool(int)> targetable_hazard;                   // DGROUP:0x3d6c / 0x3d5a
    // DGROUP:0x9422, the ship pool's in-use count, which bounds seg3:0x45a's step to the next record
    // for a target in a pool above 14 [BYTES seg3:0x574]. Those pools are the Inner Demon's (world/records.h
    // kInnerDemonFirstPool), which is unported, so no part fills the slot; empty: 0, which leaves that
    // step out [OPEN M6].
    std::function<int()> ships_in_use;
    std::function<bool()> watch_window;                        // DGROUP:0x95fc
    std::function<void()> draw_mark2;
    // The state-1 screen of seg11:0x15b9 and the radar.
    std::function<void()> demo_mark, pin_player, draw_player, command_line_changed, draw_command_line, radar;
    std::function<void()> radar_centre;  // seg11:0xb0c-0xb1f (Radar::set_centre)
    // The radar's zoom (src/hud/radar.h): 600 - DGROUP:0xa6c for SetScrollPos, and the
    // WM_VSCROLL handler seg11:0x7798(code, pos) (Radar::scroll).
    std::function<int()> scroll_pos;
    std::function<void(int, int)> vscroll;
    // The zoom keys' tail for a zoom the key switch computed (Radar::zoom_changed): stores it,
    // SetScrollPos(600 - zoom) and the radar [BYTES seg11:0x7233-0x7247].
    std::function<void(std::int32_t)> zoom_changed;

    // ---- What other parts of the port own. An empty slot
    // keeps the default named at each.
    // seg11:0xac86, the weapon system, for WM_KEYUP VK_RETURN / 'Z' in Action mode and the
    // WILDCARD's WM_KEYDOWN (world::fire_weapon_system) [BYTES seg11:0x6e11 seg11:0x6f6e];
    // empty: logged once.
    std::function<void()> weapon_system;
    // W(w)-4, the image slot seg10:0x533a gave weapon w (the mutable word); empty or -1:
    // the HUD renders the sheet itself (weapon_panel_win32.cpp weapon_sheet) [DESIGN, duplicate].
    std::function<int(int w)> weapon_sheet_slot;
    // The capture's words for message 0x55 / 0x56: DGROUP:0x9604 (the value in hundredths) and
    // DGROUP:0x9602 (the defenders); empty: 0.
    std::function<int()> capture_value, capture_defenders;
    // seg13:0x5f49's data of a shattered icon, written by the shatter seg7:0x2768: the fragment
    // index byte DGROUP:0x57c3 + 0x23·rec + i and the fragment's icon word DGROUP:0x6038 + 2k;
    // empty: -1 (the quarter is blacked) [OPEN].
    std::function<int(int rec, int i)> fragment_index;
    std::function<int(int k)> fragment_parent;
};

// The program's HUD as the other modules reach it, with its slots. HudModule holds one
// (module_win32.h) for the program's whole run; the free functions of program_win32.h read it and run
// its members of the same names. No constructor written by hand (module_win32.h).
struct ProgramHud {
    Links links;                                   // links()
    Hud* hud = nullptr;                            // hud()
    std::function<void(int)> scroll_pos;           // set_scroll_pos's target
    std::function<void()> close_windows;           // close's target
    std::function<void(int, int, int, int)> post;  // seg3:0x6ec
    std::function<void(int)> mode;                 // seg7:0x119c

    void wave_start();
    void vscroll(int code, int pos);
    void set_scroll_pos(int pos);
    void close();
    void post_message(int recipient, int pool, int rec, int code);
    void switch_info_mode(int info_mode);
    void bind_messages(std::function<void(int, int, int, int)> dispatch, std::function<void(int)> switch_mode);
    void bind_program(Hud* program_hud, std::function<void(int)> set_pos, std::function<void()> close_hud);
};

}  // namespace is::hud
