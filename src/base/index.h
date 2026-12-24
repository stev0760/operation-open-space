// The index cast. Portable; includes the standard library only.
#pragma once

#include <cstddef>

namespace is {

// A subscript for a standard container from an int. A negative k gives a subscript past any
// container, which a checked build refuses.
constexpr std::size_t ix(int k) { return static_cast<std::size_t>(k); }

}  // namespace is
