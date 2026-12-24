// platform::UniqueHandle and platform::MaybeOwned with counting traits: every handle closed
// exactly once, never a value that is not a handle, and moves, resets and releases that leave
// nothing open twice. Portable: runs natively and under the sanitizers.
#include <array>
#include <type_traits>
#include <utility>

#include "doctest.h"
#include "platform/unique_handle.h"

using is::platform::MaybeOwned;
using is::platform::UniqueHandle;

namespace {

// Handles are small ints; closes()[h] counts the closes of h, and every value outside the
// table is counted in stray().
constexpr int kHandles = 16;
std::array<int, kHandles>& closes() {
    static std::array<int, kHandles> counts{};
    return counts;
}
int& stray() {
    static int n = 0;
    return n;
}
void count_close(int h) noexcept {
    if (h >= 0 && h < kHandles)
        ++closes()[static_cast<std::size_t>(h)];
    else
        ++stray();
}
int closed(int h) { return closes()[static_cast<std::size_t>(h)]; }
int total_closes() {
    int n = stray();
    for (int c : closes()) n += c;
    return n;
}
void clear_counts() {
    closes().fill(0);
    stray() = 0;
}

// 0 is the one invalid value.
struct CountingTraits {
    using handle_type = int;
    static handle_type invalid() noexcept { return 0; }
    static void close(handle_type h) noexcept { count_close(h); }
};
using Owner = UniqueHandle<CountingTraits>;

// 0 (empty) and -1 (the failure value of a CreateFileW-like call) are both not handles.
struct TwoInvalidTraits {
    using handle_type = int;
    static handle_type invalid() noexcept { return 0; }
    static bool is_valid(handle_type h) noexcept { return h != 0 && h != -1; }
    static void close(handle_type h) noexcept { count_close(h); }
};
using TwoInvalidOwner = UniqueHandle<TwoInvalidTraits>;

using Holder = MaybeOwned<CountingTraits>;

// The same object under another name, so a self-move is written without the compiler's
// self-move warning (which is right everywhere but in this test).
template <class T>
T& same(T& t) {
    return t;
}

static_assert(!std::is_copy_constructible_v<Owner> && !std::is_copy_assignable_v<Owner>);
static_assert(std::is_nothrow_move_constructible_v<Owner> && std::is_nothrow_move_assignable_v<Owner>);
static_assert(std::is_nothrow_destructible_v<Owner>);
static_assert(!std::is_convertible_v<Owner, int>, "no implicit conversion to the raw handle");
static_assert(!std::is_convertible_v<Owner, bool>, "the test for a handle is explicit");
static_assert(std::is_constructible_v<bool, const Owner&>);
static_assert(noexcept(std::declval<Owner&>().reset()) && noexcept(std::declval<Owner&>().get()));
static_assert(!std::is_copy_constructible_v<Holder> && std::is_nothrow_move_constructible_v<Holder>);
static_assert(!std::is_convertible_v<Holder, int>);
static_assert(std::is_convertible_v<Owner&&, Holder>, "an owner hands over to a holder");
static_assert(!std::is_convertible_v<Owner&, Holder>, "only by a move");

}  // namespace

TEST_CASE("UniqueHandle: an owner closes its handle exactly once, at the end of its scope") {
    clear_counts();
    {
        const Owner h(3);
        CHECK(h);
        CHECK(h.get() == 3);
        CHECK(closed(3) == 0);
    }
    CHECK(closed(3) == 1);
    CHECK(total_closes() == 1);
}

TEST_CASE("UniqueHandle: an empty owner and the invalid value close nothing") {
    clear_counts();
    {
        const Owner empty;
        CHECK_FALSE(empty);
        CHECK(empty.get() == 0);
        const Owner invalid(0);
        CHECK_FALSE(invalid);
    }
    CHECK(total_closes() == 0);
}

TEST_CASE("UniqueHandle: a second invalid value is kept as given, never closed, and tests false") {
    clear_counts();
    {
        const TwoInvalidOwner failed(-1);
        CHECK_FALSE(failed);
        CHECK(failed.get() == -1);  // the value as the call gave it
        const TwoInvalidOwner empty;
        CHECK_FALSE(empty);
        TwoInvalidOwner h(5);
        CHECK(h);
        h.reset(-1);  // closes 5, holds the failure value
        CHECK(closed(5) == 1);
        CHECK_FALSE(h);
    }
    CHECK(total_closes() == 1);
    CHECK(stray() == 0);
}

