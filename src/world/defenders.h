// owner: M5 stage 5 track LIFE (the defender's life from the wave's set-up to its burst).
// The defenders, pool 2 (docs/re/defenders.md; work/analysis/m5/s5-defenders.md with
// s5-defenders-verify.md, whose verdicts win): the 0x24-byte entry DGROUP:0x52ec + 0x24·k that
// steers pool-2 record k, the entry template seg10:0x69a, the launch seg8:0x9464 and its warning
// seg8:0x9564, on_damage seg8:0x95f2 and the burst seg8:0x92a0, the target change seg8:0x9028,
// the hit dispatcher's tail seg8:0x99ce, the owner ship's death step, the capture's hand-over and
// the two 1500 ms calls seg8:0x9ab8 and seg8:0x9b4e.
//
// The mover seg8:0x8256 (paths O and H, the shot seg8:0x90fa, the contact sites) and the
// pictures (the DEF sheet, the draw, the briefing's page) are other tracks' and use this header
// for the entry.
//
// Indices outside the storage follow ADR 0016 decision 2: a pool-2 record outside the pool's
// records, an entry outside the 32, a ship outside the 8 records or a pool-12 record outside its
// records reads a zeroed scratch record (or 0), its writes are dropped, and each site logs once
// through world::guard_todo.
//
// 16-bit arithmetic as the original's (ADR 0013 decision 7). Portable, no Win32.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>

#include "world/records.h"
#include "world/world.h"

namespace is::world {

constexpr int kPoolDefenders = 2;  // pool 2, the far pointer DGROUP:0x1e00 [BYTES seg8:0x9497]
// The entry table DGROUP:0x52ec + 0x24·k runs up to the brush table DGROUP:0x576c (effects.h
// kEffectBrushes): (0x576c - 0x52ec) / 0x24 = 32 entries, the most four units of 8 can use
// (defenders.md 1.1: the unit count is at most 4) [BYTES seg9:0x4727-0x4761].
constexpr int kDefenderEntries = 32;
constexpr std::uint16_t kDgDefenderEntries = 0x52ec;  // DGROUP:0x52ec, entry offset +0x00
// The base B = DGROUP:0x52fe = entry +0x12 from which the other documents (and the original's
// indexed reads `[bx + 0x52fe]`) name the fields; B-relative offsets run -0x12 ... +0x10.
constexpr std::uint16_t kDgDefenderBase = 0x52fe;
constexpr int kDefenderBaseOffset = 0x12;
// The byte offsets of a defender entry's words from the base B, for Defender::word_b and
// PilotHost::defender_word (defenders.md "2. The entry").
namespace defw {
constexpr int kState = 0x00;       // Defender::state: 0, 5, 10, 15
constexpr int kTargetPool = 0x0a;  // Defender::target_pool
constexpr int kTargetRec = 0x0c;   // Defender::target_rec
}  // namespace defw

// The entry (defenders.md 2). Every field is a signed 16-bit word but the dword +0x20. BSS:
// zero at start-up, as DGROUP is. The dead words are written as the original writes them, so a
// view of the table matches DGROUP; nothing reads them (pitfalls.md "Dead words are not state").
struct Defender {
    std::int16_t ox = 0;           // +0x00 (B-0x12) DGROUP:0x52ec: the orbit offset x from the owner
    std::int16_t oy = 0;           // +0x02 (B-0x10) DGROUP:0x52ee: the orbit offset y
    std::int16_t w04 = 0;          // +0x04 (B-0x0e) DGROUP:0x52f0: no instruction references it
    std::int16_t w06 = 0;          // +0x06 (B-0x0c) DGROUP:0x52f2: no instruction references it
    std::int16_t w08 = 0;          // +0x08 (B-0x0a) DGROUP:0x52f4: dead, 0 (seg10:0x6e6, seg8:0x9507)
    std::int16_t homing = 0;       // +0x0a (B-0x08) DGROUP:0x52f6: state 15's homing flag, 0 coast, 1 home
    std::int16_t w0c = 0;          // +0x0c (B-0x06) DGROUP:0x52f8: no instruction references it
    std::int16_t w0e = 0;          // +0x0e (B-0x04) DGROUP:0x52fa: dead, 100 or 50 (the mover)
    std::int16_t w10 = 0;          // +0x10 (B-0x02) DGROUP:0x52fc: dead, -1 (seg10:0x6d6, seg8:0x94f3)
    std::int16_t state = 0;        // +0x12 (B+0x00) DGROUP:0x52fe: 0, 5, 10, 15
    std::int16_t row = 0;          // +0x14 (B+0x02) DGROUP:0x5300: the sprite row, 0 normal, 1 damaged
    std::int16_t gain = 0;         // +0x16 (B+0x04) DGROUP:0x5302: the orbit gain, 17 13 11 9 by unit
    std::int16_t owner_pool = 0;   // +0x18 (B+0x06) DGROUP:0x5304: 0 an icon, DGROUP:0x9324 a ship
    std::int16_t owner_rec = 0;    // +0x1a (B+0x08) DGROUP:0x5306
    std::int16_t target_pool = 0;  // +0x1c (B+0x0a) DGROUP:0x5308
    std::int16_t target_rec = 0;   // +0x1e (B+0x0c) DGROUP:0x530a
    std::uint32_t spin_until = 0;  // +0x20 (B+0x0e) DGROUP:0x530c: the spin deadline on the now clock

