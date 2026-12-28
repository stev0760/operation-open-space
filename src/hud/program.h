// The program's HUD (src/hud/hooks.cpp): the one Hud on the surface, the scrollbar, and the slots through which the other modules hand the HUD their data and calls.
// The repaint hook of states 1 and 7, the HUD's part of the state-1 entry (seg11:0x0), the
// panels' flush after each wave frame and seg11:0x2f0 at the end of the wave states are
// installed by install_hud_hooks (src/app/app.h). Portable header; the free functions at its end are
// the program's (module_win32.cpp).
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "hud/host.h"
#include "hud/hud.h"

namespace is::hud {

// What other modules provide. An empty slot gives hud::Host's default.
struct Links {
    // The wave's flags (the set-up, implementer A; the world, B and F).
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
    std::function<std::uint32_t()> wave_ticks;  // DGROUP:0x1e68
    std::function<ShipView(int)> ship;
    std::function<WeaponView()> weapon;
    std::function<void(int, int)> message;      // seg3:0x6ec(ship, 7, 0, id)
    std::function<int()> frame_rate_set;        // DGROUP:0x59c
    std::function<int()> frame_rate_actual;     // DGROUP:0x59a
    // The target and message displays.
    std::function<int(int, int)> attitude;      // seg13:0x2688
    std::function<bool(int, int)> target_ok;    // seg3:0x0
    std::function<int(int, int)> target_kind;   // seg13:0x371c
    std::function<void()> bump_bad_index;       // DGROUP:0x9498
    std::function<std::string()> target_title, target_name, target_affiliation, message_sender, message_line1,
        message_line2;  // DGROUP:0x9628, 0x8718, 0x960a, 0x8740, 0x8768, 0x87b8
    std::function<bool(int, int, CellInputs&)> cell;  // seg13:0x5a6a's record fields
    std::function<int()> game_mode;                   // DGROUP:0x9320
    std::function<void(Canvas&)> draw_race;         // seg11:0x41bc(hdc, 1, 1)
    std::function<int()> player_target_pool, player_target_rec;  // ship +0x3e, +0x40
    std::function<int()> next_target;                          // seg13:0x2206
    std::function<void(int, int, int)> set_target;             // seg3:0xf4
    std::function<Point(int, int)> screen_point;
    std::function<Point()> player_point;
    std::function<int(int, int)> direction16;                  // seg8:0x19b0
    std::function<int(int)> in_use;                            // DGROUP:0x9406
    std::function<int(int, int, int, int)> distance;           // seg8:0x285a
    std::function<bool(int)> targetable_hazard;                   // DGROUP:0x3d6c / 0x3d5a
    std::function<int()> ships_in_use;                         // DGROUP:0x9422
    std::function<bool()> watch_window;                        // DGROUP:0x95fc
    std::function<void()> draw_mark2;
    // The state-1 screen of seg11:0x15b9 and the radar (implementer D).
    std::function<void()> demo_mark, pin_player, draw_player, command_line_changed, draw_command_line, radar;
    std::function<void()> radar_centre;  // seg11:0xb0c-0xb1f (Radar::set_centre)
    // The radar's zoom (src/hud/radar.h): 600 - DGROUP:0xa6c for SetScrollPos, and the
    // WM_VSCROLL handler seg11:0x7798(code, pos) (Radar::scroll).
    std::function<int()> scroll_pos;
    std::function<void(int, int)> vscroll;
    // The zoom keys' tail for a zoom the key switch computed (Radar::zoom_changed): stores it,
    // SetScrollPos(600 - zoom) and the radar [BYTES seg11:0x7233-0x7247].
    std::function<void(std::int32_t)> zoom_changed;

