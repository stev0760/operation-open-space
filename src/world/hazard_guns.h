// The pool-8 records past the gate posts, part two: the gun classes' routine seg12:0x5636 (GUN
// TURRET, MINE LAYER, MISSILE LAUNCHER, FLAME THROWER, FAN, SNOW BLOWER, DOUGHNUT LAUNCHER,
// BATTERY LAUNCHER), with its target choice seg12:0x6706, its turn seg12:0x67e8, its weapon use
// seg12:0x6dea and the FAN's blow, suck and dust marks (docs/re/hazards.md 3.7, 3.8, 3.11;
// work/analysis/m5/s5-hazards.md 4.2, 4.3 with s5-hazards-verify.md claims 34-53 and its
// Omissions; s6-images-verify.md correction 35).
//
// The entry's fields are hazard_blocks.h HazardEntry's, the pool-8 mover that dispatches here is
// hazard_blocks.h move_hazard_pool, the fire permission seg12:0x6ed8 is places.h may_fire. The
// launcher, the ball creator and the gun shot are the ports of missile.h, fuel_balls.h and
// shots.h, reached through GunHost. A gun class destroyed is the dispatcher's and the generic
// break-up's (collide.h dispatch, effects.h pickup_destroyed: pool 8 cuts its pieces from the
// entry's image slot and plays FLANGE 0x1a).
//
// 16-bit arithmetic as the original's (ADR 0013 decision 7), the RTL's 32-bit products and
// quotients where it calls seg5:0x314 and seg5:0x110 (line.h). Portable, no Win32.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace is::world {

struct UpdateCtx;
struct ObjectRecord;
struct WaveGlobals;
class World;

// ---- constants [BYTES seg12:0x5645-0x5650 seg12:0x57a4 seg12:0x574d seg12:0x57fa seg12:0x5806
// seg12:0x5816 seg12:0x581c seg12:0x5f2d seg12:0x608e seg12:0x6112 seg12:0x622e seg12:0x674a
// seg12:0x67cd seg12:0x596a seg12:0x5972 seg12:0x59aa seg12:0x5ae2 seg12:0x5aea seg12:0x5b04-0x5b12
// seg12:0x5df3 seg12:0x5dfb seg12:0x5e0e seg12:0x5e14 seg12:0x5e1d]
constexpr std::int16_t kGunCallsWrap = 4;          // DGROUP:0xd16 back to 0 above 4
constexpr std::int16_t kGunSpeedLimit = 0x1e;      // seg8:0x1d54(key, 30) of a moving gun
constexpr std::int16_t kGunNoTarget = 20000;       // entry +0x2c with no target (0x4e20)
constexpr std::int16_t kGunTargetCells = 700;      // seg12:0x6706 takes a ship nearer than 700 cells
constexpr std::int16_t kGunSmokeAbove = 60;        // the damage smoke needs a percentage above 60
constexpr std::int16_t kGunChaseCells = 250;       // a moving gun further than this aims away (mode 5)
constexpr std::int16_t kGunFireCells = 200;        // the fire range outside a race (0xc8)
constexpr std::int16_t kRaceFireCells = 300;       // and in one, to which the ship's approach adds [BYTES seg12:0x6086]
constexpr std::int16_t kRaceLeadCells = 400;       // a race's gun leads a target no further than this [BYTES seg12:0x6923]
constexpr std::int16_t kGunChaseLife = 16;         // the weapon's life argument in mode 5 (0x10)
constexpr std::int16_t kFanReach = 400;            // objects and shots within 400 cells (0x190)
constexpr std::int16_t kFanObjectFloor = 70;       // an object's distance is at least 70 (0x46)
constexpr std::int16_t kFanObjectForce = 2500;     // 0x9c4
constexpr std::int16_t kFanShotFloor = 40;         // a shot's and a mark's distance at least 40 (0x28)
constexpr std::int16_t kFanDustReach = 1000;       // marks within 1000 cells (0x3e8)
constexpr std::int32_t kFanDustScale = 50000;      // 0xc350

