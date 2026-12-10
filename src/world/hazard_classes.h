// The hazard class table DGROUP:0x4d90 (docs/re/hazards.md 3.1): thirteen rows of 0x14 bytes,
// one per class of the pool-8 records past the gate posts, and its writer seg10:0x2ffa, which the
// state-1 load runs after its first generator run (seg10:0xb4 after seg10:0xad). Rows 1-4 are the
// block classes (FIRE BLOCK, SNOW BLOCK and the race's COURSE FLAG and WALL), rows 5-12 the gun
// classes; rows 0 and 13-15 are never written. Portable, no Win32.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace is::world {

// The category byte +0x00: the pick that takes the class (hazards.md 1.1) and the pool-8 kind
// word the placement gives its records [BYTES seg9:0x4263 seg9:0x4355 seg9:0x18b4 seg9:0x1bd2].
enum HazardCategory : std::uint8_t {
    kHazardNone = 0,   // rows 0 and 13-15, and every row before the first fill
    kHazardBlock = 1,  // picked into DGROUP:0x4ee8 / 0x4eea, pool-8 kind 1
    kHazardGun = 2,    // picked into DGROUP:0x4ed4 / 0x4ed6, pool-8 kind 2
};

// The class numbers, the row index into the table and the class word DGROUP:0x3d80 + 0x34·k of a
// pool-8 record [BYTES seg10:0x3007-0x31fc].
enum HazardClassId : int {
    kFireBlock = 1,
    kSnowBlock = 2,
    kCourseFlag = 3,
    kWall = 4,
    kGunTurret = 5,
    kMineLayer = 6,
    kMissileLauncher = 7,
    kFlameThrower = 8,
    kFan = 9,
    kSnowBlower = 10,
    kDoughnutLauncher = 11,
    kBatteryLauncher = 12,
};

// One row, DGROUP:0x4d90 + 0x14·c, its members at the original's byte offsets (the
// static_asserts below). Bytes the readers sign-extend (`cbw`) are signed.
struct HazardClass {
    // +0x00: HazardCategory [BYTES seg9:0x4263 seg9:0x4355].
    std::uint8_t category = 0;
    // +0x01: copied sign-extended into entry +0x2a (DGROUP:0x3d7a), the image builder's key and
    // colour selector (1 -> 9, 4 -> 15, else 12) [BYTES seg9:0x1a88 seg10:0x1e10].
    std::int8_t image_key = 0;
    // +0x02: 1 STATIONARY (string 2072), 0 MOVING (2073); the object's `fixed` +0x54 outside a
    // race, and the special places' budget [BYTES seg9:0x1acf seg9:0x48b9 seg9:0x48e3 seg17:0x76c3].
    std::uint8_t stationary = 0;
    // +0x03: the weapon, entry +0x0a (DGROUP:0x3d5a); -1 none (the FAN) [BYTES seg9:0x1915
    // seg9:0x1a91 seg9:0x4233 seg9:0x4391].
    std::int8_t weapon = 0;
    // +0x04: the burst flag (the turret), entry +0x18 (DGROUP:0x3d68) [BYTES seg9:0x1a9a].
    std::int8_t burst = 0;
    // +0x05: the level the picks compare with DGROUP:0x9334; level + 3 is the class's weight in
    // DGROUP:0x992 [BYTES seg9:0x3307 seg9:0x41ef seg9:0x4294 seg9:0x436f seg9:0x46d6].
    std::int8_t level = 0;
    // +0x06: 1 for rows 1 and 2; no instruction reads it [BYTES seg10:0x30e1-0x311e].
    std::uint8_t unread_06 = 0;
    // +0x07: the gun pick's weight, score += 5·byte (`imul byte`) [BYTES seg9:0x422c].
    std::int8_t pick_weight = 0;
    // +0x08: the cell side in pixels at Size 1, written by the image builder seg10:0x18b0, not by
    // seg10:0x2ffa [BYTES seg10:0x1dc1 seg9:0x1c82 seg10:0x9ee8 seg17:0x1c08].
    std::int8_t cell_side = 0;
    // +0x09: the cell gap in pixels, written by seg10:0x18b0 [BYTES seg10:0x1dc8 seg9:0x1c5e
    // seg10:0x9eca].
    std::int8_t cell_gap = 0;
    // +0x0a: the object's `mass` +0x44; the briefing's difficulty [BYTES seg9:0x1aa3 seg17:0x763d].
    std::int16_t mass = 0;
    // +0x0c: the object's `max_damage` +0x2c, its strength [BYTES seg9:0x1af7].
    std::int16_t max_damage = 0;
    // +0x0e: graphic A, the turning part, entry +0x20 (DGROUP:0x3d70) [BYTES seg9:0x1a74].
    std::int16_t graphic_a = 0;
    // +0x10: graphic B, the base, entry +0x22 (DGROUP:0x3d72); -1 none [BYTES seg9:0x1a80].
    std::int16_t graphic_b = 0;
    // +0x12: the name's string id; the plural is id + 10000 [BYTES seg3:0x1831 seg17:0x74e3].
    std::int16_t name_id = 0;
};
static_assert(sizeof(HazardClass) == 0x14, "hazards.md 3.1: rows of 0x14 bytes");
static_assert(offsetof(HazardClass, image_key) == 0x01 && offsetof(HazardClass, stationary) == 0x02 &&
                  offsetof(HazardClass, weapon) == 0x03 && offsetof(HazardClass, burst) == 0x04 &&
                  offsetof(HazardClass, level) == 0x05 && offsetof(HazardClass, unread_06) == 0x06 &&
                  offsetof(HazardClass, pick_weight) == 0x07 && offsetof(HazardClass, cell_side) == 0x08 &&
                  offsetof(HazardClass, cell_gap) == 0x09 && offsetof(HazardClass, mass) == 0x0a &&
                  offsetof(HazardClass, max_damage) == 0x0c && offsetof(HazardClass, graphic_a) == 0x0e &&
                  offsetof(HazardClass, graphic_b) == 0x10 && offsetof(HazardClass, name_id) == 0x12,
              "hazards.md 3.1: the row's fields");

constexpr int kHazardClassRows = 13;  // rows 0 ... 12; the picks loop over 1 ... 12 [BYTES seg9:0x4259 seg9:0x43c0]
using HazardClassTable = std::array<HazardClass, kHazardClassRows>;

// The weapon byte +0x03 of the FAN, which fires nothing and spins (weapon -1 blows, -3 sucks)
// [BYTES seg10:0x30bf seg9:0x1b54].
constexpr std::int8_t kFanWeapon = -1;
// The FIREBALLS weapon (5): the kind-4 wave's pick bonus [BYTES seg9:0x4233 seg9:0x4391].
constexpr std::int8_t kFireballsWeapon = 5;

// seg10:0x2ffa: rows 1-12 as its immediates store them [BYTES seg10:0x3007-0x31fc]. The routine
// stores no byte of +0x08 and +0x09, which belong to the image builder, so those keep what the
// table held; every other byte of rows 1-12 that it does not store is zero in the original's BSS
// and has no other writer, so the port writes the whole row but those two. Rows 0 and 13-15 are
// not touched.
void fill_hazard_classes(HazardClassTable& table);

// Row c of the table, or a zero row for a class outside 0 ... 12, logged once (the original reads
// the neighbouring DGROUP bytes: row -1 lies at DGROUP:0x4d7c) [DESIGN ADR 0016 decision 2].
const HazardClass& hazard_class_row(const HazardClassTable& table, int c);

}  // namespace is::world
