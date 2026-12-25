// Two Worlds in one process share no state of the modules (src/world/world_parts.h): what one
// writes the other does not see, and a World made afterwards starts from the first values. A World
// and its parts leave no byte unset when they are made on used memory.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <tuple>
#include <type_traits>
#include <utility>

#include "doctest.h"
#include "world/update.h"
#include "world/world_parts.h"

using namespace is::world;

namespace {

// Whether two parts hold the same bytes. A World makes its parts on zeroed memory, so the padding
// of two unwritten ones is equal too, and a member added later is compared without a line here.
template <class T>
bool same_bytes(const T& a, const T& b) {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::memcmp(&a, &b, sizeof(T)) == 0;
}

// `part` gives a module's words of a World. Every byte of one World's is written.
template <class Part>
void check_apart(Part part) {
    World written;
    World other;
    const World fresh;
    auto& mine = part(written);
    REQUIRE(same_bytes(mine, part(fresh)));
    std::memset(static_cast<void*>(&mine), 1, sizeof mine);
    CHECK_FALSE(same_bytes(mine, part(fresh)));
    CHECK(same_bytes(part(other), part(fresh)));
    const World later;
    CHECK(same_bytes(part(later), part(fresh)));
    // A const World gives the same words.
    CHECK(&part(std::as_const(written)) == &mine);
}

// The ambulance's words one by one: two of them are references into the shop.
template <class Ambulance>
auto words(Ambulance& a) {
    return std::tie(a.lift_step, a.spin, a.frame, a.lift, a.dist, a.cooldown, a.spin_step, a.tick, a.pickup_dist,
                    a.served_alive, a.sold, a.prev_heading, a.busy, a.w9596, a.pickup_size, a.due, a.reentry_due);
}

// The bytes `new T()` leaves as they were, on memory filled with two different values. An optimised
// build may drop the fill as dead, and the count is then 0 whatever T() does; the Debug builds count.
template <class T>
std::size_t unwritten_bytes() {
    struct Raw {
        alignas(T) unsigned char bytes[sizeof(T)];
    };
    const auto a = std::make_unique<Raw>();
    const auto b = std::make_unique<Raw>();
    std::memset(a->bytes, 0xaa, sizeof(T));
    std::memset(b->bytes, 0x55, sizeof(T));
    T* const x = new (a->bytes) T();
    T* const y = new (b->bytes) T();
    std::size_t n = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) n += a->bytes[i] == 0xaa && b->bytes[i] == 0x55;
    x->~T();
    y->~T();
    return n;
}

}  // namespace

TEST_CASE("two Worlds: the words of the modules are each World's own") {
    SUBCASE("the shop") { check_apart([](auto& w) -> auto& { return shop(w); }); }
    SUBCASE("the contact words") { check_apart([](auto& w) -> auto& { return contact_words(w); }); }
    SUBCASE("the law words") { check_apart([](auto& w) -> auto& { return law_words(w); }); }
    SUBCASE("the steer words") { check_apart([](auto& w) -> auto& { return steer_state(w); }); }
    SUBCASE("the viruses' clock") { check_apart([](auto& w) -> auto& { return virus_state(w); }); }
    SUBCASE("the defender mover's words") { check_apart([](auto& w) -> auto& { return defender_mover_state(w); }); }
}

TEST_CASE("two Worlds: the ambulance's words are each World's own, two of them its shop's") {
    World written;
    World other;
    const World fresh;
    std::apply([](auto&... word) { ((word = 7), ...); }, words(ambulance_state(written)));
    CHECK(words(ambulance_state(written)) != words(ambulance_state(fresh)));
    CHECK(words(ambulance_state(other)) == words(ambulance_state(fresh)));
    const World later;
    CHECK(words(ambulance_state(later)) == words(ambulance_state(fresh)));
    CHECK(&ambulance_state(std::as_const(written)) == &ambulance_state(written));

    CHECK(shop(written).alive == 7);
    CHECK(shop(written).sold_total == 7);
    CHECK(shop(other).alive == 1);  // DGROUP:0x9e5b's first value (purchases.h)
    CHECK(shop(other).sold_total == 0);
    CHECK(&ambulance_state(other).served_alive == &shop(other).alive);
    CHECK(&ambulance_state(other).sold == &shop(other).sold_total);
}

TEST_CASE("two Worlds: a host answers for the World it was given") {
    World a;
    World b;
    UpdateHost host;
    CHECK(host.frame_world(a.pools) == nullptr);
    host.world = &a;
    CHECK(host.frame_world(a.pools) == &a);
    CHECK(host.frame_world(b.pools) == nullptr);
    UpdateHost second;
    second.world = &b;
    CHECK(second.frame_world(b.pools) == &b);
    CHECK(host.frame_world(a.pools) == &a);
}

TEST_CASE("a World and its parts leave no byte unset on used memory") {
    CHECK(unwritten_bytes<World>() == 0);
    CHECK(unwritten_bytes<WorldParts>() == 0);
}
