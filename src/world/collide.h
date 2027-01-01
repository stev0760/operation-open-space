// Collisions (docs/re/core.md "Collisions"): the pair finder seg8:0x50aa, the pair test
// seg8:0x6afa, the response seg8:0x546c with its tails seg8:0x698a / seg8:0x6a44 and the bounce
// (bounce.h), the hit dispatcher seg8:0x5df2 with the kill scorer seg8:0x7be8 and seg8:0x99ce,
// and screen to world seg8:0x2bbe. The handlers the dispatcher calls through a record's
// on_damage (+0x5e) are in damage.h.
//
// Sources: the listings (isre asm) of every routine named, read with work/analysis/m4/s1-hit.md
// and its verification s1-hit-verify.md (claims 22, 25 and 29 as the verifier corrected them),
// the verification of the credit bookkeeping, the gates and the destroyed block
// (core.md "Hit dispatcher", C008-C025) and s1-bounce.md. The pair
// orientation word follows ADR 0015 decision 1. All arithmetic keeps the original's widths
// (ADR 0013 decision 7). The routines and tables other parts of the port own are reached
// through CollideHost, whose defaults do nothing; each names its address.
//
// Portable, no Win32.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shell/rng.h"
#include "world/flight.h"
#include "world/defenders.h"
#include "world/view.h"
#include "world/visibility.h"
#include "world/world.h"