// The weapon words of a gun record (entry +0x0a) the routine tests by value: the FAN's spin
// directions, the GUN TURRET's weapon, and the two balls of the ball creator [BYTES
// seg12:0x586f-0x587b seg12:0x6102 seg12:0x6e11 seg12:0x6e3b].
constexpr std::int16_t kFanBlows = -1;
constexpr std::int16_t kFanSucks = -3;
constexpr std::int16_t kWeaponTurret = 1;  // RING OF DEATH in the table; the turret fires gun shots
constexpr std::int16_t kWeaponSnowballs = 4;
constexpr std::int16_t kWeaponFireballs = 5;

// The aim modes of seg12:0x67e8: towards the target's bearing, or away from it (a moving gun
// far from its target backs off and fires behind it) [BYTES seg12:0x5f44 seg12:0x5f4b
// seg12:0x6875-0x6894].
enum GunAimMode : std::int16_t {
    kAimToward = 2,
    kAimAway = 5,
};

// ---- the state beyond the pools

// A FAN's dust mark DGROUP:0x6938 + 16k, k < DGROUP:0x94a0 = (Detail + 1)/2 + 2 (2 ... 4): the
// world point, the screen point it was last drawn at (the pool-8 mover's erase pass reads it with
// age and life), its velocity, its age and its life in frames [BYTES seg12:0x5bbc-0x5ef8
// seg12:0x6416-0x644a].
struct DustMark {
    std::int16_t x = 0, y = 0;          // +0x0 / +0x2 (DGROUP:0x6938 / 0x693a)
    std::int16_t scr_x = 0, scr_y = 0;  // +0x4 / +0x6 (DGROUP:0x693c / 0x693e)
    std::int16_t vx = 0, vy = 0;        // +0x8 / +0xa (DGROUP:0x6940 / 0x6942)
    std::int16_t age = 0, life = 0;     // +0xc / +0xe (DGROUP:0x6944 / 0x6946)
};
static_assert(sizeof(DustMark) == 16, "hazards.md 3.8: the 16-byte mark");
// The BSS holds five marks between DGROUP:0x6938 and the re-target clock DGROUP:0x6988; a
// Detail of 0 ... 3 uses 2 ... 4 of them. A count above five (a hand-edited Detail of 7 or more)
// would reach DGROUP:0x6988 in the original; the port stops at five and logs once [DESIGN
// ADR 0016 decision 2].
constexpr int kDustMarks = 5;
using DustMarks = std::array<DustMark, kDustMarks>;

// The words of seg12:0x5636 that no pool or table holds: the call counter DGROUP:0xd16 (0 in the
// image), shared by every gun record of every wave, and the marks (BSS). Neither is reset between
// waves, so the marks a FAN wave leaves with 0 < age < life are blacked by the pool-8 mover's
// erase pass in every later wave until a FAN runs again (hazards.md 3.8) [BYTES seg12:0x5645
// DGROUP:0xd16]. World::gun_words holds the program's one copy (DGROUP lives once, as the World).
struct GunWords {
    std::int16_t calls = 0;  // DGROUP:0xd16, 0 ... 4
    DustMarks marks{};       // DGROUP:0x6938
};

// ---- the calls out

