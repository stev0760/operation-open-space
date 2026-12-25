// The guarded readings the pilot's routines share (pilot_think.cpp, pilot_goal.cpp,
// pilot_hazard.cpp, pilot_weapon.cpp, pilot_orders.cpp, pilot_tick.cpp). Portable.
#pragma once

#include <cstdint>

#include "base/guard.h"
#include "world/guard_scratch.h"
#include "world/pilot_think.h"
#include "world/record_checks.h"

namespace is::world {

// The ship record of an index from a record word: outside the table the reads see a zeroed
// scratch record, logged once through `once` [DESIGN ADR 0016 decision 2]. Each group of files
// that share an internal header, or a file alone, names a type of its own as Owner, whose kShip is
// its record of guard_scratch.h: its routines keep the reference across calls into the other files.
template <class Owner>
ShipRecord& ship_or_zero(PilotCtx& c, int j, base::LogOnce& once, const char* address) {
    if (ship_ok(j)) return c.s(j);
    ShipRecord& zero = guard_scratch(c.w).*Owner::kShip;
    zero = ShipRecord{};
    base::guard_todo(once, "a ship index outside the ship table", address);
    return zero;
}

// The last ship index DGROUP:0x9316 as a loop bound over the ship table: past 7 the original's
// loops read other DGROUP blocks; the port stops at 7 [DESIGN ADR 0016 decision 2].
inline int last_ship_bound(std::int16_t last_ship, base::LogOnce& once, const char* address) {
    if (last_ship < kShipCount) return last_ship;
    base::guard_todo(once, "DGROUP:0x9316 past the ship table", address);
    return kShipCount - 1;
}

// seg8:0x285a from object `first` to object `second` (pushed in that order), in cells.
inline std::int16_t cells_from(const ObjectRecord& first, const ObjectRecord& second) {
    std::int16_t dx = 0, dy = 0;
    return cells_between(first, second.x, second.y, dx, dy);
}

// sext(word +0xce) + dword +0xdc, wrapping on 32 bits (`movsx eax; add eax`) [BYTES
// seg13:0x7440-0x7446].
inline std::int32_t resources_and_credit(const ShipRecord& s) {
    return add32(ship_w(s, pw::kResources), to_i32(ship_d(s, pw::kCredit)));
}

}  // namespace is::world