TEST_CASE("UniqueHandle: a move leaves the source empty and the handle closed once") {
    clear_counts();
    {
        Owner a(4);
        Owner b(std::move(a));
        CHECK_FALSE(a);  // the moved-from state is the test
        CHECK(a.get() == 0);
        CHECK(b.get() == 4);
        CHECK(total_closes() == 0);
    }
    CHECK(closed(4) == 1);
    CHECK(total_closes() == 1);
}

TEST_CASE("UniqueHandle: move-assignment closes the old handle at once and takes the new one") {
    clear_counts();
    {
        Owner a(6);
        Owner b(7);
        b = std::move(a);
        CHECK(closed(7) == 1);  // b's old handle, at the assignment
        CHECK(closed(6) == 0);
        CHECK(b.get() == 6);
        CHECK_FALSE(a);
        Owner empty;
        b = std::move(empty);  // an empty source: b closes 6 and ends empty
        CHECK(closed(6) == 1);
        CHECK_FALSE(b);
    }
    CHECK(total_closes() == 2);
}

TEST_CASE("UniqueHandle: a self-move keeps the handle and closes nothing") {
    clear_counts();
    {
        Owner a(8);
        a = std::move(same(a));
        CHECK(a);
        CHECK(a.get() == 8);
        CHECK(total_closes() == 0);
    }
    CHECK(closed(8) == 1);
    CHECK(total_closes() == 1);
}

TEST_CASE("UniqueHandle: reset closes the old handle; resetting to the same handle keeps it") {
    clear_counts();
    {
        Owner a(9);
        a.reset(10);
        CHECK(closed(9) == 1);
        CHECK(a.get() == 10);
        a.reset(a.get());  // the handle it holds: kept, not closed
        CHECK(closed(10) == 0);
        CHECK(a.get() == 10);
        a.reset();
        CHECK(closed(10) == 1);
        CHECK_FALSE(a);
        a.reset();  // empty: nothing more
    }
    CHECK(total_closes() == 2);
}

TEST_CASE("UniqueHandle: release gives the handle away unclosed") {
    clear_counts();
    int given = 0;
    {
        Owner a(11);
        given = a.release();
        CHECK_FALSE(a);
    }
    CHECK(given == 11);
    CHECK(total_closes() == 0);
    {
        const Owner back(given);  // a new owner takes it over
    }
    CHECK(closed(11) == 1);
}

TEST_CASE("MaybeOwned: an owned handle is closed once, a borrowed one never") {
    clear_counts();
    {
        const Holder owned = Owner(12);
        CHECK(owned);
        CHECK(owned.owned());
        CHECK(owned.get() == 12);
        const Holder borrowed = Holder::borrowed(13);
        CHECK(borrowed);
        CHECK_FALSE(borrowed.owned());
        CHECK(borrowed.get() == 13);
        const Holder empty;
        CHECK_FALSE(empty);
        CHECK_FALSE(empty.owned());
    }
    CHECK(closed(12) == 1);
    CHECK(closed(13) == 0);
    CHECK(total_closes() == 1);
}

TEST_CASE("MaybeOwned: moves carry the handle and its ownership; the source ends empty") {
    clear_counts();
    {
        Holder a = Owner(14);
        Holder b(std::move(a));
        CHECK_FALSE(a);
        CHECK_FALSE(a.owned());
        CHECK(b.owned());
        CHECK(b.get() == 14);
        Holder c = Holder::borrowed(15);
        c = std::move(b);  // c held a borrowed handle: nothing closed
        CHECK(total_closes() == 0);
        CHECK(c.get() == 14);
        CHECK(c.owned());
        c = Holder::borrowed(15);  // c owned 14: closed now
        CHECK(closed(14) == 1);
        CHECK(c.get() == 15);
        CHECK_FALSE(c.owned());
        c = std::move(same(c));  // self-move: unchanged
        CHECK(c.get() == 15);
        c.reset();
        CHECK_FALSE(c);
    }
    CHECK(closed(15) == 0);
    CHECK(total_closes() == 1);
}

TEST_CASE("MaybeOwned: reset closes an owned handle") {
    clear_counts();
    Holder a = Owner(2);
    a.reset();
    CHECK(closed(2) == 1);
    CHECK_FALSE(a);
    CHECK_FALSE(a.owned());
    a.reset();
    CHECK(total_closes() == 1);
}
