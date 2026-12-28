// How a part of the program is made (src/base/make_zeroed.h): what no initialiser sets is 0 whatever
// the heap held, and a type with a constructor written by hand is told apart, since it is not zeroed.
#include "base/make_zeroed.h"

#include <cstddef>
#include <cstring>
#include <new>
#include <string>
#include <type_traits>

#include "doctest.h"

namespace {

// Heap memory that is not 0, as the program's is after other objects.
struct FilledHeap {
    static void* operator new(std::size_t size) {
        void* p = ::operator new(size);
        std::memset(p, 0xCD, size);
        return p;
    }
    static void operator delete(void* p) { ::operator delete(p); }
};

// Two members without a first value, against the rule of .clang-tidy: that make_zeroed zeroes them
// is what the test shows.
// NOLINTBEGIN(custom-member-without-a-value,cppcoreguidelines-pro-type-member-init)
struct Part : FilledHeap {
    int set = 7;
    int unset;
    const char* pointer;
    std::string text;
};
// NOLINTEND(custom-member-without-a-value,cppcoreguidelines-pro-type-member-init)

struct WithConstructor {
    WithConstructor() {}
    int unset = 0;
};
struct WithDefaulted {
    WithDefaulted() = default;
    WithDefaulted(const WithDefaulted&) = delete;
    int unset = 0;
};

}  // namespace

static_assert(std::is_aggregate_v<Part> && std::is_aggregate_v<WithDefaulted>);
static_assert(!std::is_aggregate_v<WithConstructor>);

TEST_CASE("make_zeroed: what no initialiser sets is 0, whatever the heap held") {
    const auto part = is::base::make_zeroed<Part>();
    CHECK(part->set == 7);
    CHECK(part->unset == 0);
    CHECK(part->pointer == nullptr);
    CHECK(part->text.empty());
}
