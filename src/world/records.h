// The wave's data structures (docs/re/structs.md "Object pools", "Object record (0x70 bytes)",
// "Effect table", "Ship records"; docs/re/world.md "Notation", "World coordinates"): the 21
// object pools and their role indices, the 0x70-byte object record, the 45 x 0x14 effect table,
// the 8 x 0x15a ship records, the image-slot table DGROUP:0x39e8, the world constants.
// Portable, no Win32.
//
// Every record is a standard-layout struct whose members sit at the original's byte offsets
// (static_asserts below and in records.cpp). Field names follow structs.md; a field structs.md
// gives no meaning is called by its offset (`w2a` = word +0x2a). Words are
// 16-bit signed unless the original compares them unsigned; dwords are `Dword` (two words,
// alignment 2), because several sit at offsets that are not multiples of 4 (+0x6a, ship +0x156)
// and the records' sizes (0x70, 0x15a) are not multiples of 4 either. Far pointers (callbacks,
// structs.md +0x5e/+0x62/+0x66) are `FarPtr`, an opaque 32-bit slot: the port keeps a handler id
// there, not a code address [DESIGN ADR 0013].
//
// Header-only, so a test or a module links it without a library; records.cpp holds the
// offsetof checks of every field. Pools owns the records' storage.
// The layouts assume a little-endian host, as every port target is (x86, x86-64).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "base/arith16.h"
#include "base/index.h"

