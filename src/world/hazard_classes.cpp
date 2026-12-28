// The hazard class table DGROUP:0x4d90 and its writer seg10:0x2ffa (hazard_classes.h).
#include "world/hazard_classes.h"

#include "world/world.h"

namespace is::world {

namespace {

// Rows 1-12 as seg10:0x2ffa leaves them, in field order: category, image key, stationary, weapon,
// burst, level, byte +6, pick weight, (+8 and +9 are the builder's), mass, max damage, graphic A,
// graphic B, name id. The routine stores the non-zero fields with immediates, grouped by value
// [BYTES seg10:0x3007-0x31fc]; hazards.md 3.1's table holds the same rows, and the oracle's dumps
// read them back byte for byte [ORACLE probe-0001] [ORACLE hazards-0002].
struct RowValues {
    std::uint8_t category = 0;
    std::int8_t image_key = 0;
    std::uint8_t stationary = 0;
    std::int8_t weapon = 0;
    std::int8_t burst = 0;
    std::int8_t level = 0;
    std::uint8_t unread_06 = 0;
    std::int8_t pick_weight = 0;
    std::int16_t mass = 0, max_damage = 0, graphic_a = 0, graphic_b = 0, name_id = 0;
};
constexpr std::array<RowValues, 12> kRows = {{
    {kHazardBlock, 0, 0, 5, 0, 3, 1, 8, 0, 0, 0, 0, 2170},           // 1 FIRE BLOCK, FIREBALLS
    {kHazardBlock, 0, 0, 4, 0, 4, 1, 8, 0, 0, 0, 0, 2171},           // 2 SNOW BLOCK, SNOWBALLS
    {kHazardBlock, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 2172},           // 3 COURSE FLAG
    {kHazardBlock, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 2173},           // 4 WALL
    {kHazardGun, 3, 1, 1, 1, 4, 0, 6, 900, 200, 620, 610, 2174},     // 5 GUN TURRET, RING OF DEATH
    {kHazardGun, 3, 0, 10, 0, 6, 0, 8, 600, 60, 640, 610, 2175},     // 6 MINE LAYER, REAR-DEPLOYED MINES
    {kHazardGun, 2, 1, 11, 0, 5, 0, 5, 1000, 100, 640, 610, 2176},   // 7 MISSILE LAUNCHER, DUMB MISSILES
    {kHazardGun, 2, 0, 5, 0, 2, 0, 7, 250, 100, 640, 630, 2177},     // 8 FLAME THROWER, FIREBALLS
    {kHazardGun, 3, 1, kFanWeapon, 0, 6, 0, 10, 8000, 60, 850, -1, 2179},  // 9 FAN: no weapon, no graphic B
    {kHazardGun, 1, 0, 4, 0, 3, 0, 4, 400, 100, 640, 700, 2178},     // 10 SNOW BLOWER, SNOWBALLS
    {kHazardGun, 4, 0, 16, 0, 4, 0, 8, 150, 100, 640, 610, 2180},    // 11 DOUGHNUT LAUNCHER, DOUGHNUTS
    {kHazardGun, 2, 1, 14, 0, 7, 0, 6, 1300, 50, 640, 700, 2181},    // 12 BATTERY LAUNCHER, BATTERIES
}};
// Rows 9 and 10 hold the names in the order FAN 2179, SNOW BLOWER 2178 [BYTES seg10:0x315b
// seg10:0x30b9].

LogOnce g_once_row;  // the log-once flag of hazard_class_row's guard

}  // namespace

void fill_hazard_classes(HazardClassTable& table) {
    for (std::size_t i = 0; i < kRows.size(); ++i) {
        const RowValues& v = kRows[i];
        HazardClass& r = table[i + 1];
        r.category = v.category;
        r.image_key = v.image_key;
        r.stationary = v.stationary;
        r.weapon = v.weapon;
        r.burst = v.burst;
        r.level = v.level;
        r.unread_06 = v.unread_06;
        r.pick_weight = v.pick_weight;
        // cell_side (+0x08) and cell_gap (+0x09) stay: seg10:0x18b0 writes them.
        r.mass = v.mass;
        r.max_damage = v.max_damage;
        r.graphic_a = v.graphic_a;
        r.graphic_b = v.graphic_b;
        r.name_id = v.name_id;
    }
}

const HazardClass& hazard_class_row(const HazardClassTable& table, int c) {
    static const HazardClass kNoRow{};
    if (c < 0 || c >= kHazardClassRows) {
        guard_todo(g_once_row, "a hazard class outside DGROUP:0x4d90's 13 rows", "DGROUP:0x4d90");
        return kNoRow;
    }
    return table[static_cast<std::size_t>(c)];
}

}  // namespace is::world
