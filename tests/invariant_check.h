// Test helper: a World that a test has set up or flown breaks none of the invariants
// (src/world/invariants.h); the breach is the failure's text. Portable and header-only.
#pragma once

#include <optional>
#include <string>

#include "doctest.h"
#include "world/invariants.h"

namespace is::test {

inline void check_invariants(const world::World& w, bool in_wave) {
    const std::optional<world::Breach> b = world::first_breach(w, in_wave);
    const std::string said = b ? world::breach_text(*b) : std::string();
    CHECK_MESSAGE(!b, said);
}

}  // namespace is::test
