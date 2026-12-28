// The shared arithmetic (src/base/arith16.h), the index cast and the ASCII letters: each helper
// at its edges, and against the bodies it stands for, written out here as lambdas named for the
// file they come from.
#include "base/arith16.h"

#include <array>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "base/ascii.h"
#include "base/guard.h"
#include "base/index.h"
#include "base/text.h"
#include "doctest.h"

using namespace is;

namespace {

using std::int16_t;
using std::int32_t;
using std::int64_t;
using std::uint16_t;
using std::uint32_t;
using std::uint8_t;

constexpr int32_t kWordEdges[] = {0,       1,       -1,       2,       -2,      3,       -3,     5,        -5,
                                  7,       -7,      0x7ffe,   0x7fff,  -0x7fff, -0x8000, 0x8000, 0xffff,   0x10000,
                                  0x10001, -0x8001, -0x10000, INT_MAX, INT_MIN, INT_MIN + 1, 0x12345678, -0x12345678};

// Every word, and a spread of 32-bit values: the edges and steps of a prime stride.
template <class F>
void for_words(F f) {
    for (int32_t v = -0x8000; v <= 0x7fff; ++v) f(v);
}
template <class F>
void for_dwords(F f) {
    for_words(f);
    for (const int32_t v : kWordEdges) f(v);
    for (int64_t v = INT_MIN; v <= INT_MAX; v += 104729) f(static_cast<int32_t>(v));
}
// The second operands of the two-operand helpers.
constexpr int32_t kOperands[] = {1, -1, 2, -2, 3, -3, 7, 10, -10, 22, 36, 58, 100, 360, -360, 1000, 0x7fff, -0x7fff, -0x8000};

// The number of values for which two helpers disagree; one CHECK per comparison keeps the run
// short.
template <class A, class B>
int differ_words(A a, B b) {
    int n = 0;
    for_words([&](int32_t v) { n += a(v) != b(v) ? 1 : 0; });
    return n;
}
template <class A, class B>
int differ_dwords(A a, B b) {
    int n = 0;
    for_dwords([&](int32_t v) { n += a(v) != b(v) ? 1 : 0; });
    return n;
}
template <class A, class B>
int differ_pairs(A a, B b) {
    int n = 0;
    for (const int32_t d : kOperands) for_words([&](int32_t v) { n += a(v, d) != b(v, d) ? 1 : 0; });
    return n;
}
template <class A, class B>
int differ_dword_pairs(A a, B b) {
    int n = 0;
    for (const int32_t x : kWordEdges)
        for (const int32_t y : kWordEdges) n += a(x, y) != b(x, y) ? 1 : 0;
    for (const int32_t d : kOperands)
        for (int64_t v = INT_MIN; v <= INT_MAX; v += 1048573) n += a(static_cast<int32_t>(v), d) != b(static_cast<int32_t>(v), d) ? 1 : 0;
    return n;
}

const auto low_word = [](int32_t v) { return lo16(v); };

}  // namespace

TEST_CASE("base arith16: words and bytes at their edges") {
    CHECK(lo16(0) == 0);
    CHECK(lo16(1) == 1);
    CHECK(lo16(-1) == -1);
    CHECK(lo16(0x7fff) == 0x7fff);
    CHECK(lo16(-0x8000) == -0x8000);
    CHECK(lo16(0x8000) == -0x8000);
    CHECK(lo16(0xffff) == -1);
    CHECK(lo16(0x10000) == 0);
    CHECK(lo16(-0x8001) == 0x7fff);
    CHECK(lo16(INT_MAX) == -1);
    CHECK(lo16(INT_MIN) == 0);
    CHECK(to_i16(0xffff8000u) == -0x8000);
    CHECK(to_i32(0) == 0);
    CHECK(to_i32(0x7fffffffu) == INT_MAX);
    CHECK(to_i32(0x80000000u) == INT_MIN);
    CHECK(to_i32(0xffffffffu) == -1);
    CHECK(lo8(-1) == 0xff);
    CHECK(lo8(0x100) == 0);
    CHECK(lo8(0x1ff) == 0xff);
    CHECK(lo8(INT_MIN) == 0);
    CHECK(s8(0) == 0);
    CHECK(s8(0x7f) == 127);
    CHECK(s8(0x80) == -128);
    CHECK(s8(0xff) == -1);
    CHECK(sext(int16_t{-0x8000}) == -0x8000);
    CHECK(sext(int16_t{0x7fff}) == 0x7fff);
}

