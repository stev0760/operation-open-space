// The player's orders to other ships and the ships' orders to each other (docs/re/pilots.md
// "Commands"; work/analysis/m5/s4-commands.md sections 0, 1, 1.9, 1.11 and 5 as corrected by
// s4-commands-verify.md, whose CORRECTED verdicts and Omissions are followed): the command routines
// behind the letter keys of seg11:0x6b64 (input.h Command; the decode is input.cpp's key_message),
// seg13:0x81c2 (help), 0x8570 (attack), 0x8e98 (defend), 0x915c (challenge), 0x9810
// (self-preserve), 0x9ce0 (capture), 0x9f3e (exit), 0xa01c (get gas), seg13:0x910a, seg13:0x9970,
// the defenders' seg13:0x9a18 (Alt+A), seg13:0x9ae8 (Alt+H) and the Alt+E loop seg11:0x70bb-0x7113
// with the pool-2 mover's state 15 (seg8:0x8f5b-0x9000, seg8:0x8300-0x847e), the request record
// of a computer ship to the Strategy player (seg13:0xa5c2, seg13:0xa65a), the Strategy keys
// seg13:0xa186 ... 0xa568 and Ctrl+Alt+S seg13:0x4ac4.
//
// Notation: P = DGROUP:0x9646 (the player), now = DGROUP:0x1e50, "ship word +N" = DGROUP:0x7090
// + 0x15a·i + N (pilot.h), team(i) = design word +0x38 of ship i (DGROUP:0x970a + 0xad·n),
// msg(r, p, s, m) = seg3:0x6ec(r, p, s, m). Widths are the original's (records.h helpers: every
// `imul byte` is AX = sext(AL)·sext(byte), every `cdq; idiv r16` a 16-bit signed divide), and
// every rand() is drawn from PilotCtx::rng in the original's order.
//
// Portable, no Win32.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "world/collide.h"
#include "world/defenders.h"
#include "world/pilot_think.h"