    // The word at entry offset `off` (0 ... 0x22, even), as an indexed read `[bx + 0x52ec + off]`
    // sees it; +0x20 / +0x22 are the low and high words of spin_until. An odd or outside offset
    // reads 0 and drops the write (the next entry's bytes in the original) [DESIGN ADR 0016
    // decision 2].
    std::int16_t word(int off) const;
    void set_word(int off, int v);
    // The same from the base B = entry + 0x12 (`[bx + 0x52fe + boff]`, boff = -0x12 ... +0x10).
    std::int16_t word_b(int boff) const { return word(boff + kDefenderBaseOffset); }
    void set_word_b(int boff, int v) { set_word(boff + kDefenderBaseOffset, v); }
};
static_assert(sizeof(Defender) == 0x24, "defender entry 0x24 bytes");
static_assert(offsetof(Defender, state) == 0x12, "entry +0x12 is the base DGROUP:0x52fe");
static_assert(offsetof(Defender, owner_pool) == 0x18, "entry +0x18 DGROUP:0x5304");
static_assert(offsetof(Defender, target_pool) == 0x1c, "entry +0x1c DGROUP:0x5308");
static_assert(offsetof(Defender, spin_until) == 0x20, "entry +0x20 DGROUP:0x530c");
static_assert(offsetof(Defender, state) == kDefenderBaseOffset + defw::kState &&
                  offsetof(Defender, target_pool) == kDefenderBaseOffset + defw::kTargetPool &&
                  offsetof(Defender, target_rec) == kDefenderBaseOffset + defw::kTargetRec,
              "the defender offsets name the entry's members");

// The table DGROUP:0x52ec and the DGROUP words of the defenders' routines that no other
// part of the World holds: defender_table().
struct DefenderTable {
    std::array<Defender, kDefenderEntries> e{};
    // DGROUP:0x57a0 (dword): now + 500 at every defender hit (seg8:0x95f2); the mover reverses the
    // orbiting defenders once it is below now and clears it after its loop (defenders.md 3.3 step
    // 2, 3.8) [BYTES seg8:0x9625-0x962f seg8:0x9003-0x9016].
    std::uint32_t reverse_at = 0;
    // Entry k. A k outside the 32 entries reads and writes a zeroed scratch entry, reset at each
    // such access, and logs once: the original reads the brush table DGROUP:0x576c and what follows
    // [DESIGN ADR 0016 decision 2].
    Defender& at(int k);
    const Defender& at(int k) const;
    bool holds(int k) const { return k >= 0 && k < kDefenderEntries; }
    void reset() { *this = DefenderTable{}; }

private:
    mutable Defender scratch_{};  // what at() gives outside the entries, zeroed at each such access
};
// The World's table.
DefenderTable& defender_table(World& w);
const DefenderTable& defender_table(const World& w);

// ---- the routines (defenders.md 1, 4, 5)

// The calls the routines make into other parts of the port; the defaults do nothing but log once
// where a call is owed (ruling R3).
class DefenderHost {
public:
    virtual ~DefenderHost() = default;
    // seg10:0x754a(id, pool, rec, mode), a sound.
    virtual void sound(int id, int pool, int rec, int mode) { (void)id, (void)pool, (void)rec, (void)mode; }
    // PatBlt(DGROUP:0x13dc, x, y, w, h, BLACKNESS), the burst's blank [BYTES seg8:0x92d6-0x92f7].
    virtual void erase(int x, int y, int w, int h) { (void)x, (void)y, (void)w, (void)h; }
    // seg12:0x2288(pool, rec), the gate exit (gate_exit.h gate_exit) [BYTES seg8:0x9b31].
    virtual void gate_exit(int pool, int rec);
};

// What the routines touch beside the World and the table.
struct DefenderCtx {
    World& w;                      // pools (DGROUP:0x1df8), ships, effects, score, the counts
    DefenderTable& t;              // DGROUP:0x52ec, DGROUP:0x57a0
    DefenderHost& h;
    std::uint32_t now = 0;         // DGROUP:0x1e50
    std::int16_t demons_gate = 0;  // DGROUP:0x92e8 (WaveGlobals::demons_gate)
    std::int16_t defender_launches = 1;  // DGROUP:0x1048 (FrameGlobals::defender_launches): F9 clears it
    // The effect table's side arrays DGROUP:0x5170 / DGROUP:0x5224 the burst writes; null: the
    // program's effects.h effect_state().sides.
    EffectSides* sides = nullptr;
};

// seg10:0x69a [BYTES seg10:0x6a8-0x72b], run by the load seg9:0x22b4 at seg9:0x264b right after
// the object template seg10:0xb94 (setup_templates.cpp apply_templates) [BYTES seg9:0x2646 seg9:0x264b]:
// for k < DGROUP:0x92f0 (pool 2's allocated count) the object's `state` = 1, entry +0x10 = -1,
// state = row = +0x08 = homing = 0 and the gain by unit k / 8: 17, 13, 11, 9 (none for a unit
// above 3, which no load allocates). The offset, owner, target, spin deadline and the object's
// other words keep what the previous wave left (pitfalls.md "A pool's block keeps its old bytes").
void defender_entry_template(World& w, DefenderTable& t);
// The gain seg10:0x69a gives record k: 17, 13, 11, 9 for k / 8 = 0 ... 3, else 0 (no store).
std::int16_t defender_gain(int k);

// seg8:0x9464, the launch [BYTES seg8:0x9464-0x9562] (defenders.md 1.3), called by the wave pass
// once now >= DGROUP:0x1e6c with DGROUP:0x92f0 != 0 (update.cpp, seg7:0x886-0x8b2). Nothing in
// Demon's Gate or with DGROUP:0x1048 = 0. For each icon i < DGROUP:0x9406 in play, the first
// pool-2 record k = i, i + DGROUP:0x9406, ... < DGROUP:0x92f0 that is not in play: sound 0x18 at
// the icon, offset (-48, -240), vx 70, vy -130, `state` 0, byte +0x2e 0, entry +0x10 -1, damage
// 0, entry +0x08 0, owner (0, i), row 0, target (0, i), state 0. Then seg7:0x2080(2, -1). No
// rand(). A record outside the pool-2 block the load sized (the placement's rewrite can raise
// DGROUP:0x92f0 above it, defenders.md 1.2) is not launched and logs once [DESIGN ADR 0016
// decision 2].
void launch_defenders(DefenderCtx& c);

// seg8:0x9564, the warning [BYTES seg8:0x9564-0x95f1] (defenders.md 1.4), called by the wave pass
// once now >= DGROUP:0x1e6c - 500 with DGROUP:0x914e = 0 (seg7:0x8b8-0x8d0). For the first icon i
// < DGROUP:0x9406 in play and on screen with a record k = i + m·DGROUP:0x9406 < DGROUP:0x940a not
// in play: sound 0x17 at the icon and DGROUP:0x914e = 1. Nothing in Demon's Gate or with
// DGROUP:0x1048 = 0.
void launch_warning(DefenderCtx& c, std::int16_t& launch_warned);

// seg8:0x95f2(pool, rec, a), pool 2's `on_damage` [BYTES seg8:0x95f2-0x9692] (defenders.md 4.2):
// a > 0 becomes max(a, 60), else -a; damage +0x1e += a; DGROUP:0x57a0 = now + 500; row = 1 when
// damage > 80; spin deadline = now + 350; damage > lo16((DGROUP:0x9334 + 26)·5) bursts the
// record (seg8:0x92a0) and returns 1, else 0. The pool argument is not read (pool 2 always).
std::int16_t defender_on_damage(DefenderCtx& c, int pool, int rec, std::int16_t a);

// seg8:0x92a0(pool, rec), the burst [BYTES seg8:0x92a0-0x9462] (defenders.md 4.3): `state` 1,
// sound 0x16, score + 400, PatBlt BLACKNESS (scr_x - 1, scr_y - 1, size + 2, size + 2) also off
// screen, then the effect entry: the first of entries 0 ... 3 that is free (+0x00 = 0xffff) or of
// type <= 5; none: no effect. A busy one (+0x00 <= -1 signed fails) moves first into the first
// free entry of 4 ... 44 (every word but the step +0x04, and both side points; DGROUP:0x9434 =
// max(DGROUP:0x9434, f)); with none free it is overwritten. The entry: frame 1, end 14, type 7,
// side 2, DGROUP:0x9434 = max(DGROUP:0x9434, e), brush row = the entry's state, DGROUP:0x9430 +
// 1, step 2 when e > Detail else 1, pool 2, rec, world point (x, y), screen centre (scr_x,
// scr_y). No rand(), no in-use recount (the launch reuses the record), no message.
void defender_burst(DefenderCtx& c, int pool, int rec);

// seg8:0x9028(k, s, tp, tr), the target change [BYTES seg8:0x9033-0x90f1] (defenders.md 5.4):
// no change when the owner pool is 14 (literal) and the state is 15, or the owner pool is 14,
// tp = 14 and the owner record is tr; when the owner is (tp, tr); when tp = 2 and entry tr's
// owner is entry k's. Else s = 5: row 0, state max(state, 5); any other s: state max(state, s)
// and s = 15 clears the homing flag; the target becomes (tp, tr). Callers: the hit dispatcher
// (seg8:0x61c3, s 10), seg8:0x99ce (s 15), the mover (seg8:0x8623), seg8:0x9b4e (s 10), Alt+E
// (seg11:0x70e6, s 15) and seg4:0x8346.
void defender_target_change(DefenderTable& t, int k, int s, int tp, int tr);
// The call of seg8:0x9028 the routines below make; empty: defender_target_change on their table.
// The hit dispatcher passes its host's defender_target_change (collide.h CollideHost), so a test can watch the
// calls.
using TargetChange = std::function<void(int k, int s, int tp, int tr)>;

// seg8:0x99ce(T pool, T rec, cp, cr, result) [BYTES seg8:0x99ce-0x9ab6] (defenders.md 5.2): an
// icon T credited to pool 9 or 14 (literal) keeps lo8(cp), lo8(cr) in its bytes +0x0a / +0x0b
// (DGROUP:0x57b2 / 0x57b3); then the first defender k < DGROUP:0x940a in play, owned by T, not
// owned by (cp, cr) and not in state 15 turns on the attacker, seg8:0x9028(k, 15, cp, cr), when cp
// is 14 (literal) or cp is 2 with defender cr in state 15 and of another owner than k; at most
// one defender per call (pitfalls.md "seg8:0x99ce changes one defender"). The fifth argument is
// not read.
void defender_hit_tail(World& w, DefenderTable& t, int tp, int tr, int cp, int cr, const TargetChange& change = {});

// The hit dispatcher's defender block [BYTES seg8:0x619b-0x61d4] (core.md "Hit dispatcher",
// Credit bookkeeping): every k < DGROUP:0x940a owned by (tp, tr), in play or not, gets
// seg8:0x9028(k, 10, cp, cr). The dispatcher's gates before the loop stay collide.cpp's.
void defenders_on_attacker(World& w, DefenderTable& t, int tp, int tr, int cp, int cr,
                           const TargetChange& change = {});

// The owner ship's death, seg8:0x4cd1-0x4d3c of seg8:0x45e0 [BYTES seg8:0x4cd1-0x4d3c]: every k
// < DGROUP:0x940a whose owner is (DGROUP:0x9324, ship), in play or not, gets state 15 (the homing
// flag kept) and, when `credit` is set, the target (pool, rec): the shot slot's owner +0x7a / +0x7c
// for DGROUP:0x943a = 0x1e, the missile's launcher DGROUP:0x66e8 / 0x66ea for 6; any other
// DGROUP:0x943a leaves the target (pitfalls.md "A defender's entry is picked by its owner").
struct DeathCredit {
    bool set = false;
    std::int16_t pool = 0, rec = 0;
};
void defenders_owner_died(World& w, DefenderTable& t, int ship_pool, int ship, DeathCredit credit);

// The capture's hand-over [BYTES seg13:0x1b5c-0x1ba4] (defenders.md 7): DGROUP:0x9602 = the count
// of k < DGROUP:0x940a in play owned by (0, icon), each of which becomes owned by (DGROUP:0x9324,
// ship) with its state, offset and target kept. Returns the count; the caller stores DGROUP:0x9602.
std::int16_t defenders_hand_over(World& w, DefenderTable& t, int icon, int ship_pool, int ship);

// seg8:0x9ab8, the defenders' gate exit, called in the 1500 ms block (seg7:0x107a) [BYTES
// seg8:0x9ac7-0x9b42] (defenders.md 5.6): every k < DGROUP:0x940a in play with target pool 12
// (literal) and `on_screen` 0 whose seg8:0x285a distance to pool-12 record (target rec / 2) is
// below 170 cells goes through seg12:0x2288(2, k).
void defenders_gate_check(DefenderCtx& c);

// seg8:0x9b4e, the ship-owned defenders every 1500 ms (seg7:0x1174) [BYTES seg8:0x9b63-0x9bb4]
// (defenders.md 5.5): every k < DGROUP:0x940a in play with owner pool 14 (literal), not in state
// 15: owner ship word +0x38 = 1 → seg8:0x9028(k, 10, ship +0x32, ship +0x34), else state 5.
void ship_defenders_tick(World& w, DefenderTable& t, const TargetChange& change = {});

// ---- the program's calls (the integrator's one-line bindings)
struct CollideCtx;
struct UpdateCtx;
// collide.cpp call_on_damage's pool-2 case (kDamagePool2): seg8:0x95f2 on the World's table,
// with the collision host's sound and erase (PatBlt BLACKNESS on DGROUP:0x13dc) and x.g.now.
std::int16_t defender_on_damage(CollideCtx& x, int pool, int rec, std::int16_t a);
// UpdateHost::launch_defenders / launch_warning's bodies: the launch and the warning on the frame's World
// (UpdateHost::frame_world), its table, the host's sound, DGROUP:0x92e8 from
// WaveGlobals::demons_gate, DGROUP:0x1048 and DGROUP:0x914e from FrameGlobals. Nothing without a
// frame World.
void launch_defenders(UpdateCtx& c);
void launch_warning(UpdateCtx& c);

}  // namespace is::world