TEST_CASE("base arith16: 16-bit operations at their edges") {
    CHECK(add16(0x7fff, 1) == -0x8000);
    CHECK(add16(-0x8000, -1) == 0x7fff);
    CHECK(sub16(-0x8000, 1) == 0x7fff);
    CHECK(sub16(0, -0x8000) == -0x8000);
    CHECK(mul16(0x100, 0x100) == 0);
    CHECK(mul16(-0x8000, -1) == -0x8000);
    CHECK(mul16(181, 182) == -32594);
    CHECK(imul8(0xff, 2) == -2);
    CHECK(imul8(0x180, -128) == 0x4000);
    CHECK(imul8(127, -128) == -16256);
    CHECK(shl16(1, 15) == -0x8000);
    CHECK(shl16(-1, 1) == -2);
    CHECK(shl16(3, 15) == -0x8000);
    CHECK(sar16(-1, 15) == -1);
    CHECK(sar16(-3, 1) == -2);
    CHECK(sar16(-0x8000, 31) == -1);
    CHECK(sar32(INT_MIN, 31) == -1);
    CHECK(sar32(-5, 1) == -3);
    CHECK(shift_count(0) == 0);
    CHECK(shift_count(31) == 31);
    CHECK(shift_count(32) == 0);
    CHECK(shift_count(-1) == 31);
    CHECK(idiv16(-7, 2) == -3);
    CHECK(idiv16(7, -2) == -3);
    CHECK(idiv16(-0x8000, -1) == -0x8000);
    CHECK(imod16(-7, 2) == -1);
    CHECK(imod16(7, -2) == 1);
    CHECK(imod16(-0x8000, -1) == 0);
    CHECK(div16_or_zero(5, 0) == 0);
    CHECK(div16_or_zero(-0x8000, -1) == -0x8000);
    CHECK(mod16_or_zero(5, 0) == 0);
    CHECK(mod16_or_zero(-7, 5) == -2);
    CHECK(half16(-1) == 0);
    CHECK(half16(-3) == -1);
    CHECK(half16(3) == 1);
    CHECK(half16(-0x8000) == -0x4000);
    CHECK(half16(0x8000) == -0x4000);
    CHECK(half16(0x10003) == 1);
    CHECK(half16(0xffff) == 0);
    CHECK(quarter16(-3) == 0);
    CHECK(quarter16(-7) == -1);
    CHECK(quarter16(7) == 1);
    CHECK(quarter16(-0x8000) == -0x2000);
    CHECK(quarter16(0x10007) == 1);
    CHECK(abs16(-1) == 1);
    CHECK(abs16(-0x7fff) == 0x7fff);
    CHECK(abs16(-0x8000) == -0x8000);
    CHECK(abs16(0x8000) == -0x8000);
    CHECK(abs16(0xffff) == 1);
    CHECK(min16(-1, 1) == -1);
    CHECK(min16(-0x8000, 0x7fff) == -0x8000);
    CHECK(max16(-1, 1) == 1);
    CHECK(max16(-0x8000, 0x7fff) == 0x7fff);
}

