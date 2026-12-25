// owner: M5 stage 5 track MOVER.
// The pool-2 mover seg8:0x8256 and the defenders' shot seg8:0x90fa (docs/re/defenders.md section
// 3; work/analysis/m5/s5-defenders.md "Port plan" items 4 and 6 with s5-defenders-verify.md,
// whose Omissions O2, O3, O4, O5 and O11 win where the two differ): the head (the steering tick
// DGROUP:0x9452, the step counter DGROUP:0x1874, the colour cycle DGROUP:0xb6a), the loop head of
// every k below the in-use count, path O for the entry states 0, 5 and 10 (the pin to the owner,
// the reversal, the pull, the tangent rule, the clamp, the spin, the integration, the shot, the
// escalation, contact site 2 and the new offset), path H for state 15 (the target's validity, the
// spin frames, the aim, the steering, the draw, the shot, the return to state 10, the integration
// and contact site 1), the draw of both paths, the shot and the reversal word's clear.
//
// The entry is track LIFE's world::Defender (defenders.h); the entry's other routines (the
// launch, on_damage, the target change seg8:0x9028) are LIFE's. 16-bit arithmetic as the
// original's (ADR 0013 decision 7): every product, sum and quotient keeps the width the listing
// gives it, the 32-bit RTL products and divisions (seg5:0x314, seg5:0x110) included. rand():
// one rand() % 6 per entry in state 15 on a frame with DGROUP:0xb6a = 4 and DGROUP:0x9452 != 0
// whose target pool is 14, in k order, after its draw and shot (defenders.md 2.1).
//
// Portable, no Win32: the SelectObject and seg8:0xb76 of the draw go through the links (the
// default draws through the update host).
#pragma once

#include <cstdint>
#include <functional>
#include <utility>

#include "world/defenders.h"
#include "world/effects.h"
#include "world/update.h"
#include "world/world.h"

