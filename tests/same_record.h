// Test helper: whether two records of the game hold the same values, for a test that one of them was left alone. Portable
// and header-only.
#pragma once

#include <cstring>
#include <type_traits>

namespace is::test {

// For a record whose bytes are all values, without a pad byte.
template <class Record>
bool same_record(const Record& a, const Record& b) {
    static_assert(std::has_unique_object_representations_v<Record>);
    return std::memcmp(&a, &b, sizeof(Record)) == 0;
}

}  // namespace is::test