TEST_CASE("base arith16: 32-bit operations at their edges") {
    CHECK(add32(INT_MAX, 1) == INT_MIN);
    CHECK(add32(INT_MIN, -1) == INT_MAX);
    CHECK(sub32(INT_MIN, 1) == INT_MAX);
    CHECK(sub32(0, INT_MIN) == INT_MIN);
    CHECK(neg32(INT_MIN) == INT_MIN);
    CHECK(neg32(5) == -5);
    CHECK(mul32(0x10000, 0x10000) == 0);
    CHECK(mul32(0x10000, 0x8000) == INT_MIN);
    CHECK(mul32(INT_MIN, -1) == INT_MIN);
    CHECK(add32u(0xffffffffu, 1) == 0u);
    CHECK(add32u(0u, -1) == 0xffffffffu);
    CHECK(shl32(1, 31) == INT_MIN);
    CHECK(shl32(-1, 1) == -2);
    CHECK(shl32(3, 31) == INT_MIN);
    CHECK(abs32(-5) == 5);
    CHECK(abs32(INT_MIN) == INT_MIN);
    CHECK(div32(-7, 2) == -3);
    CHECK(div32(7, -2) == -3);
    CHECK(div32(INT_MIN, -1) == INT_MIN);
    CHECK(div32(INT_MIN, 1) == INT_MIN);
    CHECK(div32_or_zero(7, 0) == 0);
    CHECK(div32_or_zero(INT_MIN, 0) == 0);
    CHECK(div32_or_zero(INT_MIN, -1) == INT_MIN);
    CHECK(half32(-3) == -1);
    CHECK(half32(3) == 1);
    CHECK(half32(0x10000) == 0x8000);
    CHECK(half32(INT_MIN) == INT_MIN / 2);
    CHECK(newton_sqrt_step(0, 0) == 1);
    CHECK(newton_sqrt_step(7, 25) == 5);
    CHECK(newton_sqrt_step(140, 10000) == 105);
    CHECK(newton_sqrt_step(-5, 9) == 3);
    CHECK(newton_sqrt_step(3, -9) == 0);
    CHECK(newton_sqrt_step(INT_MAX, INT_MAX) == INT_MIN / 2);  // the sum wraps
}

TEST_CASE("base arith16: lo16 equals the low-word helpers it stands for") {
    const auto ship_sheet_w16 = [](long v) { return static_cast<int16_t>(static_cast<uint16_t>(v & 0xffff)); };
    const auto palette_w16 = [](long v) -> int { return static_cast<int16_t>(static_cast<uint16_t>(v & 0xffff)); };
    const auto hud_w16 = [](int v) -> int { return static_cast<int16_t>(static_cast<uint16_t>(v)); };
    const auto messages_w16 = [](int v) { return static_cast<int16_t>(v); };
    const auto launch_ship_lo16 = [](int32_t v) {
        return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(v) & 0xffffu));
    };
    CHECK(differ_dwords(low_word, ship_sheet_w16) == 0);
    CHECK(differ_dwords(low_word, palette_w16) == 0);
    CHECK(differ_dwords(low_word, hud_w16) == 0);
    CHECK(differ_dwords(low_word, messages_w16) == 0);
    CHECK(differ_dwords(low_word, launch_ship_lo16) == 0);
    // A long wider than 32 bits: the conversion to the parameter keeps the low word.
    int n = 0;
    for (const int64_t v : {int64_t{0x123456789abc}, int64_t{-0x123456789abc}, int64_t{0x18000}, int64_t{0x100008000}})
        n += lo16(static_cast<int32_t>(v)) != static_cast<int16_t>(static_cast<uint16_t>(v & 0xffff)) ? 1 : 0;
    CHECK(n == 0);
}

TEST_CASE("base arith16: lo8, s8, abs16 and imul8 equal the bodies they stand for") {
    const auto ship_sheet_b8 = [](int v) { return static_cast<uint8_t>(v & 0xff); };
    const auto roster_lo8 = [](int v) { return static_cast<uint8_t>(static_cast<unsigned>(v) & 0xffu); };
    CHECK(differ_dwords([](int32_t v) { return lo8(v); }, ship_sheet_b8) == 0);
    CHECK(differ_dwords([](int32_t v) { return lo8(v); }, roster_lo8) == 0);
    int n = 0;
    for (int b = 0; b < 256; ++b) {
        const auto u = static_cast<uint8_t>(b);
        n += s8(u) != static_cast<std::int8_t>(u) ? 1 : 0;                         // roster.cpp s8
        n += int16_t{s8(u)} != int16_t{static_cast<std::int8_t>(u)} ? 1 : 0;       // savegame.h sx
        for (int a = -0x200; a <= 0x200; ++a) {
            const auto k = static_cast<std::int8_t>(u);
            const auto commands_imul8 = static_cast<int16_t>(static_cast<std::int8_t>(a) * k);
            n += imul8(a, k) != commands_imul8 ? 1 : 0;
        }
    }
    CHECK(n == 0);
    const auto shared = [](int32_t v) { return abs16(v); };
    const auto flight_abs16 = [](int16_t v) { return v < 0 ? sub16(0, v) : v; };
    const auto scene_abs16 = [](int32_t v) -> int { const int x = lo16(v); return lo16(x < 0 ? -x : x); };
    const auto target_abs16 = [](int v) -> int { return lo16(v) < 0 ? lo16(-lo16(v)) : lo16(v); };
    CHECK(differ_dwords(shared, [&](int32_t v) { return flight_abs16(static_cast<int16_t>(v)); }) == 0);
    CHECK(differ_dwords(shared, scene_abs16) == 0);
    CHECK(differ_dwords(shared, target_abs16) == 0);
}