    // ---- M4 stage 2, track DISPLAY: what the other tracks of the stage own. An empty slot
    // keeps the default named at each.
    // seg11:0xac86, the weapon system, for WM_KEYUP VK_RETURN / 'Z' in Action mode and the
    // WILDCARD's WM_KEYDOWN (MISSILE's fire_weapon_system) [BYTES seg11:0x6e11 seg11:0x6f6e];
    // empty: logged once.
    std::function<void()> weapon_system;
    // W(w)-4, the image slot seg10:0x533a gave weapon w (MISSILE's mutable word); empty or -1:
    // the HUD renders the sheet itself (weapon_panel_win32.cpp weapon_sheet) [DESIGN, duplicate].
    std::function<int(int w)> weapon_sheet_slot;
    // The capture's words for message 0x55 / 0x56: DGROUP:0x9604 (the value in hundredths) and
    // DGROUP:0x9602 (the defenders), CAPTURE's; empty: 0.
    std::function<int()> capture_value, capture_defenders;
    // seg13:0x218a(design word DGROUP:0x970a of ship rec): the team name of message 0x6f (M5);
    // empty: "" [OPEN].
    std::function<std::string(int ship)> team_name;
    // seg13:0x5f49's data of a shattered icon, written by the shatter seg7:0x2768: the fragment
    // index byte DGROUP:0x57c3 + 0x23·rec + i and the fragment's icon word DGROUP:0x6038 + 2k;
    // empty: -1 (the quarter is blacked) [OPEN].
    std::function<int(int rec, int i)> fragment_index;
    std::function<int(int k)> fragment_parent;
};

// The program's HUD as the other modules reach it, with its slots. HudModule holds one
// (module_win32.h) for the program's whole run; the free functions below read it and run its members
// of the same names. No constructor written by hand (module_win32.h).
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

// The slots; fill them before the wave starts.
Links& links();
// The program's HUD; null before install_hud_hooks.
Hud* hud();
// seg9:0x60bc's HUD part at the wave start: DGROUP:0xa76 = 2 [BYTES seg9:0x60bc].
void wave_start();
// WM_VSCROLL from the HUD scrollbar: seg11:0x7798(code, pos) [BYTES seg2:0x6a7-0x6ae], through
// links().vscroll.
void vscroll(int code, int pos);
// SetScrollPos(DGROUP:0xa7a, SB_CTL, pos, TRUE): Radar::set_scroll_pos's target.
void set_scroll_pos(int pos);
// seg11:0x2f0: the HUD's windows go (the scrollbar control and the IS_INFO panels).
void close();

// ---- M4 stage 1, track SCREENS: bound by src/hud/hooks.cpp (Win32); without the binding they do
// nothing. src/world cannot link src/hud (ishud links isworld), so the world reaches them through a
// world-side slot that install_wave fills.
// seg3:0x6ec(recipient, pool, rec, code): the message dispatcher (hud/messages.h) on the
// program's left IS_INFO panel. The damage, death, capture and repair paths call it: 0xd (the
// OverThruster ram, string 350, sound 0x67 at most every 4 s), 0x5b / 0x5e (strings 687 / 692),
// 0x70 (string 1064), 0x54 (the ambulance's "Repairs Complete", string 138). The lamp messages
// 0xa, 0xb, 0xc, 0x52, 0x53 come from the damage panel itself (Panels::lamps -> Host::message).
void post_message(int recipient, int pool, int rec, int code);
// seg7:0x119c(mode, 0): DGROUP:0xa76 = mode (the World's word and the flight role's frame copy)
// and a repaint of the left panel. The frame's step 16 calls it with 2 when the message's end
// time DGROUP:0x870c has passed and DGROUP:0x9608 = 0 (world/update.cpp, UpdateHost::
// show_target_display) [BYTES seg7:0xbe3-0xbe7 seg7:0x11a6-0x11bf].
void switch_info_mode(int mode);
void bind_messages(std::function<void(int, int, int, int)> post, std::function<void(int)> mode);

// src/hud/hooks.cpp binds the program's HUD and its scrollbar calls here.
void bind_program(Hud* hud, std::function<void(int)> scroll_pos, std::function<void()> close);

}  // namespace is::hud
