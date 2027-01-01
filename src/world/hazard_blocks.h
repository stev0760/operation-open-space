// The pool-8 records past the gate posts, part one: the side-table entry with its fields named,
// the pool-8 mover seg12:0x633e that dispatches every record, and the block classes' routine
// seg12:0x390e (the FIRE BLOCK and the SNOW BLOCK) (docs/re/hazards.md 3.3, 3.6, 3.11). The gun
// classes' routine seg12:0x5636 is src/world/hazard_guns.h, the special places and the fire
// permission seg12:0x6ed8 are src/world/places.h. Portable, no Win32.
#pragma once

#include <cstdint>

#include "world/sprite.h"  // ToScreen
#include "world/world.h"

namespace is::world {

struct UpdateCtx;

// ---- the pool-8 entry DGROUP:0x3d50 + 0x34·k (hazards.md 3.3)

// The kind word +0x1c (DGROUP:0x3d6c), which the pool-8 mover dispatches on [BYTES
// seg12:0x63a1-0x6406 seg9:0x18b4 seg9:0x1bd2].
enum HazardKind : std::int16_t {
    kHazardKindNone = 0,
    kHazardKindBlock = 1,     // FIRE BLOCK, SNOW BLOCK (and the race's COURSE FLAG and WALL)
    kHazardKindGun = 2,       // the gun classes 5-12, GUN TURRET ... BATTERY LAUNCHER
    kHazardKindGatePost = 3,  // records 0 ... 2g - 1, the gates' posts (update.h move_gate)
};

// The byte offset of each field in the 0x34-byte entry, stated once. World::pool8 keeps the
// entry as its 0x1a words (world.h Pool8Entry), because the target display, the briefing's
// phases 8 and 9 and the pilots' goal costs read it by offset at the ADR 0016 sites; code names
// the fields through HazardEntry below.
struct HazardEntryLayout {
    static constexpr int kNextFire = 0x00;      // dword DGROUP:0x3d50
    static constexpr int kHoldUntil = 0x04;     // dword DGROUP:0x3d54
    static constexpr int kCoin = 0x08;          // DGROUP:0x3d58
    static constexpr int kWeapon = 0x0a;        // DGROUP:0x3d5a
    static constexpr int kBallLife = 0x0c;      // DGROUP:0x3d5c
    static constexpr int kFireRandom = 0x0e;    // DGROUP:0x3d5e
    static constexpr int kFireBase = 0x10;      // DGROUP:0x3d60
    static constexpr int kBurst = 0x18;         // DGROUP:0x3d68
    static constexpr int kBurstCount = 0x1a;    // DGROUP:0x3d6a
    static constexpr int kKind = 0x1c;          // DGROUP:0x3d6c
    static constexpr int kImageSlot = 0x1e;     // DGROUP:0x3d6e
    static constexpr int kGraphicA = 0x20;      // DGROUP:0x3d70
    static constexpr int kGraphicB = 0x22;      // DGROUP:0x3d72
    static constexpr int kTargetPool = 0x26;    // DGROUP:0x3d76
    static constexpr int kTargetRec = 0x28;     // DGROUP:0x3d78
    static constexpr int kImageKey = 0x2a;      // DGROUP:0x3d7a
    static constexpr int kTargetCells = 0x2c;   // DGROUP:0x3d7c
    static constexpr int kAngle = 0x2e;         // DGROUP:0x3d7e
    static constexpr int kClass = 0x30;         // DGROUP:0x3d80
    static constexpr int kPlace = 0x32;         // DGROUP:0x3d82
    static constexpr int kSize = 0x34;          // the stride [BYTES seg9:0x1672]
};

// One entry of the side table with its fields named: a view of World::pool8[k]'s words.
// `Words` is Pool8Entry (the word accessors return std::int16_t&, the setters compile) or
// const Pool8Entry (the word accessors return the value). Words +0x12 ... +0x17, +0x24 and +0x25
// are never read or written and have no accessor [BYTES seg9:0x1cfa seg15:0x1c70 seg15:0x1c88].
template <class Words>
class BasicHazardEntry {
public:
    explicit BasicHazardEntry(Words& words) : words_(&words) {}