TEST_CASE("base arith16: half16 and quarter16 equal the bodies they stand for") {
    const auto half = [](int32_t v) { return half16(v); };
    const auto pad_half16 = [](int32_t v) {
        const int16_t w = lo16(v);
        return static_cast<int16_t>((w - (w < 0 ? -1 : 0)) >> 1);
    };
    const auto wing_cut_half16 = [](int16_t v) { return static_cast<int16_t>((v - (v < 0 ? -1 : 0)) >> 1); };
    const auto hall_half16 = [](int v) -> int { return idiv16(lo16(v), 2); };
    const auto hud_half = [](int v) -> int { return static_cast<int16_t>(static_cast<uint16_t>(v)) / 2; };
    const auto world_half = [](int16_t v) { return idiv16(v, 2); };
    const auto geometry_half = [](int v) { return v / 2; };  // its arguments are words
    CHECK(differ_dwords(half, pad_half16) == 0);
    CHECK(differ_dwords(half, [&](int32_t v) { return wing_cut_half16(static_cast<int16_t>(v)); }) == 0);
    CHECK(differ_dwords(half, hall_half16) == 0);
    CHECK(differ_dwords(half, hud_half) == 0);
    CHECK(differ_dwords(half, [&](int32_t v) { return world_half(static_cast<int16_t>(v)); }) == 0);
    CHECK(differ_words(half, geometry_half) == 0);
    CHECK(differ_dwords([](int32_t v) { return half32(v); }, geometry_half) == 0);  // debriefing.cpp half

    const auto quarter = [](int32_t v) { return quarter16(v); };
    const auto smoke_quarter = [](int16_t v) { return idiv16(v, 4); };
    const auto flight_quarter = [](int16_t v) { return sar16(add16(v, v < 0 ? 3 : 0), 2); };
    const auto smooth_render_sdiv4 = [](int32_t v) {
        return to_i16(static_cast<uint32_t>(static_cast<int32_t>(lo16(v)) / lo16(4)));
    };
    CHECK(differ_dwords(quarter, [&](int32_t v) { return smoke_quarter(static_cast<int16_t>(v)); }) == 0);
    CHECK(differ_dwords(quarter, [&](int32_t v) { return flight_quarter(static_cast<int16_t>(v)); }) == 0);
    CHECK(differ_dwords(quarter, smooth_render_sdiv4) == 0);
}

TEST_CASE("base arith16: the word sums, products and shifts equal the wide-argument bodies") {
    const auto word = [](int32_t v) { return static_cast<int16_t>(v); };  // the parameter's conversion
    const auto wide_add = [](int32_t a, int32_t b) { return to_i16(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)); };
    const auto wide_sub = [](int32_t a, int32_t b) { return to_i16(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)); };
    const auto wide_mul = [](int32_t a, int32_t b) { return to_i16(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); };
    CHECK(differ_dword_pairs([&](int32_t a, int32_t b) { return add16(word(a), word(b)); }, wide_add) == 0);
    CHECK(differ_dword_pairs([&](int32_t a, int32_t b) { return sub16(word(a), word(b)); }, wide_sub) == 0);
    CHECK(differ_dword_pairs([&](int32_t a, int32_t b) { return mul16(word(a), word(b)); }, wide_mul) == 0);
    int n = 0;
    for (int k = 0; k < 32; ++k) {
        const auto smooth_render_sar16 = [k](int32_t v) -> int {
            const int16_t w = lo16(v);
            return w >= 0 ? (w >> k) : ~(~static_cast<int>(w) >> k);
        };
        n += differ_words([k, &word](int32_t v) -> int { return sar16(word(v), k); }, smooth_render_sar16);
        const auto engine_sar16 = [k](int32_t v) -> int { return static_cast<int16_t>(static_cast<uint16_t>(v & 0xffff)) >> (k & 0x1f); };
        n += differ_words([k, &word](int32_t v) -> int { return sar16(word(v), shift_count(k + 32)); }, engine_sar16);
    }
    CHECK(n == 0);
    CHECK(differ_dwords([](int32_t v) { return shift_count(v); }, [](int32_t v) { return v & 0x1f; }) == 0);
    CHECK(differ_dwords([](int32_t v) { return shift_count(v); }, [](int32_t v) { return (v & 0xff) & 0x1f; }) == 0);  // rescale.cpp count_of
}

