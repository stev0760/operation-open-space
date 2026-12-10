// Test helper: the allocated counts of pools 0 ... 14 as a load leaves a fixture that holds the
// ten start-up records of each pool. Pools() starts every count at 0, as the original's BSS words
// DGROUP:0x92ec + 2p are until the first load (records.h), so a fixture that drives a wave routine
// without a load sets the counts its records stand for [DESIGN].
#pragma once

#include "world/records.h"

namespace is::test {

inline void counts_as_loaded(is::world::Pools& p) {
    for (int k = 0; k < is::world::kStartupPools; ++k)
        p.set_allocated(k, static_cast<std::int16_t>(p.records(k)));
}

}  // namespace is::test
