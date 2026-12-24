// The byte offsets of a 0x297-byte directory record's fields (formats.md "Directory records",
// nav.md "Directory records"), for Navigation (dir_bytes.h) and for world::DirRecord. Portable;
// includes nothing, so that the world's headers do not see Navigation's tree.
#pragma once

namespace is::nav {

// The first 2 x kDirGates of the pool-8 records are the gate posts; a run's constant is its base.
constexpr int kDirHazardX = 0x00;       // + 4k: x of pool-8 record k at the last placement
constexpr int kDirHazardY = 0x02;       // + 4k: its y
constexpr int kDirCategories = 0xa0;    // + c, c = 0 ... 4: the category counts, lo8(World::categories) (world.md "Categories")
constexpr int kDirSmallRocks = 0xa0;    // category 0: the live small rocks (mass 350)
constexpr int kDirBigRocks = 0xa1;      // category 1: the live big rocks (mass 1400)
constexpr int kDirBlocks = 0xa2;        // category 2: lo8(DGROUP:0x933e)
constexpr int kDirViruses = 0xa3;       // category 3: the live viruses (pool 9) (hazards.md "A revisited directory")
constexpr int kDirGuns = 0xa4;          // category 4: lo8(DGROUP:0x9342)
constexpr int kDirBlockCount = 0xa5;    // + k: the blocks of block class k, lo8(DGROUP:0x4ee4 + 2k)
constexpr int kDirGunCount = 0xa7;      // + k: the guns of gun class k, lo8(DGROUP:0x4ee0 + 2k)
constexpr int kDirBlockClass = 0xa9;    // + k: block class k
constexpr int kDirGunClass = 0xab;      // + k: gun class k, World::hazard_class
constexpr int kDirGates = 0xad;         // the number of gates; in a race -1 - the course number
constexpr int kDirHazardDamage = 0xae;  // + 2k: the damage of pool-8 record k, negated for one whose weapon word is -3
constexpr int kDirHazardAngle = 0xfe;   // + 2k: the angle of pool-8 record k in 1/8 degree
constexpr int kDirDestroyed = 0x14e;    // icons destroyed here [BYTES seg6:0x5b20]
constexpr int kDirCaptured = 0x150;     // icons captured here [BYTES seg6:0x5b20]
constexpr int kDirPath = 0x152;         // 110 bytes [BYTES seg6:0x36e4 seg6:0x377f]
constexpr int kDirPathBytes = 110;
constexpr int kDirResidents = 0x1c0;    // + j, j = 0 ... 7: the roster indices of the ships present, 0xff free
constexpr int kDirIconOverlay = 0x1c8;  // + s: the overlay of icon slot s: 0 none, 1 the virus's green, 2 ice
constexpr int kDirState = 0x1d0;        // 2 complete, 1 icons remain, 0 placed with none left over [BYTES seg6:0x598c]
constexpr int kDir1d1 = 0x1d1;          // cleared at the briefing of a new directory [OPEN]
constexpr int kDirIconDamage = 0x1d2;   // + 2s: the damage of icon slot s
constexpr int kDirIconsTaken = 0x1e2;   // + n / 8: the bitmap of icons captured or destroyed, bit n % 8 for icon n
constexpr int kDirPlaceFirst = 0x232;   // + p: the place table, place p: lo8(entry +0x0)
constexpr int kDirPlaceEnd = 0x23c;     // + p: lo8(entry +0x2)
constexpr int kDirPlaceRadius = 0x246;  // + p: lo8(entry +0x4 / 80)
constexpr int kDirPlaceIcon = 0x250;    // + p: lo8(entry +0x6)
constexpr int kDirPlaceType = 0x25a;    // + p: lo8(entry +0x8)
constexpr int kDirPlaceCount = 0x264;   // lo8(DGROUP:0x9344)
constexpr int kDirPlaceRate = 0x265;    // + p: lo8(entry +0xe)
constexpr int kDirPlaceCentre = 0x26f;  // + 4p: entry +0xa, then +0xc at + 2

}  // namespace is::nav