TEST_CASE("base arith16: the divisions equal the bodies they stand for") {
    const auto word = [](int32_t v) { return static_cast<int16_t>(v); };
    const auto shared = [&](int32_t n, int32_t d) { return div16_or_zero(word(n), word(d)); };
    const auto pad_idiv16 = [](int32_t n, int32_t d) {
        return lo16(d) == 0 ? int16_t{0} : lo16(static_cast<int32_t>(lo16(n)) / lo16(d));
    };
    const auto smooth_render_idiv16 = [](int32_t n, int32_t d) {
        return d == 0 ? int16_t{0} : to_i16(static_cast<uint32_t>(static_cast<int32_t>(lo16(n)) / lo16(d)));
    };
    const auto scene_idiv16 = [](int32_t n, int32_t d) -> int {
        const int a = lo16(n), b = lo16(d);
        if (b == 0) return 0;
        if (a == -32768 && b == -1) return a;
        return lo16(a / b);
    };
    CHECK(differ_dword_pairs(shared, pad_idiv16) == 0);
    CHECK(differ_dword_pairs(shared, scene_idiv16) == 0);
    CHECK(differ_pairs(shared, smooth_render_idiv16) == 0);
    CHECK(differ_words([&](int32_t v) { return shared(v, 0); }, [&](int32_t v) { return smooth_render_idiv16(v, 0); }) == 0);
    CHECK(differ_pairs([&](int32_t n, int32_t d) { return mod16_or_zero(word(n), word(d)); },
                       [](int32_t n, int32_t d) {
                           return d == 0 ? int16_t{0} : to_i16(static_cast<uint32_t>(static_cast<int32_t>(lo16(n)) % lo16(d)));
                       }) == 0);

    const auto or_zero = [](int32_t n, int32_t d) { return div32_or_zero(n, d); };
    const auto line_rtl_ldiv = [](int32_t n, int32_t d) {
        if (d == 0) return 0;
        const uint32_t un = n < 0 ? 0u - static_cast<uint32_t>(n) : static_cast<uint32_t>(n);
        const uint32_t ud = d < 0 ? 0u - static_cast<uint32_t>(d) : static_cast<uint32_t>(d);
        const uint32_t q = un / ud;
        return to_i32(((n < 0) != (d < 0)) ? 0u - q : q);
    };
    const auto scene_ldiv = [](int32_t a, int32_t b) {
        if (b == 0) return 0;
        if (a == INT32_MIN && b == -1) return a;
        return a / b;
    };
    const auto bounce_ldiv32 = [](int32_t n, int32_t d) {
        const int64_t q = static_cast<int64_t>(n) / static_cast<int64_t>(d);
        const uint32_t u = static_cast<uint32_t>(static_cast<std::uint64_t>(q));
        return u < 0x80000000u ? static_cast<int32_t>(u) : -static_cast<int32_t>(~u) - 1;
    };
    const auto damage_ldiv = [](int32_t n, int32_t d) {
        return static_cast<int32_t>(static_cast<int64_t>(n) / static_cast<int64_t>(d));
    };
    CHECK(differ_dword_pairs(or_zero, line_rtl_ldiv) == 0);
    CHECK(differ_dword_pairs(or_zero, scene_ldiv) == 0);
    const auto nonzero = [](auto f) { return [f](int32_t n, int32_t d) { return d == 0 ? 0 : f(n, d); }; };
    CHECK(differ_dword_pairs(nonzero([](int32_t n, int32_t d) { return div32(n, d); }), nonzero(bounce_ldiv32)) == 0);
    CHECK(differ_dword_pairs(nonzero([](int32_t n, int32_t d) { return div32(n, d); }), nonzero(damage_ldiv)) == 0);
}