    // +0x00 (dword): a block's next fire time, now + rand() % fire_random + fire_base; 0 at the
    // placement [BYTES seg9:0x1cfa seg12:0x3c9e seg12:0x3d16].
    std::uint32_t next_fire() const { return dword(HazardEntryLayout::kNextFire); }
    void set_next_fire(std::uint32_t t) const { set_dword(HazardEntryLayout::kNextFire, t); }
    // +0x04 (dword): held until: a gun class neither aims nor fires before it; every hit
    // dispatch on a pool-8 target writes it [BYTES seg8:0x6977 seg8:0x7b18 seg11:0x9e98 seg12:0x5869].
    std::uint32_t hold_until() const { return dword(HazardEntryLayout::kHoldUntil); }
    void set_hold_until(std::uint32_t t) const { set_dword(HazardEntryLayout::kHoldUntil, t); }
    // +0x08: rand() % 2 at the placement; its one reader computes into a dead register
    // [BYTES seg9:0x1d44 seg12:0x3d1e].
    decltype(auto) coin() const { return words_->at(HazardEntryLayout::kCoin); }
    // +0x0a: the weapon, the class byte +3 sign-extended; the FAN's -1 (blows) or -3 (sucks)
    // [BYTES seg9:0x191e seg9:0x1a96 seg9:0x1b84].
    decltype(auto) weapon() const { return words_->at(HazardEntryLayout::kWeapon); }
    // +0x0c: a block's balls' life argument, min((wave + 5)·3, 22) [BYTES seg9:0x1d26 seg12:0x3d53].
    decltype(auto) ball_life() const { return words_->at(HazardEntryLayout::kBallLife); }
    // +0x0e: the random part of a block's fire interval, rand() % ((wave + 1)·200) + 20
    // [BYTES seg9:0x1d19 seg12:0x3cf8].
    decltype(auto) fire_random() const { return words_->at(HazardEntryLayout::kFireRandom); }
    // +0x10: the fixed part, (rand() % 7)·500 + 600 for weapon 1, else + 1200 [BYTES seg9:0x1cd6
    // seg12:0x3cfc].
    decltype(auto) fire_base() const { return words_->at(HazardEntryLayout::kFireBase); }
    // +0x18: the burst flag, the class byte +4 (the GUN TURRET) [BYTES seg9:0x1a9f seg12:0x5757].
    decltype(auto) burst() const { return words_->at(HazardEntryLayout::kBurst); }
    // +0x1a: the burst count [BYTES seg12:0x577d seg12:0x6265].
    decltype(auto) burst_count() const { return words_->at(HazardEntryLayout::kBurstCount); }
    // +0x1c: HazardKind [BYTES seg12:0x63a5].
    decltype(auto) kind() const { return words_->at(HazardEntryLayout::kKind); }
    // +0x1e: the image slot seg10:0x18b0 returned, written for gun records only; the target
    // display reads it for every record [BYTES seg9:0x1cb3 seg12:0x6296 seg13:0x5d52].
    decltype(auto) image_slot() const { return words_->at(HazardEntryLayout::kImageSlot); }
    // +0x20, +0x22: the graphics A (turning) and B (base), class words +0x0e and +0x10
    // [BYTES seg9:0x1a7c seg9:0x1a84].
    decltype(auto) graphic_a() const { return words_->at(HazardEntryLayout::kGraphicA); }
    decltype(auto) graphic_b() const { return words_->at(HazardEntryLayout::kGraphicB); }
    // +0x26, +0x28: a gun's target pool (-1 none) and record [BYTES seg12:0x56e1 seg12:0x56e8].
    decltype(auto) target_pool() const { return words_->at(HazardEntryLayout::kTargetPool); }
    decltype(auto) target_rec() const { return words_->at(HazardEntryLayout::kTargetRec); }
    // +0x2a: the class byte +1, the image builder's key and colour selector [BYTES seg9:0x1a8d].
    decltype(auto) image_key() const { return words_->at(HazardEntryLayout::kImageKey); }
    // +0x2c: the distance to the target in cells, 20000 for none [BYTES seg12:0x573d seg12:0x621d].
    decltype(auto) target_cells() const { return words_->at(HazardEntryLayout::kTargetCells); }
    // +0x2e: a place member's angle in 1/8 degree; saved at directory +0xfe + 2k [BYTES
    // seg9:0x535c seg12:0x707d].
    decltype(auto) angle() const { return words_->at(HazardEntryLayout::kAngle); }
    // +0x30: the class (hazard_classes.h HazardClassId); -1 for a gate post [BYTES seg9:0x193c
    // seg9:0x1bc8].
    decltype(auto) class_id() const { return words_->at(HazardEntryLayout::kClass); }
    // +0x32: the special place the record belongs to, -1 none [BYTES seg9:0x16c5 seg9:0x16e1
    // seg12:0x6eeb].
    decltype(auto) place() const { return words_->at(HazardEntryLayout::kPlace); }

private:
    std::uint32_t dword(int off) const {
        return static_cast<std::uint16_t>(words_->at(off)) |
               (static_cast<std::uint32_t>(static_cast<std::uint16_t>(words_->at(off + 2))) << 16);
    }
    void set_dword(int off, std::uint32_t v) const {
        words_->at(off) = to_i16(v & 0xffffu);
        words_->at(off + 2) = to_i16(v >> 16);
    }
    Words* words_ = nullptr;
};
using HazardEntry = BasicHazardEntry<Pool8Entry>;
using HazardEntryView = BasicHazardEntry<const Pool8Entry>;

// Entry k of World::pool8. A k outside 0 ... 79 reads a zeroed scratch entry, reset at each such
// access, whose writes are lost; logged once [DESIGN ADR 0016 decision 2] (in the original the
// entry past 79 lies in the class table DGROUP:0x4d90).
HazardEntry hazard_entry(World& w, int k);
HazardEntryView hazard_entry(const World& w, int k);

// seg3:0x1542's string id for a pool-8 record by its kind (entry +0x1c): a gun class's name, word
// +0x12 of its class row (hazard_classes.h hazard_class_row); 362 "Gate Block" for a gate post;
// 363 "Hazard Block" for a block; -1 for any other kind. The target display cuts the name's code
// and the briefing's %D adds 10000 for the plural [BYTES seg3:0x1817-0x183f seg3:0x186c-0x189c].
constexpr std::int16_t kGateBlockName = 362, kHazardBlockName = 363;
std::int16_t hazard_name_id(std::int16_t kind, std::int16_t cls, const HazardClassTable& classes);

// ---- the pool-8 mover seg12:0x633e

// seg12:0x633e, once per wave frame [BYTES seg12:0x633e-0x649f]:
// - the head: the marks' count DGROUP:0x94a0 = (Detail + 1)/2 + 2; the formation mover
//   seg12:0x7006 (places.h move_places) when the toggle DGROUP:0x1c32 is 0 (every second frame); the block brushes'
//   oscillator DGROUP:0xd08 += DGROUP:0xd06, the step reversed outside 2 ... 4; the pass flags
//   DGROUP:0x949e = 1, DGROUP:0x949c = DGROUP:0x949a = 0;
// - the dispatch of the in-use records in `state` 0: object +0x1c = 0, then kind 1 to
//   move_block (seg12:0x390e), kind 2 to hazard_guns.h move_gun_hazard (seg12:0x5636), kind 3
//   to the gate seg12:0x1776(k/2) (update.h move_gate) with the gate's second post skipped;
// - the FAN dust marks' erase (World::gun_words) when no FAN ran (DGROUP:0x949e still 1);
// - the tail: DGROUP:0x6988 = now + 1000 after a re-target (DGROUP:0x949a), DGROUP:0x666c =
//   frame# + 8 (+3 in a race) after an aim pass (DGROUP:0x949c).
void move_hazard_pool(UpdateCtx& c, World& w);

// ---- the blocks seg12:0x390e

// The heat byte +0x2f of a block (and a gate post): signed; above 2 the block draws hot from the
// posts' hot sheet and cools by 1 every 3000 ms; below 0 it steams and rises by 1 a frame
// [BYTES seg12:0x3941-0x3a5f].
constexpr std::int8_t kBlockHotAbove = 2;
constexpr std::uint32_t kBlockCoolMs = 3000;  // [BYTES seg12:0x3a29]

// seg8:0x29ea on the frame's view (view.h world_to_screen with the frame's wave kind, DGROUP:0x9eb5
// and the seg18 mode): the ToScreen of places.h may_fire for a pool-8 record.
ToScreen frame_to_screen(UpdateCtx& c);

// seg12:0x2db6(8, r, heading, life, kind) on the frame's World: a FIREBALL (kind 5) or a SNOWBALL
// (kind 4) from pool-8 record r (fuel_balls.h spawn_fuel_ball, its sound through the frame's host
// sound()). The blocks' fire calls it [BYTES seg12:0x3d46-0x3d5c]; the guns' seg12:0x6dea (FLAME
// THROWER, SNOW BLOWER) reaches seg12:0x2db6 through hazard_guns.h GunHost::ball, whose default is
// the missile host's pool5_shot (combat_host_win32.cpp), the same spawn_fuel_ball. True when a
// ball was made.
bool fire_hazard_ball(UpdateCtx& c, World& w, int r, std::int16_t heading, std::int16_t life,
                      std::int16_t kind);

// seg12:0x390e(r), kind 1 (Pascal `retf 2`) [BYTES seg12:0x390e-0x3e95]: a FIRE BLOCK or a SNOW
// BLOCK, or a race's COURSE FLAG or WALL post.
// The blocks: off screen nothing; the heat and its picture from the gate posts' sheets (slot 1 cold,
// slot 2 hot under a heat brush), the smoke of a damaged block, the cell (cell 2, cell 3 as
// rubble past max_damage), the draw, the fire (a FIREBALL or SNOWBALL in one of four headings
// when the timer is due and seg12:0x6ed8 allows it) and the collision.
// The race's two (races.md "Flags, walls and guns in the wave"): no heat and no fire, the smoke as for
// a block; the flag waves through its four cells and collides off screen too at `Detail` above 1; the
// post's image slot stays empty, so it is invisible, and a wall is the line of race_walls.h.
void move_block(UpdateCtx& c, World& w, int r);

}  // namespace is::world