namespace is::world {

// The 16-bit arithmetic of ADR 0013 decision 7 (world.md "Notation") is base/arith16.h's; world
// code and its users name it through is::world too.
using is::add16;
using is::div32;
using is::idiv16;
using is::imod16;
using is::lo16;
using is::mul16;
using is::sar16;
using is::sar32;
using is::shl16;
using is::sub16;
using is::to_i16;

// --- World constants (world.md "World coordinates", "Notation") ----------------------------
constexpr std::uint16_t kDgWorldCellsX = 0x5a0;  // DGROUP:0x5a0, never written [BYTES DGROUP:0x5a0]
constexpr std::uint16_t kDgWorldCellsY = 0x5a2;  // DGROUP:0x5a2 [BYTES DGROUP:0x5a2]
constexpr std::int16_t kWorldCells = 3200;       // the value of both: world size in 1/8-unit cells
constexpr std::int16_t kWorldUnits = 25600;      // kWorldCells << 3: world size in world units
static_assert(kWorldUnits == kWorldCells * 8, "world.md World coordinates");
constexpr std::uint16_t kDgSize = 0x9156;        // DGROUP:0x9156 `Size` [BYTES seg10:0xbaa]
constexpr std::uint16_t kDgPixelShift = 0x9150;  // DGROUP:0x9150 s = 4 - Size [BYTES seg9:0x2408]
// s = 4 - Size: one pixel is 1 << s world units (8 at the default Size 1).
constexpr int pixel_shift(int size) { return 4 - size; }
constexpr int pixel_units(int size) { return 1 << pixel_shift(size); }
// A sprite cell of side c at Size: (c << Size) >> 1 pixels, 16-bit [BYTES seg10:0xbae
// seg10:0xbb1 seg10:0xbb3 seg10:0xbbd].
constexpr std::int16_t sprite_side(std::int16_t c, int size) {
    return sar16(shl16(c, size), 1);
}

// --- Little helpers for the layouts -----------------------------------------------------------
// A dword at a 2-aligned offset: low word first, as in the original's memory.
struct Dword {
    std::uint16_t lo = 0;
    std::uint16_t hi = 0;
    constexpr std::uint32_t get() const { return lo | (static_cast<std::uint32_t>(hi) << 16); }
    constexpr void set(std::uint32_t v) {
        lo = static_cast<std::uint16_t>(v);
        hi = static_cast<std::uint16_t>(v >> 16);
    }
    constexpr std::int32_t get_signed() const {
        const std::uint32_t v = get();
        return v < 0x80000000u ? static_cast<std::int32_t>(v)
                               : -static_cast<std::int32_t>(~v) - 1;
    }
};
// A far pointer slot (offset, segment). The port stores its own handler id in it [DESIGN ADR
// 0013]; 0 means none.
using FarPtr = Dword;

// The `state` of a ship that is not in the world yet: it waits for its turn at the gate (world.md "Ship entry") or, an
// Interceptor, for a call [BYTES seg9:0x63e9 seg7:0x1d80 seg7:0x1152].
constexpr std::int16_t kStateOffWorld = 100;

// --- Object record (0x70 bytes; structs.md "Object record") ----------------------------------
struct ObjectRecord {
    std::int16_t scr_x = 0;          // +0x00 screen x [BYTES seg12:0x27ee seg7:0x11e8]
    std::int16_t scr_y = 0;          // +0x02 screen y [BYTES seg12:0x27f3 seg7:0x11fc]
    std::int16_t x = 0;              // +0x04 world x [BYTES seg8:0x1be0]
    std::int16_t y = 0;              // +0x06 world y [BYTES seg8:0x1c1a]
    std::int16_t old_scr_x = 0;      // +0x08 screen x before the last move; placement -1000 [BYTES seg8:0xb76 seg10:0x8c7]
    std::int16_t old_scr_y = 0;      // +0x0a [BYTES seg10:0x8e4]
    std::int16_t vx = 0;             // +0x0c world units per integrator step [BYTES seg8:0x1bdc]
    std::int16_t vy = 0;             // +0x0e [BYTES seg8:0x1bea]
    std::int16_t src_x = 0;          // +0x10 sprite cell x in the source DC [BYTES seg7:0x133d seg8:0xb76]
    std::int16_t src_y = 0;          // +0x12 [BYTES seg7:0x1384 seg9:0x6624]
    // The object's centre at the end of the last wall pass of a race, which its next step over a wall is measured from
    // (races.md "Collision"); nothing else uses the two words, and a record used again keeps them [BYTES seg12:0x4acc-0x4b00].
    std::int16_t walled_x = 0;       // +0x14
    std::int16_t walled_y = 0;       // +0x16
    std::int16_t state = 0;          // +0x18 0 = in play; destroy writes 1, kStateOffWorld for a ship [BYTES seg12:0x2a97 seg11:0x372f]
    std::int16_t on_screen = 0;      // +0x1a 0 while off screen [BYTES seg8:0xbc5 seg7:0x3bae seg13:0x631]
    std::int16_t collided = 0;       // +0x1c 1 once the object has collided in this frame: the collision test returns while it is not 0, the visibility pass clears it [BYTES seg8:0x6cda seg8:0x50d7 seg8:0x4e89]
    std::int16_t damage = 0;         // +0x1e [BYTES seg7:0x2699]
    std::int16_t extent = 0;         // +0x20 side in world units [BYTES seg10:0xbc5 seg9:0x60bc]
    std::int16_t size = 0;           // +0x22 cell side in pixels, (side << Size) >> 1 [BYTES seg10:0xbbd]
    std::int16_t gap = 0;            // +0x24 gap between source cells, (gap << Size) >> 1 [BYTES seg10:0xbda]
    std::int16_t angle = 0;          // +0x26 rock spin 0..1799, pool 9 rand()%900; ship turn clears it [BYTES seg10:0x994 seg7:0x3bae seg11:0x6437]
    std::int16_t frame = 0;          // +0x28 ship heading 0..15, icon index, rock angle/100 [BYTES seg10:0xbe5 seg7:0x132e]
    std::int16_t w2a = 0;            // +0x2a [OPEN]
    std::int16_t max_damage = 0;     // +0x2c [BYTES seg7:0x2678]
    std::uint8_t vanish_state = 0;   // +0x2e where the object stands in the vanish effect: 0 none, 1 vanishing, 2 appearing, 0xfe the ship whose cloak vanish ended (its cell is masked), 0xff gone, not drawn; not 0 draws from alt_dc (core.md "The vanish (seg7:0x13b2 and seg7:0x158e)") [BYTES seg7:0x14b2 seg7:0x1842 seg7:0x19d1 seg8:0xb76]
    std::uint8_t flame = 0;          // +0x2f ship flame length (thrust x mult)/20; gate posts 2 [BYTES seg11:0x6865 seg9:0x10d4]
    std::int8_t held_slot = 0;       // +0x30 the slot of the tether that holds this object, read signed [BYTES seg12:0x36ec seg8:0x1e60]
    std::int8_t own_slot = 0;        // +0x31 the slot of the tether this object fired, read signed [BYTES seg11:0x95f2 seg11:0x9cd5]
    std::int16_t owner_pool = 0;     // +0x32 -1 = none [BYTES seg11:0x9a19 seg8:0x5f0b seg9:0x6624]
    std::int16_t owner_rec = 0;      // +0x34 [BYTES seg11:0x9a24 seg8:0x5f14]
    std::int16_t held_pool = 0;      // +0x36 for a holder: the pool of what its tether holds, 10 while the hook flies, -1 for nothing and at wave start [BYTES seg11:0x9a55 seg12:0x3703 seg9:0x6624]
    std::int16_t held_rec = 0;       // +0x38 for a holder: the record of what its tether holds, the slot k while the hook flies [BYTES seg11:0x9a63 seg12:0x371a]
    std::int16_t src_dc = 0;         // +0x3a the source DC the last sprite draw was given [BYTES seg8:0xcbb seg8:0x10da]
    std::uint16_t alt_dc = 0;        // +0x3c DC word the sprite draw uses while vanish_state != 0 [BYTES seg8:0xb76]
    std::int16_t alt_bitmap = 0;     // +0x3e the bitmap of alt_dc, which holds the object's cell during the vanish [BYTES seg12:0x25cd] (core.md "seg12:0x2288(pool, rec): an object goes through")
    std::int16_t alt_old_bitmap = 0;  // +0x40 the object SelectObject replaced in alt_dc; no use in the port [BYTES seg12:0x25b4]
    std::int16_t hit_sound = 0;      // +0x42 sound id [BYTES seg8:0x6459 seg14:0x20d3]
    std::int16_t mass = 0;           // +0x44 m [BYTES seg11:0x6613 seg11:0x1d26 seg11:0x35f6]
    std::int16_t radar_brush = 0;    // +0x46 index into DGROUP:0x5004 [BYTES seg11:0x3884]
    std::int16_t blast_size = 0;     // +0x48 fragment count [BYTES seg12:0x2816]
    std::int16_t image_slot = 0;     // +0x4a for a pod: the image slot of its cells (structs.md "Pool-11 pods") [BYTES seg12:0x6c61]
    Dword radar_color;               // +0x4c COLORREF for SetPixel [BYTES seg11:0x39c3 seg11:0x3cad]
    std::uint8_t charge = 0;         // +0x50 the electric charge, signed (record_checks.h charge_of) [BYTES seg11:0x1cfa seg11:0xa45a]; a pool-4 tank keeps its wobble rate here, 0 at the placement [BYTES seg9:0xdf6]
    // +0x51 pool 14: how the ship stands in a race (race_state.h kRacing, kRaceStopped, kFinished); pool 0: the icon's
    // dissolve counter; pool 8 in a race: the record of the post that the wall of this one runs to, its own for no wall
    // [BYTES seg4:0x26b7 seg7:0x3a42 seg9:0x2268-0x22a9]
    std::uint8_t race_status = 0;
    // +0x52 of a race's flag: 0 where the course turns right, else 1 (race_course.h RaceCourse::turns); the pilots keep to the
    // inside by it. Of a wall post it is the row of its cell in a sheet that no routine fills [BYTES seg9:0x21b4-0x21d3
    // seg12:0x3b67-0x3c48].
    std::uint8_t course_turn = 0;
    std::uint8_t capturable = 0;     // +0x53 not 0 for an object a ship can touch: 1 for icons, 0 for rocks; 2 marks a virused icon [BYTES seg13:0x16d7 seg13:0x18d7 seg10:0xc2b seg10:0xec2]
    std::uint8_t fixed = 0;          // +0x54 not 0 for an object that collisions do not move, 1 for gate posts; the kill bonus tests it too [BYTES seg8:0x6b3b seg8:0x56d0 seg8:0x7c6d seg8:0x1b7e]
    std::array<std::uint8_t, 9> near_miss{};  // +0x55 + j, one byte per shot slot j = 0 ... 8: the passes the slot's hit test may skip, read signed [BYTES seg11:0x52c8 seg8:0x6f7d seg8:0x7131]
    FarPtr on_damage;                // +0x5e cdecl (pool, record, amount) [BYTES seg8:0x647c]
    FarPtr radar_draw;               // +0x62 Pascal (pool, record, hDC) [BYTES seg11:0x375f]
    FarPtr on_destroy;               // +0x66 cdecl (pool, record) [BYTES seg7:0x26b1]
    Dword cool_at;                   // +0x6a when the heat `flame` of a rock or a block next falls by 1, on the DGROUP:0x1e50 clock (hazards.md 3.6 step 2) [BYTES seg7:0x3c17 seg7:0x3c3b seg7:0x3fa1 seg10:0x981]
    std::int16_t alt_old_palette = 0;  // +0x6e the palette SelectPalette replaced in alt_dc; no use in the port [BYTES seg12:0x25b4]
};
constexpr std::size_t kObjectRecordSize = 0x70;

// --- Effect table entry (0x14 bytes; structs.md "Effect table") ------------------------------
// Word +0x00 is a frame counter, not a kind: every creator writes 1, the frame routine
// seg8:0x3fbe adds 1 per call and frees the entry (0xffff) once it reaches word +0x02; the
// entry's type is word +0x0a (work/analysis/m4/s1-death.md section 1, verified claims 1-3)
// [BYTES seg16:0x91e seg12:0x28d8 seg8:0x4190 seg8:0x419c seg8:0x41aa]. The entry's screen
// centre and world point sit in the side arrays DGROUP:0x5170 and DGROUP:0x5224 (EffectSides).
struct EffectEntry {
    std::uint16_t frame = 0;  // +0x00 1 at creation, +1 per seg8:0x3fbe call; 0xffff = free [BYTES seg16:0x91e seg12:0x28d8 seg8:0x4190 seg8:0x41aa]
    std::int16_t end = 0;     // +0x02 the frame count: the entry ends when +0x00 >= +0x02 [BYTES seg16:0x939 seg12:0x291b seg8:0x419c]
    std::int16_t step = 0;    // +0x04 step of the 5 x 5 piece loops (types >= 6) [BYTES seg8:0x4523]
    std::int16_t pool = 0;    // +0x06 source pool [BYTES seg16:0x942 seg12:0x295f]
    std::int16_t rec = 0;     // +0x08 source record [BYTES seg16:0x949 seg12:0x2966]
    std::int16_t type = 0;    // +0x0a 1 secondary blast, 4 first fragment, 5 ship death entry 0, 3, 6/7 pieces, 0xff06 [BYTES seg16:0x914 seg16:0x9f1 seg12:0x28ce seg12:0x2a6f]
    std::int16_t side = 0;    // +0x0c piece side (types >= 6) [BYTES seg8:0x4326]
    std::int16_t brush = 0;   // +0x0e piece brush index (types >= 6) [BYTES seg8:0x42f5]
    Dword start;              // +0x10 start time on the DGROUP:0x1e50 clock; types 1 and < 0 wait for it [BYTES seg16:0x931 seg12:0x2913 seg8:0x3ffe]
};
constexpr std::size_t kEffectEntrySize = 0x14;
constexpr int kEffectCount = 45;
constexpr std::uint16_t kDgEffectTable = 0x1e90;  // DGROUP:0x1e90
constexpr std::uint16_t kEffectFree = 0xffff;
// The type word 0xff06 (-250) of seg11:0x9007 (RING OF DEATH's two centre entries, ring.h): no
// fireball (type <= -1), no blackout on its last frame (it goes straight to the advance), and
// its blast skips its own source (s7-ring-verify.md claims 8, 9) [BYTES seg8:0x41bc seg8:0x407b
// seg8:0x4083 seg8:0x5ce3-0x5cf8 seg11:0x9007].
constexpr std::int16_t kEffectTypeFF06 = static_cast<std::int16_t>(-250);
using EffectTable = std::array<EffectEntry, kEffectCount>;
// seg18:0x8bc and the placement seg9:0x6624 mark all 45 entries free [BYTES seg18:0x9b2 seg9:0x6624].
inline void clear_effects(EffectTable& t) {
    for (EffectEntry& e : t) e.frame = kEffectFree;
}
// The side arrays of the effect table, indexed 4e: DGROUP:0x5170 + 4e the screen centre
// (x, y), fixed at creation, and DGROUP:0x5224 + 4e the world point, the sound position and the
// blast's centre [BYTES seg16:0x99c seg16:0x9b2 seg12:0x298a seg12:0x2a34].
struct EffectPoint {
    std::int16_t x = 0, y = 0;
};
struct EffectSides {
    std::array<EffectPoint, kEffectCount> centre{};  // DGROUP:0x5170
    std::array<EffectPoint, kEffectCount> point{};   // DGROUP:0x5224
};

// --- Ship record (0x15a bytes; structs.md "Ship records") ------------------------------------
struct ShipRecord {
    std::int16_t countdown = 0;        // +0x00 a countdown to 0: 4 when a ship that missed a wave is placed again; at 4 it greets the player (message 0x88), and no revenge taunt follows while it runs [BYTES seg4:0x707f-0x70e0]
    std::int16_t thrusting = 0;        // +0x02 [BYTES seg11:0x63e2 seg11:0x6894]
    std::int16_t w04 = 0;              // +0x04 the ship index + 0x28, written at each placement; no reader is known [OPEN] [BYTES seg14:0x152d]
    std::int16_t est_pool = 0, est_rec = 0;  // +0x06, +0x08 the estimate: pool and record of the object this think plans for; a dead ship's killer (pilots.md "The words a computer ship lives by")
    std::int16_t guns = 0;             // +0x0a the gun count, 1 or 2 (DOUBLE GUNS); every repair copies it into barrels [BYTES seg16:0x352e seg16:0x3ef6]
    std::int16_t thrust = 0;           // +0x0c T = SHP byte +1 x 5 [BYTES seg14:0x21a9]
    std::int16_t drag = 0;             // +0x0e D = body byte +0x1c [BYTES seg14:0x21b1]
    std::int16_t shield_step = 0;      // +0x10 the shield's animation step: 0 down, 1 ... 6 moving, 7 up (core.md "The shield (seg11:0x4b00)"); picks the sprite cells [BYTES seg7:0x12ee]
    std::int16_t spin = 0;             // +0x12 -1, 0, 1 [BYTES seg11:0x599b seg4:0x0]
    std::int16_t turn = 0;             // +0x14 turn word r [BYTES seg14:0x22a2 seg13:0x616]
    std::int16_t turn_acc = 0;         // +0x16 turn accumulator [BYTES seg13:0x616]
    std::int16_t weapon_slot = 0;      // +0x18 [BYTES seg11:0xacc5]
    std::int16_t w1a = 0;              // +0x1a [OPEN]
    std::int16_t thrust_mult = 0;      // +0x1c k: OverThruster 5, decays to 1 [BYTES seg11:0x5c21 seg14:0x21bb]
    std::int16_t fuel = 0;             // +0x1e [BYTES seg11:0x65d7 seg11:0x1cfe]
    std::int16_t w20 = 0, w22 = 0;     // +0x20, +0x22 [OPEN] written together by a wing tear (design word +0x2a - 14, and 7), the wing repair and the shield toggle; no reader is known [BYTES seg8:0x4b1e-0x4c61] (damage.cpp)
    std::int16_t barrels = 0;          // +0x24 gun barrels in use, 1 or 2; a wing tear leaves at most 1 [BYTES seg11:0x518e seg8:0x4b1e-0x4c61]
    // +0x26 ... +0x2d the health 0 ... 100 of the four systems (structs.md "Ship records"), from
    // roster bytes +0x38 ... +0x3b [BYTES seg18:0x4a7].
    std::int16_t engine_health = 0;    // +0x26 below 1 the ship is destroyed [BYTES seg8:0x4a99] (core.md "Damage to a ship")
    std::int16_t gun_health = 0;       // +0x28
    std::int16_t thruster_health = 0;  // +0x2a at 0 the flame goes out and thrust is a third [BYTES seg11:0x662b seg11:0x66a9 seg11:0x5b35]
    std::int16_t special_health = 0;   // +0x2c the special ability: wings, cloak or shield [BYTES seg8:0x4b23 seg11:0x4d3e seg11:0x4b10]
    std::int16_t w2e = 0;              // +0x2e [OPEN] 1 when the ship leaves through a gate, 2 at a cloak toggle (core.md "The cloak"); purchases.cpp reads it as a fifth system word [BYTES seg16:0x3e6e]
    std::int16_t thinks = 0;           // +0x30 the think count (pilots.md "The words a computer ship lives by")
    std::int16_t goal_pool = 0;        // +0x32 the goal: pool of the object the ship acts on (pilots.md); 8 at a race flag [BYTES seg4:0x216e seg11:0x5ba5]
    std::int16_t goal_rec = 0;         // +0x34 the goal: record of that object; in a race the gate post, checkpoint + 2 x gates [BYTES seg4:0x2174]
    std::int16_t est_act = 0;          // +0x36 the estimate's activity: 1 attack, 2 capture, pick up or leave, 3 go to or follow, 4 defend, 5 hold (pilots.md)
    std::int16_t goal_act = 0;         // +0x38 the goal's activity, the same values (pilots.md); a computer ship goes while it is set [BYTES seg11:0x5ba7]
    std::int16_t est_app = 0;          // +0x3a the estimate's approach: 2 head for it, 3 and 4 veer, 5 away, 7 one think of 3 (pilots.md); thrust adds 2 to k when 5 [BYTES seg11:0x6613]
    std::int16_t goal_app = 0;         // +0x3c the goal's approach, the same values (pilots.md)
    std::int16_t target_pool = 0;      // +0x3e [BYTES seg3:0x10a]
    std::int16_t target_rec = 0;       // +0x40 [BYTES seg3:0x111]
    std::int16_t w42 = 0;              // +0x42 [OPEN]
    std::array<std::int16_t, 5> hit_stamps{};  // +0x44 frame# / 10 of the player's last five hits on this ship, newest first (law.md "The hit stamps are the player's") [BYTES seg4:0x7de1-0x7e1e]
    std::int16_t design_index = 0;     // +0x4e 0xad-byte design record index [BYTES seg3:0x208]
    std::int16_t sprite_slot = 0;      // +0x50 [OPEN] image slot of a body-thrust ship [BYTES seg7:0x130b]
    // +0x52 ... +0x58, +0x98, +0xc2, +0xcd and +0xed: the pilot's order words (structs.md "Ship records").
    std::int16_t order = 0;            // +0x52 the pilot's order: 0 none, -1 re-plan, 1 help, 2 ... 4 commands, 7 wait for the ambulance, 0x14 ... 0x17 the Enforcers' orders, 0x3e fight back
    std::int16_t order_pool = 0;       // +0x54 pool of the order's object
    std::int16_t order_rec = 0;        // +0x56 record of the order's object
    std::int16_t order_by = 0;         // +0x58 the ship that gave the order
    std::int8_t anim_step = 0;         // +0x5a 1 or -1 [BYTES seg13:0x2c0]
    std::uint8_t anim_last = 0;        // +0x5b [BYTES seg13:0x2d3]
    std::uint8_t anim_frame = 0;       // +0x5c [BYTES seg13:0x2c4]
    std::int8_t allies = 0;            // +0x5d attitude to allies, SHP +0x04: 0 LOYAL ... 3 DISINTERESTED (ships.md "The relation memory")
    std::int8_t enemies = 0;           // +0x5e attitude to enemies, SHP +0x05: 0 PSYCHOPATHIC ... 3 DISINTERESTED (ships.md "The relation memory"); for team 7 the Enforcer class, read through pw::kClass [BYTES seg14:0x1596]
    std::uint8_t weapon_class = 0;     // +0x5f the selected weapon's class 0 ... 3 [BYTES seg14:0x2238]
    std::uint8_t overthrust_cool = 0;  // +0x60 OverThruster cooldown [BYTES seg11:0x64b6 seg7:0xafd]
    std::uint8_t no_cap = 0;           // +0x61 no speed cap this think [BYTES seg11:0x5c5d]
    std::array<std::int16_t, 8> attitude{};  // +0x62 this ship's attitude to ship j (formats.md, roster +0x3c)
    std::array<std::int16_t, 8> revenge{};  // +0x72 the strength of what this ship remembers of ship j, hostile or friendly as memory_kind says (pilots.md "seg4:0x702e(i), the revenge recall") [BYTES seg4:0x7060]
    std::int16_t w82 = 0;              // +0x82 [OPEN] 0 ... 1000, raised by acts of the ship (capture 35, fuel 30, shot 1), lowered by some commands [BYTES seg13:0x4eec]
    Dword lockout;                     // +0x84 control lock-out time; seg16:0x8e4 sets now + 6000 at death, the tumble ends when it passes (locked_out) [BYTES seg11:0x5938 seg11:0x5c03 seg16:0xa2d seg13:0x14b]
    Dword entry_time;                  // +0x88 the time the ship enters the wave [BYTES seg9:0x60bc seg7:0x1efe]
    Dword gun_interval;                // +0x8c frames added to the fixed 5 between gun shots, from the damage to the guns (core.md, the gun interval) [BYTES seg11:0x4e51 seg16:0x3520]
    Dword flame_until;                 // +0x90 end of the 250 ms flame window [BYTES seg11:0x63e2]
    Dword replan_at;                   // +0x94 the re-plan deadline [BYTES seg13:0x19c7 seg11:0x9fbc]
    Dword order_until;                 // +0x98 the order's deadline (structs.md "Ship records", the order words)
    Dword next_talk_at;                // +0x9c the talk cooldown: when this ship may next ask or command; 1 becomes now + 5000 at the next re-plan (pilots.md)
    Dword last_shot_frame;             // +0xa0 frame# of the last gun shot; a front missile launch sets it 0x24 frames ahead [BYTES seg11:0x4e6f seg11:0x50b7 seg11:0x7c12]
    Dword goal_since;                  // +0xa4 the time of the last goal change; a hit on the goal restarts it (core.md "The goal stamp") [BYTES seg8:0x60fe]
    Dword goal_since2;                 // +0xa8 the same time, a second copy (pilots.md "The words a computer ship lives by")
    std::uint8_t wing0 = 0;            // +0xac not 0 while wing 0, the left, is on [BYTES seg8:0x2d0e]
    std::uint8_t wing1 = 0;            // +0xad not 0 while wing 1, the right, is on [BYTES seg8:0x2d1e]
    std::array<std::uint8_t, 10> weapon_count{};  // +0xae count per weapon slot [BYTES seg11:0x2a66]
    std::array<std::uint8_t, 10> weapon{};  // +0xb8 weapon per slot; extent past 10 [OPEN] [BYTES seg11:0xacc9]
    std::array<std::int8_t, 8> grudge{};  // +0xc2 how often ship j has hurt this ship; 0xff marks j as the target of revenge (structs.md "Ship records", the order words)
    std::uint8_t weapon_wait = 0;      // +0xca the weapon wait, in thinks (pilots.md)
    std::uint8_t slots = 0;            // +0xcb the weapon slots in use + 1: seg13:0x4ba0 copies slots 1 ... slots - 1 and sets 1 [BYTES seg13:0x4c10 seg13:0x4c51]
    std::uint8_t gun_wait = 0;         // +0xcc the gun wait, in thinks (pilots.md) [BYTES seg11:0x5098]
    std::int8_t called_for = 0;        // +0xcd the ship this one was called in for, -1 none (structs.md "Ship records", the order words)
    std::int16_t resources = 0;        // +0xce icons captured in this wave and not yet traded, in hundredths; the pod takes them [BYTES seg13:0x4c49 seg13:0x4c84]
    std::int16_t destroyed = 0;        // +0xd0 icons destroyed [BYTES seg7:0x5b39]
    std::int16_t captured = 0;         // +0xd2 icons captured [BYTES seg13:0x1b12]
    std::int16_t wait2 = 0;            // +0xd4 a second weapon wait (pilots.md "The words a computer ship lives by")
    std::int16_t roster_index = 0;     // +0xd6 [BYTES seg18:0x4ad]
    std::int16_t kill_value = 0;       // +0xd8 [BYTES seg8:0x7c50]
    // +0xda, one word with two uses, as in the original. In a race the finished laps l, or -1 - l once the last flag of
    // lap l + 1 is passed and the line is still ahead [BYTES seg4:0x21a0-0x21a7 seg4:0x2bfa-0x2c0c seg4:0x2d4d-0x2d59]; the
    // place, the leader test and the "all finished" loops read it so [BYTES seg4:0x8bb7 seg4:0x8c80 seg4:0x2db0-0x2dd5].
    // Otherwise the speed limit that the thrust routine sets a computer ship, 90, 120 or a part of it [BYTES
    // seg11:0x5cd0-0x5f32]. A computer ship that has finished a race gets that limit in place of its laps while the
    // others still race [BYTES seg11:0x5c81-0x5cf6]: it reads as more laps than any race has, so the ship still counts
    // as finished, and the leader test ranks it far ahead.
    std::int16_t laps = 0;
    Dword credit;                      // +0xdc credit in hundredths of an icon, signed [BYTES seg14:0x1997 seg16:0x11f8]
    std::uint8_t barrel0_alive = 0;    // +0xe0 barrel 0 of a two-barrel gun is alive [BYTES seg11:0x519b]
    std::uint8_t barrel1_alive = 0;    // +0xe1 barrel 1 of a two-barrel gun is alive [BYTES seg11:0x51a4]
    std::uint8_t tumbling = 0;         // +0xe2 the ship tumbles out of control: seg16:0x8e4 sets 1, the mover steps the heading while set; skips action-mode flight [BYTES seg16:0x9ff seg13:0xdc seg13:0x156 seg13:0x224 seg11:0x600d]
    std::uint8_t shot_row = 0;         // +0xe3 the gun shots' colour row, design +0x44 AND 1 [BYTES seg14:0x21d6 seg8:0x3aec seg8:0x3c99]
    std::uint8_t has_flame = 0;        // +0xe4 0 for a body-thrust ship [BYTES seg14:0x1f41 seg11:0xb122]
    std::uint8_t has_pull_off_wings = 0;  // +0xe5 the body has pull-off wings, on or torn off: design byte DGROUP:0x9775 != 0 (world.md; core.md, the wings to refit)
    std::uint8_t anim_wrap = 0;        // +0xe6 not 0 wraps, 0 bounces [BYTES seg13:0x25a]
    std::uint8_t has_cloak = 0;        // +0xe7 the ship has a cloak; lamp row 4 [BYTES seg11:0x3d0e]
    std::uint8_t cloaked = 0;          // +0xe8 the cloak is on (structs.md "Ship records")
    std::uint8_t has_shield = 0;       // +0xe9 the ship has a shield; lamp row 5, sprite row [BYTES seg11:0x3db2 seg7:0x1371]
    std::uint8_t shielded = 0;         // +0xea the shield is on [BYTES seg11:0x4ba1 seg11:0x4bdf]
    std::uint8_t no_turn = 0;          // +0xeb the heading is held, and the cloak cannot toggle, while the entry or vanish effect runs [BYTES seg11:0x5938 seg7:0x14e5 seg7:0x1adc]
    std::uint8_t alive = 0;            // +0xec 1 from the set-up (seg14:0x21a0), 0 when destroyed (seg16:0x8e4), 1 again at the ambulance's pickup [BYTES seg16:0xa3d seg4:0x8c3f seg7:0x1266]
    std::uint8_t one_shot = 0;         // +0xed a one-shot flag of the order: 1 say the line, 2 second round, -1 (structs.md "Ship records", the order words)
    std::array<std::uint8_t, 8> memory_kind{};  // +0xee what this ship remembers of ship j, an event kind: 0 nothing, 1 fought with ... 5 hostile, 6 ... 8 friendly (ships.md "The relation memory (seg14:0x421c)") [BYTES seg4:0x704d]
    std::array<std::int8_t, 8 * 9> events{};  // +0xf6 byte 9j + k: this wave's sum of the weights of event kind k (0 ... 8) toward ship j; kind 1 is the hurt byte (teams.md "seg13:0x2e60(x, y, k): the event bytes")
    std::array<std::int8_t, 8> fight{};  // +0x13e falls while ship j attacks this ship, rises while it attacks j [BYTES seg4:0x7d7e-0x7db1]
    std::int8_t reaction = 0;          // +0x146 the last reaction kind [BYTES seg4:0x8397-0x839f]
    std::uint8_t held_by_ambulance = 0;  // +0x147 1 from the ambulance's pickup to the release: no radar mark, no damage, no destruction [BYTES seg16:0x446 seg13:0x3a93 seg8:0x45f4 seg11:0x37af]
    std::uint8_t checkpoint = 0;       // +0x148 in a race the flag index within the lap [BYTES seg4:0x215c]; else the capture claim's pool, 0xff none, read through pw::kClaimPool [BYTES seg13:0x3302-0x33d5]
    std::int8_t claim_rec = 0;         // +0x149 the capture claim's record (pilots.md) [BYTES seg13:0x3302-0x33d5]; in a race the heading bias, read through pw::kCheckpointBias [BYTES seg13:0xe48-0xef1]
    std::int16_t guess_x = 0, guess_y = 0;  // +0x14a, +0x14c the ship's last known point: its last hit, shot or cloak-on, re-rolled for a cloaked ship [BYTES seg4:0x83ae]
    Dword guess_time;                  // +0x14e the time of that hit, shot or cloak-on [BYTES seg8:0x48b9 seg11:0x50e1 seg11:0x4d73]
    Dword last_toggle_frame;           // +0x152 frame# of the last cloak or shield toggle [BYTES seg11:0x4d0d seg11:0x4c3e]
    Dword refresh_at;                  // +0x156 when the ship's displays are next refreshed: the watch windows for a computer ship (pilots.md "seg13:0x675e(), the watch windows' 5000 ms refresh"), the 1500 ms tick for the player, which does more than drawing (core.md) [BYTES seg7:0xdbc]