namespace is::world {

// --- The DGROUP words of the commands ---------------------------------------------------------
// [DESIGN] Their one home until the program joins them into World; all BSS (0 at load).
struct CommandWords {
    // The request a computer ship made of the Strategy player (s4-commands.md 1.11): the order
    // (1 help, 4 attack, 5 defend, 0x0b duel), its object, the requester, the time it was
    // recorded and the deferred reply's time [BYTES seg13:0x84d1-0x84f2 seg13:0x8bc9-0x8bec
    // seg13:0x90af-0x90cb seg13:0x955e-0x9577 seg13:0xa69d-0xa6b0].
    std::int16_t req_order = 0;     // DGROUP:0x964e
    std::int16_t req_pool = 0;      // DGROUP:0x9650
    std::int16_t req_rec = 0;       // DGROUP:0x9652
    std::int16_t req_by = 0;        // DGROUP:0x9654
    std::uint32_t req_time = 0;     // dword DGROUP:0x8858
    std::uint32_t reply_due = 0;    // dword DGROUP:0x885c
    // dword DGROUP:0x8710: frame# (DGROUP:0x1e68) of the last pool-9 attack a computer ship got
    // obeyed (seg13:0x8570) [BYTES seg13:0x8623-0x8662]. Dword DGROUP:0x8714, frame# of the
    // player's last virus attack goal, has its one home in player_tick.h PlayerTickState::virus_goal_frame,
    // which seg7:0xf4b writes.
    std::uint32_t virus_ask = 0;    // DGROUP:0x8710
    // DGROUP:0x1c8e + 2i: the wave (DGROUP:0x91f8) of ship i's last "time for the ambulance"
    // (seg13:0x9bb8) [BYTES seg13:0x9c36-0x9c66].
    std::array<std::int16_t, 8> ambulance_wave{};
    // The pool-2 defender entries DGROUP:0x52ec + 0x24·k are defenders.h Defender (the orbit
    // offset, the homing flag, the row, the spin deadline); the mover's head words DGROUP:0x9452,
    // 0x186c and 0x1874 are defender_mover.h DefenderMoverState's.
};
// The World's command words.
CommandWords& command_words(World& w);
const CommandWords& command_words(const World& w);

// --- Calls out of the commands that PilotHost does not carry ------------------------------------
// Every default logs once through world::guard_todo, names the address and does nothing.
class CommandHost {
public:
    virtual ~CommandHost() = default;
    // seg13:0x4eec(s, v), cdecl: raises ship word +0x82 towards 1000 (v > 0) or lowers it; what the word
    // stands for is [OPEN].
    virtual void seg13_4eec(World& w, int ship, int v);
    // The default calls missile.h missile_links().seg13_4eec, the program's binding.
    // seg13:0x2714(a, b, dt, ds, prop, kind), cdecl: the default is relations.h attitude_change
    // with the program's attitude_links().
    virtual void attitude_change(World& w, int a, int b, int dt, int ds, int prop, int kind);
    // seg3:0x1542(0, pool, rec, buf, 0): the object's name without an article or capitals, for the
    // order notice.
    virtual std::string object_name(int pool, int rec);
    // The pool-2 defender table DGROUP:0x52ec + 0x24·k; the default is the World's
    // defenders.h defender_table() (a test passes its own).
    virtual DefenderTable* defenders(World& w);
    // seg13:0x498e(s, flag), cdecl: the resource pack (death.h drop_pod).
    virtual void drop_pod(int s, int flag);
};

// What the commands touch: the pilot's context (pools, ships, the flight globals, the World, the
// PilotGlobals, rand() and the PilotHost), the host above and the words.
struct CommandCtx {
    PilotCtx& p;
    CommandHost& h;
    CommandWords& cw;
};

// --- The command routines (cdecl; c the asking ship; (tp, tr) = c's target words +0x3e/+0x40) --
std::int16_t help_command(CommandCtx& c, int asker);           // seg13:0x81c2: -1, 0 or 1
std::int16_t attack_command(CommandCtx& c, int asker);         // seg13:0x8570: -1, 0 or 1
void defend_command(CommandCtx& c, int asker);                 // seg13:0x8e98
std::int16_t no_other_ship(CommandCtx& c, int asker);          // seg13:0x910a: 1 when no other ship is in play and alive
void challenge_command(CommandCtx& c, int asker);              // seg13:0x915c
void preserve_command(CommandCtx& c, int asker);               // seg13:0x9810
std::int16_t ask_attack(CommandCtx& c, int asker);             // seg13:0x9970: -1, 0, or seg13:0x8570's
std::int16_t capture_command(CommandCtx& c, int asker);        // seg13:0x9ce0: 0 or 1
void exit_command(CommandCtx& c, int asker);                   // seg13:0x9f3e
void gas_command(CommandCtx& c, int asker);                    // seg13:0xa01c
void send_defenders(CommandCtx& c, int i, int pool, int rec);  // seg13:0x9a18
// seg8:0x9028(k, s, pool, rec), cdecl: defenders.h defender_target_change on the host's table.
void defender_order(CommandCtx& c, int k, int s, int pool, int rec);
void defenders_return(CommandCtx& c, int i);                   // seg13:0x9ae8
void defenders_leave(CommandCtx& c);                           // seg11:0x70bb-0x7113 (Alt+E)
void arrest_command(CommandCtx& c, int s);                     // seg13:0x4ac4 (Ctrl+Alt+S)
// The request record (s4-commands.md 1.11).
void request_answered(CommandCtx& c);                          // seg13:0xa5c2
void request_reply(CommandCtx& c);                             // seg13:0xa65a (seg4:0x681)
// seg3:0x33b4(n), cdecl [BYTES seg3:0x33b4-0x3496]: the notice on the command line when an order of
// the Command-mode player has found the ship that takes it. The number is the argument the original
// passes; any other number would write nothing.
enum class OrderNotice : std::uint8_t {
    kHelp = 1,     // 1405 "Requesting Assistence. I'm In Trouble."
    kAttack = 2,   // 1404 "Requesting Attack On %s." with the name of the player's own order object
    kDuel = 3,     // the number itself as the string id: see the body
    kCapture = 9,  // the same
};
void order_notice(CommandCtx& c, OrderNotice n);
// The Strategy keys (each returns at once while DGROUP:0x9134 = 0).
void strategy_attack(CommandCtx& c);                           // seg13:0xa186 (A)
void strategy_capture(CommandCtx& c);                          // seg13:0xa234 (C)
void strategy_exit(CommandCtx& c);                             // seg13:0xa3c8 (E)
void strategy_gas(CommandCtx& c);                              // seg13:0xa47c (G)
void strategy_help(CommandCtx& c);                             // seg13:0xa4f4 (D)
void strategy_needs(CommandCtx& c);                            // seg13:0xa568 (S)
// The pool-2 mover seg8:0x8256 (its head and state 15) is defender_mover.h's.

// --- The program's entry points (the program binds `with_ctx`) -------------------------------
// The program builds the frame's CommandCtx (program_pilot_ctx, its CommandHost, command_words())
// and runs f in it; unbound, every entry point logs once and does nothing [DESIGN].
struct CommandLinks {
    std::function<void(const std::function<void(CommandCtx&)>& f)> with_ctx;
    // CommandHost::object_name for the program (hud/activity.h object_name); empty: no name.
    std::function<std::string(int pool, int rec)> object_name;
};
CommandLinks& command_links(World& w);

// The entries on a World.
void command_ctrl_h(World& w, int ship);  // ambulance.h AmbulanceHost::ctrl_h: seg13:0x81c2(ship)
void command_alt_h(World& w, int ship);   // ambulance.h AmbulanceHost::alt_h: seg13:0x9ae8(ship)
void command_challenge(World& w, int ship);         // seg13:0x915c (CollideHost::challenge_command, seg4:0x66e3)
void command_capture(World& w, int ship);           // seg13:0x9ce0 (PilotHost::capture_command, seg4:0x446e)
void command_defenders_return(World& w, int ship);  // seg13:0x9ae8 (PilotHost::defenders_return)
void command_request_reply(World& w);               // seg13:0xa65a (PilotHost::command_report)
void command_send_defenders(World& w, int i, int pool, int rec);  // seg13:0x9a18 (PilotHost::send_defenders)

}  // namespace is::world