// The defaults reach the port's routines on the frame's World; tests override them.
class GunHost {
public:
    virtual ~GunHost() = default;
    // seg12:0x6ed8(r), cdecl: places.h may_fire with the frame's rand() and seg8:0x29ea.
    virtual bool may_fire(UpdateCtx& c, World& w, int r);
    // seg13:0x1fc2(pool, r), Pascal: shots.h object_shot on the frame's shot slots.
    virtual void gun_shot(UpdateCtx& c, World& w, int pool, int r);
    // W(weapon)+0x0a != 0 (missile.h ww::kKind of missile_state().words): the launcher takes it.
    virtual bool launched(const World& w, int weapon);
    // seg11:0x7c12(weapon, pool, rec), Pascal: missile.h launch with linked_missile_host().
    virtual void launch(UpdateCtx& c, World& w, int weapon, int pool, int rec);
    // seg12:0x2db6(pool, rec, heading, life, kind), Pascal: the FIREBALL or SNOWBALL creator
    // (fuel_balls.h spawn_fuel_ball through linked_missile_host().pool5_shot).
    virtual void ball(World& w, int pool, int rec, int heading, int life, int kind);
    // The weapon use's other cases, which no class of the table reaches: 1 seg11:0x8a42 RING OF
    // DEATH, 2 and 15 seg11:0x947a, 3 seg11:0x9fdc, 13 seg11:0x9078 (linked_missile_host()'s
    // named calls) and 23 seg11:0x9daa (unported, logged once) [BYTES seg12:0x6e60-0x6ecc].
    virtual void other_weapon(World& w, int weapon, int pool, int rec);
    // seg7:0x5b68(pool, rec, arg), cdecl: the frame host's puff.
    virtual void smoke(UpdateCtx& c, int pool, int rec, int arg);
    // ---- a race's rules (races.md "Flags, walls and guns in the wave")
    // seg12:0x6706's race branch: the ship furthest on (seg4:0x8c80, race.h race_leader), however far away, while it has
    // not finished; else -1. Once it has, the guns are idle [BYTES seg12:0x6714-0x6747].
    virtual std::int16_t race_target(UpdateCtx& c, World& w, int r);
    // seg12:0x6902(r, target rec), the heading while the race runs: further than kRaceLeadCells the plain turn
    // seg12:0x67e8 (turn_gun), nearer one step toward where a shot would meet the ship, at the speed of the gun's weapon
    // [BYTES seg12:0x6902-0x6a5e].
    virtual std::int16_t race_aim(UpdateCtx& c, World& w, int r, int target_rec, std::int16_t frame);
    // The race's fire range in cells: kRaceFireCells and one and a half times the speed at which the target comes nearer,
    // in units a frame; 0 while no race runs, so that the guns hold their aimed fire in the line-up and after the end
    // [BYTES seg12:0x5fd5-0x608c].
    virtual std::int16_t race_fire_range(UpdateCtx& c, World& w, int r);
};

// ---- the routine and its steps

// seg12:0x5636(r), kind 2 (Pascal `retf 2`) [BYTES seg12:0x5636-0x6339]; the pool-8 mover
// calls it for every gun record in `state` 0 (hazards.md 3.7):
//  1. DGROUP:0xd16 counts the calls 0 ... 4;
//  2. the re-target when the clock DGROUP:0x6988 lies before now or the target left play
//     (DGROUP:0x949a = 1, seg12:0x6706, the distance, the burst roll);
//  3. a moving gun (`fixed` 0) brakes and moves one step;
//  4. off screen outside a race: only the collision;
//  5. the smoke of a gun damaged past 60 %;
//  6. damaged past half its strength, held by a hit (entry +0x04 after now) or a FAN: the spin
//     of one heading (the FAN's ±1 by its weapon), then the FAN's blow and its marks; otherwise
//     the aim and fire in the shared window (DGROUP:0x949c = 1), or the turret's burst;
//  7. the draw from the entry's image slot, cell frame·(size + gap) + gap;
//  8. the collision, on screen and not `collided`, or any race record.
void move_gun_hazard(UpdateCtx& c, World& w, GunWords& gw, GunHost& h, int r);
// The same on the World's gun_words and a GunHost of the defaults.
void move_gun_hazard(UpdateCtx& c, World& w, int r);

// seg12:0x6706(8, r) outside a race (Pascal `retf 4`) [BYTES seg12:0x674a-0x67da]: the nearest
// ship 0 ... DGROUP:0x9316 (inclusive) in `state` 0 by seg8:0x285a, a strictly nearer one
// replacing (any team, the player included, no cloak test); (DGROUP:0x9324 << 8) | ship when it
// lies nearer than 700 cells, else -1.
std::int16_t nearest_ship(World& w, const WaveGlobals& g, int r);