    // The four system healths +0x26 ... +0x2c by index 0 ... 3 [BYTES seg18:0x4a7].
    std::int16_t& roster_word(int i) {
        switch (i) {
        case 0: return engine_health;
        case 1: return gun_health;
        case 2: return thruster_health;
        default: return special_health;
        }
    }
};
constexpr std::size_t kShipRecordSize = 0x15a;
constexpr int kShipCount = 8;
constexpr std::uint16_t kDgShipRecords = 0x7090;  // DGROUP:0x7090; ends at DGROUP:0x7b60 [BYTES seg4:0x7084 seg7:0xdbc]
using ShipTable = std::array<ShipRecord, kShipCount>;
// DGROUP address of field `offset` of ship record i (for logs and cross-checks).
constexpr std::uint16_t ship_field_address(int i, std::uint16_t offset) {
    return static_cast<std::uint16_t>(kDgShipRecords + kShipRecordSize * i + offset);
}

// The shield step +0x10 (DGROUP:0x70a0) as seg7:0x1208 reads it [BYTES seg7:0x12ee seg7:0x1315
// seg7:0x131b]: steps 0 (down) and 7 (up) pick the sprite cell by heading.
constexpr bool cells_by_heading(std::int16_t shield_step) { return shield_step == 0 || shield_step == 7; }

// --- Image-slot table DGROUP:0x39e8 (world.md "The player's sprite"; shell.md "Image slots") ---
// One memory-DC word per image slot; parallel tables hold the slot's original bitmap
// (DGROUP:0x3974), palette (DGROUP:0x3a5c) and bitmap (DGROUP:0x3ad0) [BYTES seg10:0x552
// seg10:0x6f8e]. The tables are 0x74 bytes apart, so 58 slots each: an inference from the
// addresses, [OPEN] until a verifier confirms no slot index reaches 58.
constexpr std::uint16_t kDgImageDc = 0x39e8;
constexpr std::uint16_t kDgImageOldBitmap = 0x3974;
constexpr std::uint16_t kDgImagePalette = 0x3a5c;
constexpr std::uint16_t kDgImageBitmap = 0x3ad0;
constexpr int kImageSlots = (kDgImagePalette - kDgImageDc) / 2;  // 58 [OPEN]
static_assert(kDgImageDc - kDgImageOldBitmap == kDgImagePalette - kDgImageDc &&
                  kDgImageBitmap - kDgImagePalette == kDgImagePalette - kDgImageDc,
              "parallel image-slot tables");
constexpr int kShipImageSlotBase = 0x28;  // seg7:0x1208 uses DGROUP:0x39e8[slot + 0x28]
// The image slot of ship `ship`'s sprite: the ship index when +0xe4 != 0, else word +0x50
// [BYTES seg7:0x1208 seg7:0x12fa seg7:0x130b seg7:0x1397].
constexpr int ship_image_slot(int ship, const ShipRecord& s) {
    return (s.has_flame != 0 ? ship : s.sprite_slot) + kShipImageSlotBase;
}
using ImageSlotTable = std::array<std::uint16_t, kImageSlots>;
// DGROUP:0x39e8 + 2k, the DC word of slot k, k in 0 ... kImageSlots - 1.
inline std::uint16_t& image_slot(ImageSlotTable& images, int k) { return images[ix(k)]; }

// --- The missile entries DGROUP:0x66e0 + 0x1c·m -------------------------------
// One 0x1c-byte entry per pool-6 record m, 14 words (work/analysis/m4/s2-missile.md 0.1, claims
// 19-22, 29, 40-43, 49-50, 56, 72 verified). The launcher seg11:0x7c12 grows pool 6 only while
// DGROUP:0x9412 < 10, so m < 10 [BYTES seg11:0x7c2b seg11:0x7c3a seg11:0x7c45].
struct MissileSlot {
    std::int16_t target_pool = 0;   // +0x00 DGROUP:0x66e0, -1 = none [BYTES seg11:0x7f57 seg12:0x7aa]
    std::int16_t target_rec = 0;    // +0x02 DGROUP:0x66e2 [BYTES seg11:0x7f47 seg12:0x7b1]
    std::int16_t weapon = 0;        // +0x04 DGROUP:0x66e4, -1 = free [BYTES seg11:0x7ebc seg11:0x7d8b]
    std::int16_t w06 = 0;           // +0x06 DGROUP:0x66e6 [OPEN] no writer in the launch or mover
    std::int16_t launcher_pool = 0; // +0x08 DGROUP:0x66e8 [BYTES seg11:0x89cb]
    std::int16_t launcher_rec = 0;  // +0x0a DGROUP:0x66ea [BYTES seg11:0x89d2]
    std::int16_t age = 0;           // +0x0c DGROUP:0x66ec, mover passes [BYTES seg11:0x8981 seg12:0x445 seg9:0x66a0]
    std::int16_t steer_delay = 0;   // +0x0e DGROUP:0x66ee, kind 1 steers once age > it [BYTES seg12:0x156]
    std::int16_t alt_pool = 0;      // +0x10 DGROUP:0x66f0, the target of modes != 2 (seg4:0x5514, missile.cpp dodge)
    std::int16_t alt_rec = 0;       // +0x12 DGROUP:0x66f2
    std::int16_t mode = 0;          // +0x14 DGROUP:0x66f4, the steering mode, 2 at launch [BYTES seg11:0x7ec4]
    std::int16_t anim = 0;          // +0x16 DGROUP:0x66f6, the animation counter [BYTES seg11:0x7ec0 seg12:0x23]
    std::int16_t w18 = 0;           // +0x18 DGROUP:0x66f8, 0 at launch [BYTES seg11:0x7eb5]
    std::int16_t lock = 0;          // +0x1a DGROUP:0x66fa, homing on [BYTES seg12:0x5e9 seg12:0x7a1 seg12:0x8e9]
};
constexpr std::size_t kMissileSlotSize = 0x1c;
constexpr int kMissileSlots = 10;
constexpr std::uint16_t kDgMissileTable = 0x66e0;

// --- The weapon table DGROUP:0x2f54 as the wave reads and writes it -----------
// 28 blocks of 0x50 bytes (src/hud/weapons.h holds the filler seg10:0x1fb2's values; isworld
// does not link src/hud, so the program copies its blocks in, block(w) = hud::WeaponTable::
// block(w)) [DESIGN]. Words -8 ... -2 of weapon w are words +0x48 ... +0x4e of block w - 1;
// word -4 (the image slot) is written at run time by seg10:0x533a [BYTES seg10:0x5389
// seg10:0x542d], so the wave holds a mutable copy (s2-missile.md 0.2 "Port note") [DESIGN].
constexpr int kWeaponTableBlocks = 28;
class WeaponWords {
public:
    using Block = std::array<std::int16_t, 0x50 / 2>;
    // The signed word DGROUP:0x2f54 + 0x50·w + off. A word outside the table (w = -1 reads
    // DGROUP:0x2f04 + off, the star colours, in the original) reads 0 [DESIGN].
    std::int16_t word(int w, int off) const {
        const int a = w * 0x50 + off;
        if (a < 0 || a >= kWeaponTableBlocks * 0x50 || (a & 1) != 0) return 0;
        return blocks_[static_cast<std::size_t>(a / 0x50)][static_cast<std::size_t>((a % 0x50) / 2)];
    }
    void set_word(int w, int off, std::int16_t v) {
        const int a = w * 0x50 + off;
        if (a < 0 || a >= kWeaponTableBlocks * 0x50 || (a & 1) != 0) return;
        blocks_[static_cast<std::size_t>(a / 0x50)][static_cast<std::size_t>((a % 0x50) / 2)] = v;
    }
    Block& block(int w) { return blocks_[static_cast<std::size_t>(w)]; }
    const Block& block(int w) const { return blocks_[static_cast<std::size_t>(w)]; }

private:
    std::array<Block, kWeaponTableBlocks> blocks_{};
};

// The byte offsets of weapon w's words in WeaponWords, W(w)+off (docs/re/structs.md "Weapon
// records"): what seg11:0xac86, seg11:0x7c12, seg12:0x0, the weapon display, the pilots and the
// ambulance's shop read (s2-missile.md 0.2).
namespace ww {
constexpr int kCell = -8;             // the cell side (raw)
constexpr int kGap = -6;              // the raw gap, read by seg10:0x533a
constexpr int kSlot = -4;             // the image slot, written by seg10:0x533a
constexpr int kGraphic = -2;          // the sheet's IGRAPHIC id, -1 none
constexpr int kName = 0x00;           // the ENG_LANG name string
constexpr int kPicture = 0x02;        // the graphic id of the plain picture in the weapon display [BYTES seg11:0x302e]
constexpr int kLaunch = 0x04;         // 1 front, 2 rear, 3 any
constexpr int kAnim = 0x06;           // 1 spin, 2 the steer turns `frame`, 4 frames by age, 5 frame 0
constexpr int kMaxDamage = 0x08;
constexpr int kKind = 0x0a;           // 0 not launched; 2 the ship's target; 3 anything; 5 aimed
constexpr int kThrust = 0x0c;
constexpr int kClamp = 0x0e;          // the per-axis speed clamp
constexpr int kMass = 0x10;
constexpr int kSpin = 0x12;           // the mode-1 period
constexpr int kPayload = 0x14;        // what the missile fires in flight (seg12:0x64aa): 0 nothing, 1 FIREBALL, 2 SNOWBALL, 3 lightning,
                                      // 4 a gun shot [BYTES seg12:0x668b]; 1 skips pool DGROUP:0x9328 in the retarget
constexpr int kFireRule = 0x16;       // seg12:0x64aa's when: 1 always, 2 one in three, 3 facing a ship, 4 facing the target [BYTES seg12:0x64d8]
constexpr int kSound = 0x18;          // the launch sound
constexpr int kRecolourA = 0x1a;      // the two recolour words of the sheet render
constexpr int kRecolourB = 0x1c;
constexpr int kLifetime = 0x1e;       // in frames
constexpr int kFuse = 0x20;           // the proximity fuse in cells
constexpr int kBlast = 0x22;          // blast_size
constexpr int kEnd = 0x24;            // 1 explode, 4 / 6 seg7:0x2e02, 5 seg12:0x6a60, 6 boomerang
constexpr int kFrames = 0x26;         // the mode-4 frame count
constexpr int kPilotWait = 0x28;      // the wait a computer pilot adds before its next weapon use (docs/re/pilots.md "The wait")
constexpr int kPilotGrade = 0x2a;     // the grade the pilot's weapon choice seg4:0x6a78 compares with the grade it wants, 0 never chosen
                                      // (docs/re/pilots.md seg4:0x6e70; named from that use alone)
constexpr int kW2c = 0x2c;            // [OPEN]: the pilot's weapon choice prefers it low: above 3 no goal but a ship, the fallback takes the
                                      // lowest below 100 (docs/re/pilots.md seg4:0x6e70)
constexpr int kFuel = 0x2e;           // 0: the slot count is the ammunition, else the fuel it costs
constexpr int kPrice = 0x34;          // the ambulance's price
constexpr int kStandardWeapon = 0x36; // the weapon that replaces this one in the Standard edition, -1 none (docs/re/shell.md "Plus content")
constexpr int kDodges = 0x38;         // != 0: the missile looks for an obstacle to dodge every 4 passes (seg4:0x5514)
constexpr int kOffscreen = 0x3a;      // 0: an off-screen missile expires after 20 passes
constexpr int kRetarget = 0x3c;       // != 0: retarget every 13 passes
constexpr int kCloak = 0x3e;          // 0: a cloaked ship target jitters
constexpr int kDrag = 0x40;
constexpr int kTumbles = 0x42;        // != 0: its touch sets the ship tumbling, locks its controls and gives 20 fuel (LIGHTNING, DOUGHNUTS,
                                      // SHOCK) (docs/re/core.md)
constexpr int kAggression = 0x46;     // 0: DGROUP:0x9432 += 3 per use
}  // namespace ww

// --- Pools (structs.md "Object pools") -------------------------------------------------------
constexpr int kPoolCount = 21;               // DGROUP:0x1df8 holds 21 far pointers [BYTES seg6:0x1bab seg18:0x1e19]
constexpr int kStartupPools = 15;            // pools 0..14 by seg6:0x1b62 [BYTES seg6:0x1bb1]
constexpr int kStartupRecords = 10;          // 0x460 / 0x70 [BYTES seg6:0x1bb5]
constexpr std::uint32_t kStartupBytes = 0x460;
constexpr std::uint16_t kGmemFlags = 0x42;   // GMEM_MOVEABLE | GMEM_ZEROINIT [BYTES seg6:0x1bb5 seg7:0x52e2]
constexpr int kInnerDemonFirstPool = 15;     // pools 15..20 by seg18:0x1dd0, one record each [BYTES seg18:0x1dde]
constexpr std::uint16_t kDgPoolTable = 0x1df8;       // + 4k far pointer
constexpr std::uint16_t kDgPool14Ptr = 0x1e30;       // pool 14's entry, read directly [BYTES seg4:0x8b95]
constexpr std::uint16_t kDgPool15Ptr = 0x1e34;       // pool 15's entry, seg18 only [BYTES seg18:0xe81]
constexpr std::uint16_t kDgPoolHandles = 0x9100;     // + 2k [BYTES seg6:0x1bc2]
constexpr std::uint16_t kDgPoolAllocated = 0x92ec;   // + 2k [BYTES seg7:0x52c7]
constexpr std::uint16_t kDgPoolInUse = 0x9406;       // + 2k [BYTES seg11:0x3766]
constexpr std::uint16_t kDgShipPool = 0x9324;        // role: ship pool [BYTES seg18:0x203]
constexpr std::uint16_t kDgRadarFirstPool = 0x9326;  // role: first pool the radar draws [BYTES seg11:0x35c7]
constexpr std::uint16_t kDgPool5Role = 0x9328;       // role: pool 5 (seg7:0x40c4) [BYTES seg7:0x4146]
constexpr std::uint16_t kDgRockPool = 0x934a;        // role: rock pool [BYTES seg7:0x3bd2]
constexpr std::uint16_t kDgLastShip = 0x9316;        // ships - 1 [BYTES seg14:0xa23]
constexpr std::uint16_t kDgPlayer = 0x9646;          // iMainSmart, the player's ship record [BYTES seg18:0x203]
constexpr std::uint16_t kDgBadIndexCount = 0x9498;   // incremented on a bad index [BYTES seg12:0x2765 seg3:0x14d]

// Pool numbers of the wave (structs.md "Wave contents").
enum Pool : int {
    kPoolIcons = 0,
    kPoolFragments = 1,  // the pieces of shattered icons
    kPoolRocks = 3,
    kPool4 = 4,
    kPool5 = 5,
    kPool7 = 7,
    kPoolGatePosts = 8,  // gate posts (2 per gate), then hazards
    kPool9 = 9,
    kPool10 = 10,
    kPoolGateCentres = 12,
    kPoolShips = 14,
};

// The role indices (structs.md "Pool roles").
struct PoolRoles {
    std::int16_t ships = 14;        // DGROUP:0x9324
    std::int16_t radar_first = 0;   // DGROUP:0x9326
    std::int16_t pool5 = 5;         // DGROUP:0x9328
    std::int16_t rocks = 3;         // DGROUP:0x934a
};
// seg9:0x22b4 then seg9:0x2588 (and seg18:0x3d6): 14, 0 or 1 for Demon's Gate, 5, 3
// [BYTES seg9:0x22c2 seg9:0x22cd seg9:0x22d0 seg9:0x22d6 seg9:0x2581 seg9:0x2588 seg18:0x428].
constexpr PoolRoles wave_roles(bool demons_gate) {
    return PoolRoles{14, static_cast<std::int16_t>(demons_gate ? 1 : 0), 5, 3};
}
// seg18:0x8bc: 20, 15, 17, 19 [BYTES seg18:0x973 seg18:0x979 seg18:0x97f seg18:0x985].
constexpr PoolRoles inner_demon_roles() { return PoolRoles{20, 15, 17, 19}; }

// The 21 pools: storage plus the parallel counts DGROUP:0x92ec (allocated) and DGROUP:0x9406
// (in use). Storage holds max(allocated, 1) records, as GlobalReAlloc does; growing zero-fills
// (GMEM_ZEROINIT), shrinking keeps the leading records. The handle array DGROUP:0x9100 has no
// counterpart: the vector is the block [DESIGN ADR 0013].
class Pools {
public:
    // seg6:0x1b62 (pools 0..14, ten zeroed records each) and seg18:0x1dd0 is not run: pools
    // 15..20 start empty until create_inner_demon_pools() [BYTES seg6:0x1b62 seg18:0x1dd0]. The start-up
    // allocation locks the blocks but writes no count: the allocated words DGROUP:0x92ec + 2p are
    // BSS zero until the first load's seg9:0x24d3-0x257e, and the revisit's stale-count guard
    // seg9:0x45a8 reads DGROUP:0x92fc before it, so the counts start at 0 while the storage holds
    // the ten records [BYTES seg6:0x1b62-0x1bc8 seg9:0x24d3-0x257e seg9:0x45a3-0x45ce].
    Pools() {
        for (int p = 0; p < kStartupPools; ++p)
            store_[ix(p)].resize(static_cast<std::size_t>(kStartupRecords), ObjectRecord{});
    }

