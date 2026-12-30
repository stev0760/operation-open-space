// The generator of a driver (event_source.h Driver): the same numbers for the same seed in every
// build, and never the game's own. Portable.
#pragma once

#include <cstdint>

namespace is::debug {

class DriverRandom {
public:
    explicit DriverRandom(std::uint32_t seed) : state_(seed) {}

    // A number below `bound`, which is at most 0x8000; 0 for a bound of 0 or 1. Every call draws.
    std::uint32_t below(std::uint32_t bound) {
        state_ = state_ * 1103515245u + 12345u;
        return bound == 0 ? 0 : (state_ >> 16 & 0x7fffu) % bound;
    }
    // Once in `n` calls on the average.
    bool one_in(std::uint32_t n) { return below(n) == 0; }

private:
    std::uint32_t state_ = 0;
};

// How long a player thinks from one act to the next.
constexpr std::uint32_t kShortestThoughtMs = 300, kThoughtSpreadMs = 1200;
inline std::uint32_t thought(DriverRandom& random) { return kShortestThoughtMs + random.below(kThoughtSpreadMs); }

}  // namespace is::debug