// The spin step of seg12:0x5884-0x58e0: weapon + 2 for the FAN (+1 blowing, -1 sucking), 1 for
// any other gun; the heading wraps 0 ... 15 (below 0 to 15, above 15 to 0).
std::int16_t gun_spin_step(std::int16_t weapon);
void spin_gun(ObjectRecord& o, std::int16_t weapon);

// seg12:0x67e8(hy, hx, ty, tx, mode, frame) (Pascal `retf 0xc`) [BYTES seg12:0x67e8-0x68ff]: one
// heading step from `frame` towards seg8:0x19b0's bearing of the target (mode 2) or of its
// opposite (mode 5), dx and dy taken across the world's half size, the shorter way round; a gap
// of 9 or more steps turns the other way. A bearing outside 0 ... 15 keeps `frame`. A mode
// other than 2 and 5, which no caller passes, leaves the bearing unset in the original; the
// port keeps `frame` and logs once [DESIGN ADR 0016 decision 1].
std::int16_t turn_gun(std::int16_t hazard_x, std::int16_t hazard_y, std::int16_t target_x, std::int16_t target_y,
                      std::int16_t mode, std::int16_t frame);

// The damage percentage of the smoke, min(lo16(100·damage)/(max_damage/2), 100) (16-bit `imul`
// and `idiv`, max_damage/2 toward zero) [BYTES seg12:0x57ce-0x57f7]; nothing when the division
// faults in the original (max_damage/2 = 0) [DESIGN ADR 0016 decision 4].
std::optional<std::int16_t> gun_damage_percent(std::int16_t damage, std::int16_t max_damage);

// A velocity change of the FAN's pushes: the low words of the RTL quotients.
struct VelocityStep {
    std::int16_t vx = 0, vy = 0;
};
// The push on a visible object at distance d (cells, seg8:0x285a) with (dx, dy) = object − FAN,
// s = ±1 [BYTES seg12:0x5972-0x5a37]: d at least 70; f = (s·2500/d)/((mass + 100)/100), and
// (2f)/3 for s < 0; v += (dx·f)/d, (dy·f)/d. Nothing when (mass + 100)/100 is 0, where the
// original divides by zero [DESIGN ADR 0016 decision 4]. The caller tests d < 400.
std::optional<VelocityStep> fan_object_push(std::int32_t s, std::int16_t d, std::int16_t dx, std::int16_t dy,
                                            std::int16_t mass);
// The push on a live gun shot's head [BYTES seg12:0x5aea-0x5b8e]: d at least 40; f =
// (s·(max(150·level, 3000) + 1500)/d)/2; v += (dx·f)/d, (dy·f)/d.
VelocityStep fan_shot_push(std::int32_t s, std::int16_t d, std::int16_t dx, std::int16_t dy, std::int16_t level);
// The pull on a live dust mark [BYTES seg12:0x5dfb-0x5ebc]: d at least 40; F = s·((1000 −
// d)²/(50000·(12 − min(level, 10))) + 1); v += (dx·F)/d, (dy·F)/d with (dx, dy) = mark − FAN.
VelocityStep fan_dust_pull(std::int32_t s, std::int16_t d, std::int16_t dx, std::int16_t dy, std::int16_t level);

// The recoil of a fired gun on one axis, h the heading table's word for its heading
// (DGROUP:0x1050 / 0x1052 + 4·frame) [BYTES seg12:0x6124-0x61cc]: mode 5 subtracts (lo8(h) << 8)
// / mass, mode 2 (h << 7) / mass (16-bit `shl`, `idiv` toward zero). Nothing when mass is 0
// (or the quotient overflows), a divide trap in the original [DESIGN ADR 0016 decision 4].
std::optional<std::int16_t> gun_recoil(std::int16_t heading_word, std::int16_t mass, std::int16_t mode);

}  // namespace is::world