    // seg18:0x1dd0: pools 15..20 with one 0x70-byte record each [BYTES seg18:0x1dde seg18:0x1e23].
    void create_inner_demon_pools() {
        for (int p = kInnerDemonFirstPool; p < kPoolCount; ++p) resize(p, 1);
    }
    // seg18:0x1e46 frees them [BYTES seg18:0x1e77 seg18:0x1e90].
    void free_inner_demon_pools() {
        for (int p = kInnerDemonFirstPool; p < kPoolCount; ++p) {
            store_[ix(p)].clear();
            store_[ix(p)].shrink_to_fit();
        }
    }

    std::int16_t allocated(int pool) const { return allocated_[ix(pool)]; }
    std::int16_t in_use(int pool) const { return in_use_[ix(pool)]; }
    void set_in_use(int pool, std::int16_t n) { in_use_[ix(pool)] = n; }
    // Sets the allocated count without reallocating (the counts seg9:0x22b4 writes before its
    // reallocation loop).
    void set_allocated(int pool, std::int16_t n) { allocated_[ix(pool)] = n; }
    // Reallocates pool p to max(allocated, 1) records [BYTES seg9:0x2619 seg14:0xa61].
    void realloc(int pool) {
        const int n = allocated(pool) > 1 ? allocated(pool) : 1;
        store_[ix(pool)].resize(static_cast<std::size_t>(n), ObjectRecord{});
    }
    // Sets the allocated count and reallocates.
    void resize(int pool, std::int16_t n) {
        set_allocated(pool, n);
        realloc(pool);
    }
    // seg7:0x52c7: grows pool p so record index i exists (count = i + 1 when i >= count)
    // [BYTES seg7:0x52b8 seg7:0x52be seg7:0x52c7 seg7:0x5308].
    void grow_to(int pool, std::int16_t i) {
        if (i >= allocated(pool)) {
            set_allocated(pool, add16(i, 1));
            realloc(pool);
        }
    }
    // seg7:0x1090: in-use count of pools 0..last reset to the allocated count when negative or
    // larger [BYTES seg7:0x1090 seg7:0x109b seg7:0x10aa seg7:0x10b1].
    void clamp_in_use(int last_pool) {
        for (int p = 0; p <= last_pool; ++p)
            if (in_use(p) < 0 || in_use(p) > allocated(p)) set_in_use(p, allocated(p));
    }
    // The index test at the head of seg12:0x274a: bad_index_count + 1 whenever i is at or above
    // in_use, and false when then i >= allocated, or pool = ships and i > last_ship [BYTES
    // seg12:0x2761 seg12:0x2765 seg12:0x2767 seg12:0x276b seg12:0x2777 seg12:0x277f].
    bool destroy_index_ok(int pool, std::int16_t i, std::int16_t ship_pool,
                          std::int16_t last_ship) {
        if (i < in_use(pool)) return true;
        bad_index_count = add16(bad_index_count, 1);
        if (i >= allocated(pool) || (pool == ship_pool && i > last_ship)) return false;
        return true;
    }