namespace is::world {

// ---- the constants of the listing

constexpr std::int16_t kDefenderSteerBase = 0x37;     // (0x37 - DGROUP:0x91f8) << 2 [BYTES seg8:0x8288-0x828f]
constexpr std::int16_t kDefenderSteerFloor = 0x6e;    // 110 ms [BYTES seg8:0x8295-0x829a]
constexpr std::int16_t kDefenderOrbitClamp = 0x78;    // |vx|, |vy| <= 120 in path O [BYTES seg8:0x8cd4-0x8d1a]
constexpr std::int16_t kDefenderHomeClamp = 0x46;     // |vx|, |vy| <= 70 after a homing add [BYTES seg8:0x8400-0x8446]
constexpr std::int16_t kDefenderTangentRange = 0x258; // the tangent rule below d = 600 [BYTES seg8:0x8af4]
constexpr std::int32_t kDefenderTangentSpeed = 0x64;  // 100 and -100 [BYTES seg8:0x8c90 seg8:0x8cb4]
constexpr std::int32_t kDefenderTangentCos = -0x46;   // (dot·100) / (rO·rV) < -70 [BYTES seg8:0x8c82]
constexpr std::int16_t kDefenderHomeRange = 0xdc;     // flag 0 -> 1 beyond 220 cells [BYTES seg8:0x839c]
constexpr std::int16_t kDefenderAimFloor = 4;         // d < 4 -> 4 [BYTES seg8:0x8345-0x834a]
constexpr std::int16_t kDefenderContactMass = 0x37;   // contact site 2's literal mass 55 [BYTES seg8:0x8e67]
constexpr std::int16_t kDefenderBurnAmount = 0xb4;    // 180 to a burning icon [BYTES seg8:0x86bd seg8:0x8e87]
constexpr std::int16_t kDefenderShotRange = 0x118;    // 280 cells [BYTES seg8:0x9193]
constexpr std::int16_t kDefenderShotLife = 0x28;      // 40 sub-steps [BYTES seg8:0x9210]
constexpr std::int16_t kDefenderShotHead = 0x30;      // the head at the defender + 48 [BYTES seg8:0x91b3 seg8:0x91c3]
constexpr std::int16_t kDefenderShotTrail = -800;     // 0xfce0 [BYTES seg8:0x924a]
constexpr std::int16_t kDefenderShotSpeed = 3;        // 3·DGROUP:0x1050[heading] [BYTES seg8:0x91f3 seg8:0x9203]
constexpr int kDefenderShotSound = 3;                 // seg10:0x754a(3, 2, k, 1) [BYTES seg8:0x921a-0x9220]
constexpr int kDefenderSheetSlot = 0;                 // DGROUP:0x39e8, image slot 0 (the DEF sheet)
constexpr int kDefenderBrushes = 20;                  // DGROUP:0x576c + 2n, n = state + DGROUP:0xb6a

// ---- the DGROUP words of the mover

// The mover's own words; one set per World: defender_mover_state(). BSS: zero
// at start-up; no load resets them.
struct DefenderMoverState {
    std::int16_t steer = 0;          // DGROUP:0x9452: 1 on a steering frame, set by the head
    std::uint32_t steer_due = 0;     // dword DGROUP:0x186c: the next steering tick
    std::int16_t step5 = 0;          // DGROUP:0x1874: 1, 2, 3, 4, 0 on successive calls
    // Dword DGROUP:0x1870: now when the owner is the player or k is the info display's mark and
    // 2000 ms have passed; no other reader, a dead word (pitfalls.md "Dead words are not state").
    std::uint32_t mark = 0;
    std::int16_t next_ox = 0;        // DGROUP:0x5794: vx + E.ox before the pull, the new offset x
    std::int16_t next_oy = 0;        // DGROUP:0x5796
};
DefenderMoverState& defender_mover_state(World& w);
const DefenderMoverState& defender_mover_state(const World& w);

// The calls out of the mover that other parts of the port own; an unbound link takes its default.
struct DefenderMoverLinks {
    // seg8:0x9028(k, s, pool, rec); path H calls (k, 15, 12, 1) for a ship-owned entry whose
    // owner ship has left play while alive [BYTES seg8:0x8619-0x8626]. Unbound: defenders.h
    // defender_target_change on the mover's table (which returns at once for that entry).
    std::function<void(int k, int s, int pool, int rec)> target_change;
    // The info display's mark 0, (DGROUP:0x6e54 pool, DGROUP:0x6e52 rec) (hud/info.h mark(0)):
    // the dead DGROUP:0x1870 test only. Unbound: no mark.
    std::function<std::pair<int, int>()> info_mark;
    // The draw of both paths with `src_x`/`src_y` already written: SelectObject(DGROUP:0x13dc,
    // DGROUP:0x576c[brush]), seg8:0xb76(0x200 | k, 3, DGROUP:0x39e8, 1), the old brush back. A
    // brush of -1 selects nothing (an index past the table) [DESIGN ADR 0016 decision 2].
    std::function<void(int k, int brush)> draw;
};
DefenderMoverLinks& defender_mover_links(World& w);

// What the mover touches: the frame (pools, ships, the wave globals and rand(), DGROUP:0x943a /
// 0x943c, the view, the update host with its pair finder, sprite, sound and shot slots), the
// World (DGROUP:0x91f8, DGROUP:0x9334, the icon records), the entries, the mover's words, the
// colour cycle and brushes, and the links.
struct DefenderMoverCtx {
    UpdateCtx& u;
    World& w;
    DefenderTable& t;
    DefenderMoverState& s;
    EffectState& fx;
    DefenderMoverLinks& links;
};

// ---- the arithmetic (pure, for the mover and the tests)

// seg8:0x1290(N, g) of the offset (a, b) = (-ox, -oy), 16-bit negations sign-extended: N = a·a +
// b·b (32-bit), g = sext(lo16(labs(a)) + lo16(labs(b))) (16-bit sum); the low word of
// (N / max(g, 3) + max(g, 3)) >> 1 [BYTES seg8:0x8996-0x89fb seg8:0x129d-0x12c4].
std::int16_t orbit_distance(std::int16_t ox, std::int16_t oy);
// seg8:0x1290 of the vector (x, y) as the tangent rule measures the offset and the relative
// velocity: N = y·y + x·x, g = sext(lo16(|y|) + lo16(|x|)) [BYTES seg8:0x8ba7-0x8c3a].
std::int16_t orbit_length(std::int16_t x, std::int16_t y);

// Path O step 2, the reversal test [BYTES seg8:0x8724-0x87ef]: c = rvy·sext(ox) - rvx·sext(oy)
// (32-bit), rv = v - owner v (16-bit); true when c > 0.
bool orbit_reverses(std::int16_t ox, std::int16_t oy, std::int16_t vx, std::int16_t vy,
                    std::int16_t owner_vx, std::int16_t owner_vy);

// Path O step 6 on a frame whose force runs (DGROUP:0x1874 = 0 or on screen, the spin deadline
// below now): the pull, the tangent rule and the clamp.
struct OrbitIn {
    std::int16_t ox = 0, oy = 0;              // E.ox, E.oy, the offset before this frame's update
    std::int16_t vx = 0, vy = 0;              // the record's velocity before the pull
    std::int16_t owner_vx = 0, owner_vy = 0;  // the owner object's velocity
    std::int16_t gain = 0;                    // E.gain
    bool on_screen = false;                   // the record's `on_screen` != 0
};
struct OrbitOut {
    std::int16_t vx = 0, vy = 0;  // after the pull, the tangent rule and the clamp
    std::int16_t d = 0;           // [bp-0x28], orbit_distance
    bool tangent = false;         // the tangent rule assigned the velocity
    bool zero_d = false;          // d = 0: the pull's divide faults in the original, skipped here
};
// Off screen vx += lo16((4·G·a) / sext(d)), vy likewise; on screen lo16((G·a) / sext(d)), G =
// sext(E.gain), the products and quotients 32-bit [BYTES seg8:0x8a0c-0x8ad6]. On screen with d <
// 600 (signed), dot = rvx·ox + rvy·oy < 0 (rv from the new velocity) and (dot·100) / (rO·rV) <
// -70 (rO, rV the orbit_length of the offset and of rv, 0 read as 1): vx = lo16((oy·100) / rO),
// vy = lo16((ox·-100) / rO) [BYTES seg8:0x8af4-0x8cc8]. Then vx, vy clamped to [-120, 120]
// [BYTES seg8:0x8ccc-0x8d1a]. A d of 0 leaves the velocity unpulled (the original's divide
// fault) [DESIGN ADR 0016 decision 4].
OrbitOut orbit_pull(const OrbitIn& in);

// Path H's homing add with the homing flag set [BYTES seg8:0x83ae-0x8446]: dvx = lo16(dx << 3) /
// (d sar 2), dvy alike (16-bit `idiv`), v += dv, the heading seg8:0x19b0(dvx, dvy), then vx, vy
// clamped to [-70, 70] (vx > 70, vy > 70, vx < -70, vy < -70 in that order). `d` is at least 4.
struct HomeOut {
    std::int16_t vx = 0, vy = 0, heading = 0;
};
HomeOut home_step(std::int16_t dx, std::int16_t dy, std::int16_t d, std::int16_t vx, std::int16_t vy);

// ---- the routines

// seg8:0x8277-0x82f4, the head of seg8:0x8256 after its read of record 0's `gap` and `size`:
// DGROUP:0x9452 = 0; when dword DGROUP:0x186c < now (unsigned) DGROUP:0x186c = now +
// sext(max((0x37 - DGROUP:0x91f8) << 2, 110)) (16-bit, signed max) and DGROUP:0x9452 = 1;
// DGROUP:0x1874 = 0 when it is >= 4, else + 1; the colour cycle (effects.h effect_colour_cycle).
// True on a steering frame.
bool defender_mover_head(DefenderMoverState& s, EffectState& fx, std::uint32_t now, std::int16_t wave);

// seg8:0x8256 [BYTES seg8:0x8256-0x9027] (defenders.md 3.1-3.10): the head, then for k = 0, 1,
// ... while k < DGROUP:0x940a (re-read each pass) the loop head (the dead DGROUP:0x1870 mark;
// `heading` = seg8:0x19b0(vx, vy) for an on-screen entry not in state 15 whose spin deadline is
// below now; a record whose `state` != 0 goes to the next k) and path O or path H; after the
// loop dword DGROUP:0x57a0 = 0 when it is non-zero and below now.
void move_defenders(DefenderMoverCtx& c);
// The program's mover on World w: its defender_mover_state() with defender_table(), effect_state()
// and defender_mover_links().
void move_defenders(UpdateCtx& u, World& w);

// seg8:0x90fa(k), the defender's shot [BYTES seg8:0x90fa-0x929c] (defenders.md 3.7): nothing
// while DGROUP:0x91f8 < 4, DGROUP:0x9334 < 5 or the target pool is 12 (signed); else for the
// slots j = DGROUP:0x594 ... DGROUP:0x594 + DGROUP:0x598 - 1 (re-read) whose age +0x76 is -1:
// the trail points 0 and 1 of barrel 0 (+0x30 + 2i, +0x48 + 2i) = -800 and seg8:0x764(j, i); the
// target ship's cloak byte (ship record E.target_rec +0xe8, read whatever the target pool) picks
// the ghost point +0x14a/+0x14c or the target object into [bp-0x10], which nothing reads; d =
// seg8:0x285a(defender, the target object) in cells; d >= 280 or `heading` != seg8:0x19b0(dx, dy)
// tries the next slot; else the slot's head (x + 48, y + 48), +0x78 = 1, +0x84 = 1, +0x86 = 0,
// +0x82 = 0, owner (2, k), velocity lo16(3·DGROUP:0x1050[heading]), age 0, lifetime 40, +0x80 =
// 0, seg10:0x754a(3, 2, k, 1), and the search ends. True when a shot was made.
bool defender_shot(DefenderMoverCtx& c, int k);

// The default draw (DefenderMoverLinks::draw unbound): the update host's blitter() selects
// fx.brushes[brush] on the window DC around draw_sprite(0x200 | k, 3, slot 0, masked 1).
void draw_defender(UpdateCtx& u, const EffectState& fx, int k, int brush);

}  // namespace is::world