TEST_CASE("base arith16: the 32-bit sums and products equal the bodies they stand for") {
    const auto wrap32 = [](int64_t v) {  // pilot_think.cpp
        const uint32_t u = static_cast<uint32_t>(static_cast<std::uint64_t>(v));
        return u < 0x80000000u ? static_cast<int32_t>(u) : -static_cast<int32_t>(~u) - 1;
    };
    const auto lmul32 = [](int32_t a, int32_t b) {  // bounce.h
        const uint32_t p = static_cast<uint32_t>(a) * static_cast<uint32_t>(b);
        return p < 0x80000000u ? static_cast<int32_t>(p) : -static_cast<int32_t>(~p) - 1;
    };
    const auto roster_build_mul32 = [](int32_t a, int32_t b) {
        return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
    };
    const auto roster_build_add32 = [](int32_t a, int32_t b) {
        return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
    };
    const auto bounce_add32 = [&](int32_t a, int32_t b) {
        return lmul32(static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)), 1);
    };
    const auto bounce_sub32 = [&](int32_t a, int32_t b) {
        return lmul32(static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)), 1);
    };
    const auto add = [](int32_t a, int32_t b) { return add32(a, b); };
    const auto sub = [](int32_t a, int32_t b) { return sub32(a, b); };
    const auto mul = [](int32_t a, int32_t b) { return mul32(a, b); };
    CHECK(differ_dword_pairs(add, [&](int32_t a, int32_t b) { return wrap32(int64_t{a} + b); }) == 0);
    CHECK(differ_dword_pairs(add, roster_build_add32) == 0);
    CHECK(differ_dword_pairs(add, bounce_add32) == 0);
    CHECK(differ_dword_pairs(sub, [&](int32_t a, int32_t b) { return wrap32(int64_t{a} - b); }) == 0);
    CHECK(differ_dword_pairs(sub, bounce_sub32) == 0);
    CHECK(differ_dword_pairs(mul, [&](int32_t a, int32_t b) { return wrap32(int64_t{a} * b); }) == 0);
    CHECK(differ_dword_pairs(mul, lmul32) == 0);
    CHECK(differ_dword_pairs(mul, roster_build_mul32) == 0);
    const auto flight_abs32 = [](int32_t v) { return v < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(v)) : v; };
    CHECK(differ_dwords([](int32_t v) { return abs32(v); }, flight_abs32) == 0);
    CHECK(differ_dwords([](int32_t v) { return abs32(v); }, [&](int32_t v) { return v < 0 ? lmul32(v, -1) : v; }) == 0);  // bounce.cpp abs32w
    int n = 0;
    for (int k = 0; k < 32; ++k)
        n += differ_dwords([k](int32_t v) { return shl32(v, k); }, [&, k](int32_t v) {  // pilot_think.cpp shl32
            return wrap32(static_cast<int64_t>(static_cast<uint32_t>(v) << k) & 0xffffffffLL);
        });
    CHECK(n == 0);
}

