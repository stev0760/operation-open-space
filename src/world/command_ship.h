// The ship readings commands.cpp and reactions.cpp share. Portable.
#pragma once

#include "base/guard.h"
#include "world/commands.h"
#include "world/guard_scratch.h"
#include "world/pilot.h"
#include "world/record_checks.h"

namespace is::world {

// A ship record by index: outside the table it reads a zeroed scratch record, logged once per
// address, and writes are lost [DESIGN ADR 0016 decision 2].
inline ShipRecord& command_ship(CommandCtx& c, int j, const char* address) {
    if (ship_ok(j)) return c.p.s(j);
    ShipRecord& zero = guard_scratch(c.p.w).command_ship;
    zero = ShipRecord{};
    base::guard_todo_site("a ship record past the eight-record table reads 0", address);
    return zero;
}

// The pool-14 object `state` +0x18 through DGROUP:0x1e30: the literal pool 14, not the pool
// DGROUP:0x9324 (pitfalls.md).
inline bool ship_in_play(CommandCtx& c, int j) { return c.p.obj(kPoolShips, j).state == 0; }

// Ship j's byte +0xec.
inline bool ship_alive(CommandCtx& c, int j) {
    return ship_b(command_ship(c, j, "seg13:0x717c"), pw::kAlive) != 0;
}

}  // namespace is::world
