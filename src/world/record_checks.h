// The index checks of the World's record tables and the small readings several routines share.
// Portable.
#pragma once

#include <cstdint>

#include "world/records.h"

namespace is::world {

// Whether i names one of the eight ship records (DGROUP:0x7090).
constexpr bool ship_ok(int i) { return i >= 0 && i < kShipCount; }

// Whether (pool, rec) names a record of the pools' storage.
inline bool rec_ok(const Pools& p, int pool, int rec) {
    return pool >= 0 && pool < kPoolCount && rec >= 0 && rec < p.records(pool);
}

// The object's byte +0x50, signed: a virus's charge.
constexpr std::int8_t charge_of(const ObjectRecord& o) { return s8(o.charge); }

// Whether the deadline lies strictly before now, unsigned: `cmp dword [deadline], now; jae
// skip`. A deadline equal to now has not passed.
constexpr bool deadline_passed(std::uint32_t deadline, std::uint32_t now) { return deadline < now; }

}  // namespace is::world