namespace is::world {

// The ship pool's handlers that seg14's ship set-up writes into the record's far-pointer slots
// [BYTES seg14:0x2158 seg14:0x212a] (structs.md "Callbacks of the ship pool").
constexpr std::uint32_t kDamageShip = handler(8, 0x45e0);    // on_damage seg8:0x45e0
constexpr std::uint32_t kDestroyShip = handler(16, 0x8e4);   // on_destroy seg16:0x8e4

// The design-record words the collision and damage routines read, DGROUP:0x96d2 + 0xad·n +
// offset (structs.md "Design records"; n = ship word +0x4e).
struct DamageDesign {
    std::array<std::int16_t, 4> shot_div{};  // +0x08 ... +0x0e (DGROUP:0x96da): a shot's divisors, s/4, s/4, s/5, s/5 [BYTES seg14:0x1cae-0x1cde]
    std::array<std::int16_t, 4> hit_div{};   // +0x10 ... +0x16 (DGROUP:0x96e2): SHP +2 / 4, / 5, / 4, / 5 [BYTES seg14:0x1ce2-0x1d0e]
    std::array<std::int16_t, 4> lamp_row{{0, 1, 2, -1}};  // +0x22 ... +0x28 (DGROUP:0x96f4) [BYTES seg14:0x1d3b-0x1dd6]
    // +0x2a (DGROUP:0x96fc), the wings' +0x20 base: the body's unscaled cell side h, written
    // after the sheet build (design_words.h DesignWordSet::cell_side) [BYTES seg14:0xba9 seg14:0xd94].
    std::int16_t cell_side = 0;
    std::int16_t hit_sound = 0;  // +0x2e (DGROUP:0x9700): SHP +0x1f [BYTES seg14:0x1e18 seg14:0x1e2d]
    std::int16_t team = 0;       // +0x38 (DGROUP:0x970a), written by seg14:0x1430 [BYTES seg14:0x14ca] (rating.h DesignRating::team)
    // +0x3c (DGROUP:0x970e): D, the band ordinal 15 keeps at a wing tear (design_words.h
    // design_band) [BYTES seg14:0x2070-0x208b].
    std::int16_t wing_band = 0;
    std::int16_t captures = 0;   // +0x42 (DGROUP:0x9714): SHP +9 bit 0x10 [BYTES seg14:0x1eb4]
    std::int16_t repair = 0;     // +0x4c (DGROUP:0x971e): SHP +9 bit 0x04 [BYTES seg14:0x1ffd]
};
// The design words the World keeps (World::design_ratings, rating.h) and the sheet build's
// (design_words.h: +0x2a, +0x3c) as DamageDesign; the words neither keeps are 0 [DESIGN].
DamageDesign design_from_world(const World& w, int n);

// A pool-5 object's entry DGROUP:0x5a50 + 0x14·rec: its shooter and its last-hit object
// [BYTES seg8:0x6015 seg8:0x549d seg8:0x5519] (structs.md). The original holds 11 (fuel_balls.h
// kPool5Table); the port's creators never pass them [DESIGN ADR 0016 decisions 2 and 3].
struct Pool5Entry {
    std::int16_t shooter_pool = 0, shooter_rec = 0;  // DGROUP:0x5a50, 0x5a52
    std::int16_t hit_pool = 0, hit_rec = 0;          // DGROUP:0x5a54, 0x5a56
    // ---- The rest of the entry E(r) = DGROUP:0x5a4c + 0x14·r and the record's
    // trail T(r) = DGROUP:0x5eac + 0x24·r, both 11 entries in the original (fuel_balls.h
    // kPool5Table) (work/analysis/m4/s7-fuel.md 0.1, 0.2; s7-fuel-verify.md claims 6, 7, 15,
    // 33). They follow the first four words so the aggregate initialisers of those keep their
    // meaning, and T(r) sits with E(r) because both are indexed by the record alone [DESIGN].
    // BSS: 0 at start-up, as DGROUP is; nothing resets T(r) between waves or games (O4).
    std::int16_t age = 0;    // +0x00 DGROUP:0x5a4c: passes, -1 free [BYTES seg13:0x1482 seg13:0x14a0 seg7:0x4643 seg7:0x46e9]
    std::int16_t life = 0;   // +0x02 DGROUP:0x5a4e: the ball ends once age > life + 4 [BYTES seg13:0x1629 seg7:0x4647]
    std::int16_t svx = 0;    // +0x0c DGROUP:0x5a58: `vx` before the pass's move [BYTES seg7:0x4385]
    std::int16_t svy = 0;    // +0x0e DGROUP:0x5a5a: `vy` before the pass's move [BYTES seg7:0x4389]
    std::int16_t w10 = 0;    // +0x10 DGROUP:0x5a5c: 0 at every take, no reader [BYTES seg13:0x14a4 seg12:0x2f70 seg7:0x58a0]
    std::int16_t split = 0;  // +0x12 DGROUP:0x5a5e: 1 for both halves of a split SNOWBALL [BYTES seg7:0x58c0 seg7:0x5a0a seg7:0x571d]
    // Tx[k] DGROUP:0x5eac, Ty[k] DGROUP:0x5eb8, Ts[k] DGROUP:0x5ec4 (+ 0x24·r + 2k), k = 0 ... 5:
    // the screen corner and side of the picture drawn k passes ago [BYTES seg7:0x410d-0x413a
    // seg7:0x41ab-0x41ba].
    std::array<std::int16_t, 6> tx{}, ty{}, ts{};
};
// A missile's entry DGROUP:0x66e0 + 0x1c·rec (pool 6) is records.h MissileSlot, Pools::missile(rec)
// [BYTES seg8:0x602d seg8:0x6c71].
// A defender entry DGROUP:0x52ec + 0x24·k is defenders.h Defender, the World's table
// defender_table().
// A shot slot of the 0x94-byte table DGROUP:0x6098 as seg8:0x45e0 reads it [BYTES seg8:0x47a7
// seg8:0x47ae seg8:0x47b5 seg8:0x47bc seg8:0x47cb seg8:0x47d4].
struct ShotSlotView {
    std::int16_t vx = 0, vy = 0;   // +0x70, +0x72 (DGROUP:0x6108, 0x610a)
    std::int16_t x = 0, y = 0;     // +0x30, +0x48 (DGROUP:0x60c8, 0x60e0)
    std::int16_t owner_pool = -1, owner_rec = 0;  // +0x7a, +0x7c (DGROUP:0x6112, 0x6114)
};

// The DGROUP words of the collision path. They are globals in the original and persist between
// collisions (s1-hit.md 2: the pool-5 path deals the damage words a previous bounce left).
struct CollideGlobals {
    // ADR 0015 decision 1: the pair orientation, the word that stands for seg8:0x6afa's [bp-0xc];
    // 0 at the wave start (seg9:0x60bc) [DESIGN ADR 0015].
    std::int16_t orientation = 0;
    std::int16_t a_pool = 0, b_pool = 0;  // DGROUP:0x944a, 0x944c
    std::int16_t a_rec = 0, b_rec = 0;    // DGROUP:0x944e, 0x9450
    std::int16_t eA = 0, eB = 0;          // DGROUP:0x9442, 0x9444
    std::int16_t mA = 0, mB = 0;          // DGROUP:0x9446, 0x9448
    std::int16_t Bvx = 0, Bvy = 0;        // DGROUP:0x52dc, 0x52de
    std::int16_t Avx = 0, Avy = 0;        // DGROUP:0x52e0, 0x52e2
    std::int16_t Ax = 0, Ay = 0;          // DGROUP:0x52e4, 0x52e6
    std::int16_t Bx = 0, By = 0;          // DGROUP:0x52e8, 0x52ea
    std::int16_t dB = 0, dA = 0;          // DGROUP:0x9436, 0x9438
    std::int16_t hit_pool = 0, hit_rec = 0;  // DGROUP:0x943e, 0x9440: the player's last target
    std::uint32_t hit_time = 0;           // dword DGROUP:0x52d8
    // DGROUP:0xb0a (0 in the image and every probe-0001 dump): non-zero would make seg8:0x45e0
    // play sound 7 in place of the design's hit sound; its only writer, seg8:0x4d43, stores 0, so
    // it stays 0 [BYTES DGROUP:0xb0a seg8:0x4d43 seg8:0x49bc] [ORACLE probe-0001] (C084).
    std::int16_t bounce_sound = 0;
    // DGROUP:0xb0c (1 in the image): 1 while a hit also alerts the target's defenders and raises
    // messages 0x75 and 0x76 (core.md). The program's one copy: the blast seg8:0x5ab0 writes it
    // through EffectCtx::hit_alerts (0 around its dispatcher call when the entry's frame counter is
    // not 0) and the dispatcher reads it at seg8:0x616a and seg8:0x6589 [BYTES DGROUP:0xb0c
    // seg8:0x5b88 seg8:0x5b99 seg8:0x5bb8 seg8:0x616a seg8:0x6589].
    std::int16_t hit_alerts = 1;
    // DGROUP:0x104c: the player takes no damage while it is set (the HUD's god_mode; F8, law.md);
    // DGROUP:0x95a6, the MASTER.SHP block's handle, set between seg14:0x3eda and
    // seg14:0x4074 (the placement's bracket) and 0 in the wave, where seg8:0x2cd8's design
    // recompute runs (globals.md DGROUP:0x95a6; design_words.h design_band_recompute) [BYTES
    // seg14:0x3f8b-0x3fa1 seg14:0x407e-0x40ca seg9:0x6883 seg9:0x6890 seg8:0x2d23];
    // DGROUP:0x8e30, a Demon's Gate deadline [OPEN]; DGROUP:0x9530, the left monitor's mode in
    // the visit (visit.h VisitState::left_mode), whose values are [OPEN].
    std::int16_t god_mode = 0;
    std::int16_t shp_loaded = 0;
    // The seg18 mode's lock-out scale (s1-hit-verify.md 22, CORRECTED) reads DGROUP:0x90f4, the
    // game state (globals.md), and the byte DGROUP:0xa198. The collisions run in state 1's frame,
    // so the port holds 1 for the state [DESIGN ADR 0016 decision 6]; DGROUP:0xa198 is 0 in the
    // image [BYTES DGROUP:0xa198] and its writer is the seg18 mode's [OPEN M6].
    std::int16_t screen_state = 1;
    std::uint8_t ba198 = 0;
    std::uint32_t w8e30 = 0;
    std::int16_t left_mode = 0;
    Rect16 square;  // DGROUP:0x5160, the caller's square
    Rect16 box;     // DGROUP:0x5148, the search box
    Rect16 other;   // DGROUP:0x5150, the candidate's square
    Rect16 meet;    // DGROUP:0x5158, IntersectRect's output
    std::array<Pool5Entry, 32> pool5{};
    std::array<std::int16_t, 32> pod_ship{};        // DGROUP:0x856a + 0x34·rec: the ship pod rec came from
                                                    // (effects.h PodRecord::rec; structs.md)
    // The icon fragments of seg7:0x2768 (DGROUP:0x57c3, DGROUP:0x6038) are World's (IconRecord::
    // fragment, World::fragment_icon).
    Pool5Entry pool5_scratch{};  // what fuel_balls.h pool5_entry gives outside pool5, zeroed at each such access
};
// The DGROUP word DGROUP:0x9406 + 2·pool for a pool index past the 21 in-use counts: the words
// that follow DGROUP:0x9430 (pool 21) ... DGROUP:0x9444 (pool 31). seg7:0x5090's guard reads it
// for the B party of the last hit; a gun hit's B pool is 30, so the guard reads DGROUP:0x9442,
// the collision word eA (s2-gun.md 6.1, claim 58) [BYTES seg7:0x509f-0x50ac]. Other pools read 0
// [OPEN].
struct CollideCtx;
std::int16_t in_use_word(const CollideCtx& x, int pool);
// ADR 0015 decision 1: the wave start's reset of the pair orientation [DESIGN ADR 0015].
inline void reset_collide_wave(CollideGlobals& c) { c.orientation = 0; }

// Shot slot k as seg8:0x45e0 reads it, from the World's shot_state() (shots.h); a k outside the
// nine slots reads zeros [DESIGN].
ShotSlotView shot_view(const World& w, int k);
// The weapon table's word DGROUP:0x2f54 + 0x50·w + off, from the World's mutable copy missile.h
// missile_state().words, filled from hud::WeaponTable at each game's entry (rescale.h reset_game_images).
std::int16_t weapon_word(const World& world, int w, int off);

// seg7:0x233c's crack overlay [BYTES seg7:0x23cf-0x24a1]: two BitBlts onto the
// strip DC DGROUP:0x3a02 at (dest_x, dest_y), side x side, from a compatible DC holding graphic
// "CRACKS" (DGROUP:0xb8b, seg10:0x6d38), MERGEPAINT 0xbb0226 from x = (frame + 3)·side, then
// SRCAND 0x8800c6 from x = frame·side, y 0, frame = damage / 70. With amount != 0 the graphic
// first goes through seg10:0x6308(-1, -1, bitmap) [OPEN: that routine; the gap and side are the
// record's +0x24 and +0x22]; with amount 0 the gap is 6 and the side 32, unscaled.
struct CrackPlan {
    int rec = 0;
    bool scaled = false;            // amount != 0: the seg10:0x6308 pass
    std::int16_t gap = 0, side = 0;
    std::int16_t frame = 0;
    std::int16_t dest_x = 0, dest_y = 0;  // ((gap + side)·rec + gap, gap)
    std::int16_t src_merge_x = 0;   // (frame + 3)·side, MERGEPAINT
    std::int16_t src_and_x = 0;     // frame·side, SRCAND
};
constexpr std::uint32_t kRopMergePaint = 0x00bb0226;
constexpr std::uint32_t kRopSrcAnd = 0x008800c6;
constexpr std::uint32_t kRopSrcCopy = 0x00cc0020;
// seg7:0x2768's pictures [BYTES seg7:0x2a20-0x2c82]: for each fragment q (pool-1
// record rec[q]): PatBlt(bitmap, 0, 0, side, side, BLACKNESS); BitBlt(bitmap, piece_at,
// piece_at, piece, piece, the "piece" graphic DGROUP:0xb92 through seg10:0x6d38 and
// seg10:0x6308(-1, -1), 0, 0, SRCCOPY); BitBlt(bitmap, quad_at, quad_at, quad, quad, strip DC
// DGROUP:0x3a02, src_x[q], src_y[q], SRCCOPY).
struct FragmentPlan {
    int icon = 0;
    std::array<int, 4> rec{};
    std::int16_t side = 0;          // 2·gap + piece, gap = (6 << Size) >> 1
    std::int16_t piece_at = 0, piece = 0;  // gap, (20 << Size) >> 1
    std::int16_t quad_at = 0, quad = 0;    // gap + ((2 << Size) >> 1), piece - ((4 << Size) >> 1)
    std::array<std::int16_t, 4> src_x{}, src_y{};
};

// The calls out of the collision and damage routines.
class CollideHost {
public:
    virtual ~CollideHost() = default;
    // seg10:0x754a(id, pool, rec, mode).
    virtual void sound(int id, int pool, int rec, int mode) { (void)id, (void)pool, (void)rec, (void)mode; }
    // seg10:0x7944(id, pool, rec, mode, far design + 0x93): a design's sound; its body is [OPEN]
    // (sound.md); the default plays a positive id through sound() [OPEN formats.md SHP +0x1f].
    virtual void design_sound(int id, int pool, int rec, int mode) {
        if (id > 0 && id != 0xffff) sound(id, pool, rec, mode);
    }
    // seg3:0x6ec(ship, pool, rec, code): a message (the HUD's message display).
    virtual void message(int ship, int pool, int rec, int code) { (void)ship, (void)pool, (void)rec, (void)code; }
    // seg10:0x744c(id): seg10:0x754a(0x69, 0, 0, 0), then seg10:0x754a(id, 0, 0, 0) unless id is
    // 0x69 (sound.md) [BYTES seg10:0x745f seg10:0x7465 seg10:0x7475].
    virtual void play(int id) {
        sound(0x69, 0, 0, 0);
        if (id != 0x69) sound(id, 0, 0, 0);
    }
    // ---- The calls of the attack reaction and the death bookkeeping that other
    // parts of the port own. The attitude routines themselves are ported (relations.h,
    // ship_react.h) and the contact code calls them directly.
    // seg13:0xb6f2(ship, crime), the crime report (law.h crime_report_program); the default does
    // nothing.
    virtual void crime_report(int ship, int code) { (void)ship, (void)code; }
    // seg13:0xadbe(ship, kind, msg), the call-in (callin.h call_in_program): the AX word the
    // callers test with `or ax, ax`; the default refuses (0).
    virtual std::int16_t call_in(int ship, int kind, int msg) { return (void)ship, (void)kind, (void)msg, 0; }
    // seg3:0xf4(ship, pool, rec): (pool, rec) becomes the ship's target (+0x3e/+0x40), the
    // player's with its notice (hud/program.h set_target).
    virtual void set_target(int ship, int pool, int rec) { (void)ship, (void)pool, (void)rec; }
    // seg13:0x915c(ship) (also from the key handler seg11:0x6ff7): the command "challenge my
    // target" (pilots.md; commands.h challenge_command).
    virtual void challenge_command(int ship) { (void)ship; }
    // DGROUP:0x2384 = t, the music's hold (update.h FrameGlobals::music_due) [BYTES seg4:0x7649-0x7653].
    virtual void music_hold(std::uint32_t t) { (void)t; }
    // DGROUP:0xa76 and PostMessage(DGROUP:0xa7c, WM_PAINT, 0, 0L): seg13:0x2714's repaint of
    // the info display while it shows the ship that changed (relations.h AttitudeOut).
    virtual std::int16_t info_mode() { return 0; }
    virtual void info_paint() {}
    // seg8:0x9028(k, s, pool, rec), the defender's target change to state s (defenders.h
    // defender_target_change on the World's defender_table()).
    virtual void defender_target_change(World& w, int k, int s, int pool, int rec);
    // seg8:0x81f8(pool, rec): the hit goes into the eight-entry hit history the 800 award searches
    // (gate_exit.h push_hit; core.md).
    virtual void push_hit(int pool, int rec) { (void)pool, (void)rec; }
    // seg11:0x947a(pool, rec, w): the object uses the tether weapon w, 2 or 15 (tether.h tether_use).
    virtual void tether_use(int pool, int rec, int w) { (void)pool, (void)rec, (void)w; }
    // seg12:0x3498(tpool, trec, xrec): a tether's hook meets an object (tether.h hook_meets); its 0
    // or 1 is not read here.
    virtual void hook_meets(int tpool, int trec, int xrec) { (void)tpool, (void)trec, (void)xrec; }
    // seg18:0x633c, called when a dead ship explodes on a hit in the Inner Demon subgame [OPEN M6].
    virtual void seg18_633c() {}
    // seg7:0x2080(pool, rec): the pool's in-use count set to its highest live record + 1 (structs.md
    // "In-use counts"); `rec` is never read.
    virtual void recount_in_use(int pool, int rec) { (void)pool, (void)rec; }
    // seg10:0x8b1c and the BitBlt of seg8:0x6725-0x674a: the destroyed course gun `rec` of a race leaves the map
    // (hud/course_picture.h); the default does nothing.
    virtual void course_gun_gone(int rec) { (void)rec; }
    // seg12:0x274a(pool, rec), the generic destroy (the effects' owner).
    virtual void destroy(int pool, int rec) { (void)pool, (void)rec; }
    // The far call through a record's `on_destroy` (+0x66) from seg7:0x2652 [BYTES seg7:0x26b1]
    // (the program's: combat_host_win32.cpp call_on_destroy).
    virtual void on_destroy(int pool, int rec) { (void)pool, (void)rec; }
    // seg7:0x5b68(pool, rec, arg), a smoke puff: the pod's expiry seg12:0x6a60 makes five
    // [OPEN: seg7:0x5b68 is not ported; the default makes none].
    virtual void puff(int pool, int rec, int arg) { (void)pool, (void)rec, (void)arg; }
    // seg16:0x8e4(pool, ship), the ship's on_destroy (the death's owner).
    virtual void ship_destroyed(int pool, int ship) { (void)pool, (void)ship; }
    // PatBlt(DGROUP:0x13dc, x, y, w, h, BLACKNESS) of seg7:0x51f9.
    virtual void erase(int x, int y, int w, int h) { (void)x, (void)y, (void)w, (void)h; }
    // seg8:0x2cd8's picture part, run once per tear (work/analysis/m4/s5-sheet.md 1.2-1.4,
    // verified claims 2, 6-10): with `make_debris` (DGROUP:0x92e4 = 0) the first entry of the
    // table DGROUP:0x9176 whose counter is 0 gets the torn wing's strip and ordinal 15 runs with
    // its flag set; with no free entry, or without `make_debris`, ordinal 15 runs with flag 0
    // (the cut only) [BYTES seg8:0x2d96 seg8:0x33d7-0x33e9 seg8:0x309a-0x30d9 seg8:0x343d-0x3482].
    // `cut` is ordinal 15's side, seg8:0x2cd8's [bp-4]: 1 when wing +0xac goes. True when a
    // debris entry was set up, and seg8:0x2cd8 then plays sound 0x6a [BYTES seg8:0x33c2
    // seg8:0x33cd]. The program's host runs debris.h wing_picture; the default does nothing.
    virtual bool wing_picture(int ship, int cut, bool make_debris) {
        return (void)ship, (void)cut, (void)make_debris, false;
    }
    // seg13:0x6716(ship), the flame off after the thruster fails (flight.h ship_touched).
    virtual void flame_off(int ship) { (void)ship; }
    // An on_damage the port does not run here (seg7:0x233c, seg7:0x2652, seg16:0x85e, ...):
    // its result [OPEN].
    virtual std::int16_t other_damage(std::uint32_t handler_id, int pool, int rec, std::int16_t a) {
        return (void)handler_id, (void)pool, (void)rec, (void)a, 0;
    }
    // Shot slot k of DGROUP:0x6098: the default reads the World's shot_state() (shots.h).
    virtual ShotSlotView shot(const World& w, int k) { return shot_view(w, k); }
    // W(w)+0x24, how weapon w ends, DGROUP:0x2f78 + 0x50·w: the default reads weapon_word(w, ww::kEnd),
    // the World's weapon words.
    virtual std::int16_t weapon_end(const World& world, int w) { return weapon_word(world, w, ww::kEnd); }
    // ---- the icon's on_damage seg7:0x233c and its shatter (damage.h)
    // seg7:0x233c's crack overlay on the icon strip DC DGROUP:0x3a02 (the picture both the
    // icon's sprite and its column row are cut from) [BYTES seg7:0x23cf-0x24a1].
    virtual void icon_crack(const CrackPlan& p) { (void)p; }
    // seg7:0x65aa(pool, rec): the object redrawn where the HUD shows it: icon column row, watch
    // window, left display (core.md).
    virtual void refresh_object(int pool, int rec) { (void)pool, (void)rec; }
    // seg7:0x5ae8(rec, 0): an icon gone, the capture counters' routine (capture.h icon_counted); the
    // default does nothing.
    virtual void icon_gone(int rec, int arg) { (void)rec, (void)arg; }
    // seg7:0x2768's bitmaps: fragment k of icon rec in pool-1 record r gets a fresh
    // CreateCompatibleBitmap(DGROUP:0x13dc, side, side) at DGROUP:0x4e94 + 2r [BYTES
    // seg7:0x29ce-0x2a20], then the quadrant pictures of the plan [BYTES seg7:0x2a47-0x2c82].
    virtual void fragment_bitmap(int r, std::int16_t side) { (void)r, (void)side; }
    virtual void fragment_pictures(const FragmentPlan& p) { (void)p; }
    // The design words of design n; the default reads the World's.
    virtual DamageDesign design(const World& w, int n) { return design_from_world(w, n); }
};

struct FrameGlobals;

// What the collision routines touch.
struct CollideCtx {
    World& w;
    WaveGlobals& g;        // now, the roles, the player, the modes (synced from World)
    CollideGlobals& c;
    CollideHost& h;
    const ViewState& view;
    const VisibilityGlobals* vis = nullptr;  // DGROUP:0x507c / 0x50e0, null: an empty list
    shell::Rng& rng;
    std::int16_t& collider_pool;  // DGROUP:0x943a, the colliding mover's pool
    std::int16_t& collider_rec;  // DGROUP:0x943c, its record
    std::int16_t& rock_heat;  // DGROUP:0x9454, the moving rock's heat
};

// seg8:0x50aa(pool·256 + rec): the first object the caller collides with, pool·256 + rec, or
// 0xffff [BYTES seg8:0x50aa-0x5467]. In a race with `Detail` above 1 a caller off the screen is tested too,
// against the ships off the screen, whose screen points are made anew for it [BYTES seg8:0x50e1-0x5221].
std::uint16_t find_pair(CollideCtx& x, std::int16_t pr);
// seg8:0x6afa(C, K): 1 for a hit, with both `collided` words set and the parties stored
// [BYTES seg8:0x6afa-0x6f37].
int pair_test(CollideCtx& x, std::int16_t c, std::int16_t k);
// seg8:0x546c(mass, extent + 2, &vy, &vx, hit): the caller's damage, or -1 [BYTES
// seg8:0x546c-0x5aab].
std::int16_t respond(CollideCtx& x, std::int16_t mass, std::int16_t ext2, std::int16_t* vy,
                     std::int16_t* vx, std::uint16_t hit);
// seg8:0x698a(flag) (party A) and seg8:0x6a44(flag) (party B) [BYTES seg8:0x698a-0x6a43
// seg8:0x6a44-0x6af9].
void tail_a(CollideCtx& x, int flag);
void tail_b(CollideCtx& x, int flag);
// seg8:0x5df2(T pool, T rec, X pool, X rec, a): the hit dispatcher; on_damage's result
// [BYTES seg8:0x5df2-0x6989].
std::int16_t dispatch(CollideCtx& x, int tp, int tr, int xp, int xr, std::int16_t a);
// The far call through T's on_damage (+0x5e) of seg8:0x647c [BYTES seg8:0x647c]. The tank's
// seg12:0xdc4 is tank.h tank_damage.
std::int16_t call_on_damage(CollideCtx& x, int pool, int rec, std::int16_t a);
// The far call through a record's `on_destroy` (+0x66) [BYTES seg7:0x26b1 seg12:0xe30
// seg12:0x6b95]: seg7:0x2e02 (effects.h pickup_destroyed) and seg12:0x6a60 (pods.h
// pod_destroyed) run here; every other handler goes to CollideHost::on_destroy.
void run_on_destroy(CollideCtx& x, int pool, int rec);
// seg8:0x7be8(pool, rec, a, res): the kill scorer [BYTES seg8:0x7be8-0x7cdf].
void kill_score(CollideCtx& x, int pool, int rec, std::int16_t a, std::int16_t res);
// seg8:0x99ce(T pool, T rec, credit pool, credit rec, res) [BYTES seg8:0x99ce-0x9ab6]: after a hit on
// T its first defender turns on the attacker (defenders.h defender_hit_tail); `res` is not read.
void defender_hit_tail(CollideCtx& x, int tp, int tr, int cp, int cr, std::int16_t res);
// seg8:0x2bbe(x, y): a screen point to the world, the DGROUP:0x9130 = 0 path
// [BYTES seg8:0x2bcd-0x2c7b]; the seg18 path (seg8:0x2c7d) is [OPEN] and returns (x, y).
ScreenPoint screen_to_world(const ViewState& v, std::int16_t x, std::int16_t y, std::int16_t inner_demon);

// The two persistent kill-scorer tables (globals.md "Kill scorer") [BYTES DGROUP:0xb0e DGROUP:0xb38].
std::int16_t kill_points(int pool);
std::int16_t kill_weight(int pool);

// Record access with the port's guard: an index outside the storage reads and writes a scratch
// record, where the original reads past its block; a World that is only read gives a record that is
// always 0. Each guard logs once (world.h guard_todo) [DESIGN ADR 0016 decision 2].
ObjectRecord& obj(World& w, int pool, int rec);
const ObjectRecord& obj(const World& w, int pool, int rec);
ShipRecord& ship_at(World& w, int i);
const ShipRecord& ship_at(const World& w, int i);

}  // namespace is::world