    // Record i of pool p; i must be below the storage size (records()).
    ObjectRecord& rec(int pool, int i) { return store_[ix(pool)][static_cast<std::size_t>(i)]; }
    const ObjectRecord& rec(int pool, int i) const {
        return store_[ix(pool)][static_cast<std::size_t>(i)];
    }
    int records(int pool) const { return static_cast<int>(store_[ix(pool)].size()); }
    bool exists(int pool) const { return !store_[ix(pool)].empty(); }

    std::int16_t bad_index_count = 0;  // DGROUP:0x9498

    // The missile entries DGROUP:0x66e0 (MissileSlot), pool 6's side table. They live beside
    // the pool storage so that every routine holding the pools reaches the one copy (the
    // launcher, the mover, the destroy seg12:0x274a, the collisions) [DESIGN]. BSS: zero at
    // start-up, as DGROUP is. m outside 0 ... 9 reads and writes a scratch entry, where the
    // original reads the next table [DESIGN].
    std::array<MissileSlot, kMissileSlots> missiles{};
    MissileSlot& missile(int m) {
        if (m < 0 || m >= kMissileSlots) return scratch_missile_ = MissileSlot{};
        return missiles[static_cast<std::size_t>(m)];
    }
    const MissileSlot& missile(int m) const {
        static const MissileSlot none{};
        if (m < 0 || m >= kMissileSlots) return none;
        return missiles[static_cast<std::size_t>(m)];
    }

private:
    MissileSlot scratch_missile_{};
    std::array<std::vector<ObjectRecord>, kPoolCount> store_{};
    std::array<std::int16_t, kPoolCount> allocated_{};  // DGROUP:0x92ec
    std::array<std::int16_t, kPoolCount> in_use_{};     // DGROUP:0x9406
};

// The record operand pool * 256 + rec that seg8:0xb76, seg8:0x1b54 and seg7:0x1208 take
// [BYTES seg8:0x1b54 seg7:0x139d].
constexpr std::int16_t pool_rec(int pool, int rec) {
    return static_cast<std::int16_t>(pool * 256 + rec);
}
constexpr int pool_of(std::int16_t pr) { return static_cast<std::uint16_t>(pr) >> 8; }
constexpr int rec_of(std::int16_t pr) { return static_cast<std::uint16_t>(pr) & 0xff; }

constexpr int kPowerups = 6;  // k = 0 ... 5 [BYTES seg16:0x3784 seg16:0x4bd8]

// --- Ship roster record (0x7c bytes; formats.md "Ship roster records") -----------------------
// One record per ship that crosses waves, in the block DGROUP:0x95a4 (far pointer DGROUP:0x6e24,
// record r at + 0x7c·r) [BYTES seg14:0x252-0x26c seg14:0xee5]. The members sit at the record's
// byte offsets with no padding (every word at an even offset; the static_asserts below check
// each one), so the saved game's roster block is these bytes in order: roster_to_bytes and
// roster_from_bytes (roster.h) copy them little-endian, field for field, for the save
// (ADR 0014 decision 1). Rows beyond formats.md's table come from work/analysis/m4/s3-roster.md
// with s3-roster-verify.md (claims 1, 5, 8, 16-18). A new record is zero everywhere seg14:0x0
// writes nothing: GlobalAlloc(0x42) zero-fills [BYTES seg14:0x252 seg14:0x256 seg14:0x258].
struct RosterRecord {
    std::int16_t shp = 0;        // +0x00 MASTER.SHP index [BYTES seg14:0x2b0 seg14:0x1457]
    std::int16_t credit10 = 0;   // +0x02 credit / 10: 15 for the player's new record [BYTES seg14:0x3cc seg9:0x2d15]
    std::int16_t resources = 0;  // +0x04 ship word +0xce [BYTES seg14:0x3d8 seg9:0x2cdb]
    std::int16_t w06 = 0;        // +0x06 ship word +0x82; the wave end's update seg9:0x2e97 [BYTES seg9:0x2c60 seg14:0x19b2]
    // +0x08 ... +0x1b: the relation memory of seg14:0x421c, five entries a, the strongest of what the ship
    // remembers of other ships (docs/re/ships.md "The relation memory (seg14:0x421c)"):
    std::array<std::int16_t, 5> revenge{};      // +0x08 + 2a: its strength (ship word +0x72 + 2j) [BYTES seg14:0x2fb]
    std::array<std::uint8_t, 5> memory_kind{};  // +0x12 + a: the event kind (ship byte +0xee + j), 0 when fresh [BYTES seg14:0x2fb]
    std::array<std::uint8_t, 5> remembered{};   // +0x17 + a: the other ship's roster index, 0xff free [BYTES seg14:0x313]
    std::uint8_t fuel40 = 0;     // +0x1c fuel / 40 (an unsigned byte to seg14:0x18c9's `mul`) [BYTES seg9:0x2c71-0x2c86 seg14:0x18c9]
    std::uint8_t slots = 0;      // +0x1d ship byte +0xcb [BYTES seg9:0x2c4f seg14:0x16da]
    std::array<std::uint8_t, 10> count{};   // +0x1e + k ship bytes +0xae + k (slot 0 written, never read back) [BYTES seg9:0x2c21 seg14:0x173b]
    std::array<std::uint8_t, 10> weapon{};  // +0x28 + k ship bytes +0xb8 + k; +0x30/+0x31 are slots 8, 9 [BYTES seg9:0x2c0a seg14:0x172f]
    // +0x32 + k: how often powerup k was bought (0 ... 5; the cheats write 6), 0 when fresh (claim 1):
    // GUNS, THRUSTERS, ENGINE, GUN, THRUST and WING ARMOUR (formats.md "Ship roster records"). The gun
    // shots read GUNS (docs/re/core.md "Power", seg8:0x7174 on), seg13:0x33d6 the other five.
    std::array<std::int8_t, kPowerups> powerup{};
    std::array<std::int8_t, 4> systems{};   // +0x38 + k the low bytes of ship words +0x26 + 2k [BYTES seg9:0x2baa seg14:0x1786]
    std::array<std::int8_t, 40> relation{}; // +0x3c + k: for roster record k, ship word +0x62 + 2j / 10 [BYTES seg9:0x2b88 seg14:0x1a2c]
    std::int8_t team = 0;        // +0x64 the SHP team byte +0x03 [BYTES seg14:0x3f3]
    std::array<char, 13> name{}; // +0x65 ... +0x71 the string seg9:0x5be0 writes: the pilot name for the player (roster.h roster_pilot_name) [BYTES seg9:0x5cb2]
    std::uint8_t wing0 = 0;      // +0x72 ship byte +0xac [BYTES seg9:0x2cb9 seg14:0x1968]
    std::uint8_t wing1 = 0;      // +0x73 ship byte +0xad [BYTES seg9:0x2cca seg14:0x1970]
    std::int8_t barrels = 0;     // +0x74 the low byte of ship word +0x24 [BYTES seg9:0x2c97 seg14:0x198a]
    std::int8_t guns = 0;        // +0x75 the gun count, 1 or 2: the low byte of ship word +0x0a [BYTES seg9:0x2ca8 seg14:0x1993]
    std::uint8_t cls = 0;        // +0x76 the class 1 ... 10 (DGROUP:0x952 bands) [BYTES seg9:0x2d91]
    std::uint8_t met = 0;        // +0x77 waves played: +1 when +0x79 != DGROUP:0x91f8 [BYTES seg14:0x10a7 seg14:0x1a0f]
    std::uint8_t run = 0;        // +0x78 a run of consecutive waves [BYTES seg14:0x19bc-0x19f3]
    std::uint8_t last_wave = 0;  // +0x79 the last DGROUP:0x91f8 the ship played [BYTES seg14:0x1a1e]
    std::uint8_t size = 0;       // +0x7a the class size seg14:0x11a8 writes back (s1-sprite.md claim 14)
    std::uint8_t gap = 0;        // +0x7b the cell gap seg14:0x11a8 writes back [BYTES seg14:0x1337]
};
constexpr std::size_t kRosterRecordSize = 0x7c;
// The byte offsets of the roster record's fields that code reaches by offset (record_bytes.h,
// PurchaseHost::roster_byte) (formats.md "Ship roster records").
namespace rosw {
constexpr int kPowerup = 0x32;           // + k, k = 0 ... 5: how often powerup k was bought (RosterRecord::powerup)
constexpr int kThrustersPowerup = 0x33;  // kPowerup + 1
constexpr int kSystems = 0x38;           // + k: engine, guns, thrust, wings: health as a byte
constexpr int kWings = 0x3b;             // kSystems + 3
constexpr int kRelation = 0x3c;          // + r: the view of the ship with roster index r, / 10; r = -1 reaches +0x3b on purpose
constexpr int kTeam = 0x64;              // the SHP team byte
constexpr int kName = 0x65;              // + k: the name's bytes, up to +0x71; a longer one runs on (roster_build.cpp)
constexpr int kWing0 = 0x72;             // wing 0 is on
constexpr int kWing1 = 0x73;             // wing 1 is on
constexpr int kBarrels = 0x74;           // gun barrels, 1 or 2
constexpr int kSize = 0x7a;              // the sheet's cell side
constexpr int kGap = 0x7b;               // the sheet's gap
}  // namespace rosw
constexpr int kRosterMaxIndex = 39;  // seg14:0xdd6 grows the block while DGROUP:0x931a <= 38 [BYTES seg14:0xdf0]

// --- Layout checks ---------------------------------------------------------------------------
static_assert(sizeof(Dword) == 4 && alignof(Dword) == 2, "Dword");
static_assert(sizeof(ObjectRecord) == kObjectRecordSize, "object record 0x70");
static_assert(sizeof(EffectEntry) == kEffectEntrySize, "effect entry 0x14");
static_assert(sizeof(MissileSlot) == kMissileSlotSize, "missile entry 0x1c");
static_assert(sizeof(ShipRecord) == kShipRecordSize, "ship record 0x15a");
static_assert(sizeof(RosterRecord) == kRosterRecordSize, "roster record 0x7c");
static_assert(offsetof(RosterRecord, credit10) == 0x02 && offsetof(RosterRecord, resources) == 0x04 &&
                  offsetof(RosterRecord, w06) == 0x06 && offsetof(RosterRecord, revenge) == 0x08 &&
                  offsetof(RosterRecord, memory_kind) == 0x12 && offsetof(RosterRecord, remembered) == 0x17 &&
                  offsetof(RosterRecord, fuel40) == 0x1c && offsetof(RosterRecord, slots) == 0x1d &&
                  offsetof(RosterRecord, count) == 0x1e && offsetof(RosterRecord, weapon) == 0x28 &&
                  offsetof(RosterRecord, powerup) == rosw::kPowerup && sizeof(RosterRecord::powerup) == 6 &&
                  offsetof(RosterRecord, systems) == 0x38 && offsetof(RosterRecord, relation) == 0x3c &&
                  offsetof(RosterRecord, team) == 0x64 && offsetof(RosterRecord, name) == 0x65 &&
                  offsetof(RosterRecord, wing0) == 0x72 && offsetof(RosterRecord, wing1) == 0x73 &&
                  offsetof(RosterRecord, barrels) == 0x74 && offsetof(RosterRecord, guns) == 0x75 &&
                  offsetof(RosterRecord, cls) == 0x76 && offsetof(RosterRecord, met) == 0x77 &&
                  offsetof(RosterRecord, run) == 0x78 && offsetof(RosterRecord, last_wave) == 0x79 &&
                  offsetof(RosterRecord, size) == 0x7a && offsetof(RosterRecord, gap) == 0x7b,
              "formats.md: roster record offsets");
static_assert(offsetof(RosterRecord, systems) == rosw::kSystems && offsetof(RosterRecord, relation) == rosw::kRelation &&
                  offsetof(RosterRecord, team) == rosw::kTeam && offsetof(RosterRecord, name) == rosw::kName &&
                  offsetof(RosterRecord, wing0) == rosw::kWing0 && offsetof(RosterRecord, wing1) == rosw::kWing1 &&
                  offsetof(RosterRecord, barrels) == rosw::kBarrels && offsetof(RosterRecord, size) == rosw::kSize &&
                  offsetof(RosterRecord, gap) == rosw::kGap,
              "the roster offsets name the record's members");
static_assert(sizeof(ShipTable) == kShipCount * kShipRecordSize, "ship table");
static_assert(kDgShipRecords + kShipCount * kShipRecordSize == 0x7b60, "structs.md: next table at DGROUP:0x7b60");
static_assert(kStartupRecords * kObjectRecordSize == kStartupBytes, "0x460 = ten records");
static_assert(kDgPoolTable + 4 * kPoolCount == 0x1e4c, "table ends at DGROUP:0x1e4b");
static_assert(kDgPoolTable + 4 * kPoolShips == kDgPool14Ptr, "DGROUP:0x1e30 = pool 14");
static_assert(kDgPoolTable + 4 * 15 == kDgPool15Ptr, "DGROUP:0x1e34 = pool 15");

}  // namespace is::world