TEST_CASE("base arith16: newton_sqrt_step equals the bodies it stands for") {
    // hud/info.cpp newton_root(guess, n), whose 64-bit sum no 32-bit result leaves for the
    // distances it is given.
    const auto info_newton_root = [](int32_t guess, int32_t n) {
        if (guess < 3) guess = 3;
        const int64_t s = static_cast<int64_t>(n / guess) + guess;
        return static_cast<int32_t>(s >> 1);
    };
    // world/ambulance.cpp newton_root(n, g) and world/shots.cpp newton_1290(g, n)
    const auto shots_newton_root = [](int32_t g, int32_t n) {
        if (g < 3) g = 3;
        return sar32(static_cast<int32_t>(static_cast<uint32_t>(n / g) + static_cast<uint32_t>(g)), 1);
    };
    // world/effects.cpp mass_scale(n, g), the low word
    const auto effects_mass_scale = [](int32_t n, int32_t g) {
        const int32_t m = g > 3 ? g : 3;
        return lo16(sar32(n / m + m, 1));
    };
    const auto shared = [](int32_t g, int32_t n) { return newton_sqrt_step(g, n); };
    CHECK(differ_dword_pairs(shared, shots_newton_root) == 0);
    int differ = 0;
    for (int32_t g = -10; g < 60000; g += 7)
        for (const int32_t n : {0, 1, -1, 225, 10000, 0x7fff, 0x10000, 1310720000, INT_MAX, INT_MIN}) {
            differ += shared(g, n) != info_newton_root(g, n) ? 1 : 0;
            differ += lo16(shared(g, n)) != effects_mass_scale(n, g) ? 1 : 0;
        }
    CHECK(differ == 0);
}

TEST_CASE("base: the index cast and the ASCII letters") {
    CHECK(ix(0) == 0u);
    CHECK(ix(7) == 7u);
    int n = 0;
    for (int b = 0; b < 256; ++b) {
        const char c = static_cast<char>(b);
        const auto v = static_cast<signed char>(c);
        n += is_ascii_lower(c) != (v < 0x7b && v > 0x60) ? 1 : 0;                                 // lang_format.cpp
        n += ascii_upper(c) != (c >= 'a' && c <= 'z' ? static_cast<char>(c - 0x20) : c) ? 1 : 0;  // nav/tree.cpp up
    }
    CHECK(n == 0);
}

TEST_CASE("base: the guard log") {
    using namespace is::base;
    std::vector<std::string> lines;
    const GuardTodo before = guard_sink();
    set_guard_todo([&](const std::string& what, const char* address) { lines.push_back(what + " " + address); });
    LogOnce once;
    guard_todo(once, "a", "seg1:0x1");
    guard_todo(once, "a", "seg1:0x1");
    CHECK_FALSE(once.first());
    guard_todo_site("test_base site", "seg1:0x2");
    guard_todo_site("test_base site", "seg1:0x2");
    guard_todo_site("test_base site", "seg1:0x3");
    CHECK(lines == std::vector<std::string>{"a seg1:0x1", "test_base site seg1:0x2", "test_base site seg1:0x3"});
    // Without a sink nothing is logged and the flag is kept: a later sink hears the next time,
    // once.
    const GuardTodo sink = guard_sink();
    set_guard_todo({});
    LogOnce unbound;
    guard_todo(unbound, "b", "seg1:0x1");
    guard_todo_site("test_base unbound site", "seg1:0x4");
    CHECK(lines.size() == 3u);
    set_guard_todo(sink);
    guard_todo(unbound, "b", "seg1:0x1");
    guard_todo(unbound, "b", "seg1:0x1");
    guard_todo_site("test_base unbound site", "seg1:0x4");
    guard_todo_site("test_base unbound site", "seg1:0x4");
    set_guard_todo(before);
    CHECK(lines == std::vector<std::string>{"a seg1:0x1", "test_base site seg1:0x2", "test_base site seg1:0x3", "b seg1:0x1",
                                            "test_base unbound site seg1:0x4"});
}

TEST_CASE("base: a log-once flag is true once, the one by text once for each text") {
    using namespace is::base;
    LogOnce once, other;
    CHECK(once.first());
    CHECK_FALSE(once.first());
    CHECK_FALSE(once.first());
    CHECK(other.first());
    LogOncePerText texts;
    CHECK(texts.first("a"));
    CHECK(texts.first("b"));
    CHECK_FALSE(texts.first("a"));
    CHECK(texts.first(""));
    CHECK_FALSE(texts.first(""));
}

TEST_CASE("base text: ends_with is case-sensitive and false for a longer tail") {
    CHECK(ends_with("C:\\GAMES\\A - RACE", " - RACE"));
    CHECK(ends_with("RACE", "RACE"));
    CHECK(ends_with("RACE", ""));
    CHECK_FALSE(ends_with("ACE", "RACE"));
    CHECK_FALSE(ends_with("Race", "RACE"));
    CHECK_FALSE(ends_with("RACE\\", "RACE"));
}
