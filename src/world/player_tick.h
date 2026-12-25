// The player's 1500 ms tick seg7:0xdaf-0x117d at the end of the wave frame (docs/re/world.md
// "The 1500 ms tick"; work/world/m4s8/tick-report.md, "Readings no verifier has checked").
//
// The frame's branch seg7:0xd7d-0xdac (update.cpp) draws the player's sprite while DGROUP:0x58a,
// DGROUP:0x588 or ship byte +0xeb is set and DGROUP:0x951a is 0; every other frame comes here.
// The tick is due once ship dword +0x156 (DGROUP:0x71e6 + 0x15a·p) is at or below now; with
// DGROUP:0x951a = 0 it re-arms +0x156 = now + 1500 and calls seg13:0x6716(player), which redraws
// the player through seg7:0x1208 unless the screen shakes. That redraw is what shows a cloaked
// ship at rest: the vanish's end leaves object byte +0x2e = 0xfe (gate_exit.cpp vanish_end), and
// seg8:0xb76's pinned-player path blits the cell and masks it with the DGROUP:0x5ea8 brush
// (sprite.cpp), the dithered ghost of core-0010. The rest of the body is the tick's bookkeeping
// for the ambulance, the pools and the other ships.
//
// The routines of the body that the port does not have (computer ships and their goals, M5;
// Demon's Gate and the duel, M6; the Strategy-mode command line, M8) are slots of
// player_tick_links(): an empty slot logs once through world::guard_todo, naming the address
// (ruling R3). The inline stores of the body are ported.
//
// Portable, no Win32. 16-bit arithmetic as the original's (ADR 0013 decision 7).
#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace is::world {

class World;
struct UpdateCtx;

// The DGROUP words of the tick body that no other part of the World holds.
struct PlayerTickState {
    // DGROUP:0x596, the pacing count for the player's chase of a ship: -4 after an attitude change
    // (seg13:0x2714, called at seg7:0x101e), which comes above 1 (0 in the image)
    // [BYTES seg7:0xfe9 seg7:0x1026 seg7:0x1042 DGROUP:0x596].
    std::int16_t chase_pace = 0;
    // dword DGROUP:0x8714 = frame# while the player's goal is pool 9 with word +0x38 = 1; the computer
    // ships' seg13:0x864e refuses a virus attack for 600 frames after it (globals.md)
    // [BYTES seg7:0xf43-0xf4b seg13:0x864e seg9:0x5d2d].
    std::uint32_t virus_goal_frame = 0;
};
// The World's PlayerTickState.
PlayerTickState& player_tick_state(World& w);
const PlayerTickState& player_tick_state(const World& w);

// The routines the tick calls that belong to later stages. Each empty slot logs once.
struct PlayerTickLinks {
    // seg18:0x5cec, the wave's event routine, while DGROUP:0x913e != 0 (M6) [BYTES seg7:0xdef-0xdf6]
    std::function<void()> wave_event;
    // seg12:0x515e: in a duel wave an idle fuel tank comes back when a ship runs low (M6) [BYTES
    // seg7:0xe71-0xe78]
    std::function<void()> duel_tank_respawn;
    // seg7:0xea7-0xefb, Demon's Gate with the player alone (M6): seg13:0xadbe(player, 0x13, 0xb4),
    // seg12:0x6d64(1, w) for each weapon w < 22 of the player's slots 1 ... +0xcb - 1, and ship 1's
    // words +0x0a and +0x24 = the player's +0x0a.
    std::function<void(int player)> demons_gate_mirror;
    // seg4:0x59bc, the player's activity estimate (pilot_think.h); AX unused [BYTES seg7:0xf0c]
    std::function<std::int16_t()> player_estimate;
    // seg13:0x7b40, the player did the ship's bidding (pilot_orders.h) [BYTES seg7:0xfae-0xfb4]
    std::function<void(int ship)> bidding_report;
    // seg13:0x2714(a, b, dt, ds, prop, kind), cdecl, the attitude change (relations.h) [BYTES seg7:0x101e].
    std::function<void(int a, int b, int dt, int ds, int prop, int kind)> attitude_change;
    std::function<void(int ship)> rivals;     // seg4:0x6700, the rivals for a ship's goal [BYTES seg7:0x1070-0x1079]
    std::function<void()> defenders_gate_check;  // seg8:0x9ab8, defenders at their gate [BYTES seg7:0x107a]
    std::function<void()> claim_reset;        // seg13:0x3302, the capture claims, message 0xb8 [BYTES seg7:0x107f]
    std::function<void()> callins;            // seg4:0x7e2a, the call-ins with their warnings [BYTES seg7:0x116a]
    std::function<void()> cloak_guess;        // seg4:0x83ae, the hunters' guess at a cloaked ship [BYTES seg7:0x116f]
    std::function<void()> ship_defenders_tick;  // seg8:0x9b4e, defenders follow their owner's goal [BYTES seg7:0x1174]
    // seg3:0x1d0a(a, ship, mode): the ship activity text, which it writes to DGROUP:0x8630 (the
    // Strategy-mode command line, M8); the slot returns the new text [BYTES seg13:0x2fb6].
    std::function<std::string(int a, int ship, int mode)> activity_text;
};
PlayerTickLinks& player_tick_links(World& w);

// seg7:0xdaf-0x117d, the frame's tick path: nothing until ship dword +0x156 <= now (unsigned);
// with DGROUP:0x951a != 0 only seg13:0x2f30(player), without the re-arm, so it runs on every
// frame of the autopilot; otherwise +0x156 = now + 1500, seg13:0x6716(player) and the body.
void player_tick(UpdateCtx& c);

// seg13:0x2f30(ship), Pascal (`retf 2`): nothing unless the ship is the player; a negative word
// +0x06 becomes 0 and ends the call; otherwise the activity text seg3:0x1d0a(100, ship, mode) with
// mode = 1 in Strategy mode (PlayMode != 0), 0 otherwise, rewrites DGROUP:0x8630, and a changed
// text sets DGROUP:0x58c = 1 [BYTES seg13:0x2f30-0x3005].
void ship_goal_text(UpdateCtx& c, int ship);

}  // namespace is::world
