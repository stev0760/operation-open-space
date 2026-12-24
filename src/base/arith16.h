// The original's 16- and 32-bit arithmetic (ADR 0013 decision 7; docs/re/world.md "Notation"),
// one definition per operation for every layer. Portable; includes the standard library only.
//
// The original computes in 16-bit registers: a product whose high word is dropped (`imul` then
// `cwd`, world.md's lo16), sums that wrap, and arithmetic shifts. These helpers do exactly that
// on any host, without signed-overflow undefined behaviour.
//
// A parameter of type std::int16_t is a word: a wider argument is taken by its low word (the
// conversion is modulo 0x10000), as a 16-bit register takes it.
//
// The names live in namespace `is`, so every module finds them unqualified.
#pragma once

#include <cstdint>

namespace is {

// ---- words and bytes ------------------------------------------------------------------------

// The two's-complement 16-bit value of the low word of v.
constexpr std::int16_t to_i16(std::uint32_t v) {
    const std::uint16_t w = static_cast<std::uint16_t>(v & 0xffffu);
    return w < 0x8000u ? static_cast<std::int16_t>(w)
                       : static_cast<std::int16_t>(static_cast<int>(w) - 0x10000);
}
// The same for a signed v: v modulo 0x10000 in -0x8000 ... 0x7fff (0x8000 gives -0x8000).
constexpr std::int16_t lo16(std::int32_t v) { return to_i16(static_cast<std::uint32_t>(v)); }
// The two's-complement 32-bit value of v (0x80000000 gives INT32_MIN).
constexpr std::int32_t to_i32(std::uint32_t v) {
    return v < 0x80000000u ? static_cast<std::int32_t>(v) : -static_cast<std::int32_t>(~v) - 1;
}
// The low byte of v, 0 ... 0xff.
constexpr std::uint8_t lo8(std::int32_t v) {
    return static_cast<std::uint8_t>(static_cast<std::uint32_t>(v) & 0xffu);
}
// A byte read as signed, -0x80 ... 0x7f (`cbw`, `movsx`).
constexpr std::int8_t s8(std::uint8_t b) {
    return static_cast<std::int8_t>(b < 0x80u ? static_cast<int>(b) : static_cast<int>(b) - 0x100);
}
// A word sign-extended to a dword (`cwd`, `cwde`): v itself.
constexpr std::int32_t sext(std::int16_t v) { return v; }

// ---- 16-bit operations ----------------------------------------------------------------------

// The low word of a 16 x 16 `imul` (world.md lo16(a*b)) [BYTES seg11:0x66e6 seg11:0x60ec].
constexpr std::int16_t mul16(std::int16_t a, std::int16_t b) {
    return to_i16(static_cast<std::uint32_t>(static_cast<std::int32_t>(a)) *
                  static_cast<std::uint32_t>(static_cast<std::int32_t>(b)));
}
// `mov al, a; imul byte b`: the low byte of a, signed, times b; the product always fits a word.
constexpr std::int16_t imul8(std::int32_t a, std::int8_t b) {
    return static_cast<std::int16_t>(static_cast<int>(s8(lo8(a))) * static_cast<int>(b));
}
// 16-bit `add` / `sub`, wrapping.
constexpr std::int16_t add16(std::int16_t a, std::int16_t b) {
    return to_i16(static_cast<std::uint32_t>(static_cast<std::int32_t>(a)) +
                  static_cast<std::uint32_t>(static_cast<std::int32_t>(b)));
}
constexpr std::int16_t sub16(std::int16_t a, std::int16_t b) {
    return to_i16(static_cast<std::uint32_t>(static_cast<std::int32_t>(a)) -
                  static_cast<std::uint32_t>(static_cast<std::int32_t>(b)));
}
// 16-bit `shl` (bits shifted out of the word are lost), n in 0..15.
constexpr std::int16_t shl16(std::int16_t a, int n) {
    return to_i16(static_cast<std::uint32_t>(static_cast<std::uint16_t>(a)) << n);
}
// Arithmetic right shifts (`sar`), rounding toward minus infinity, n in 0..31 for both.
constexpr std::int32_t sar32(std::int32_t v, int n) {
    return v >= 0 ? (v >> n) : static_cast<std::int32_t>(~(~v >> n));
}
constexpr std::int16_t sar16(std::int16_t v, int n) {
    return static_cast<std::int16_t>(sar32(v, n));
}
// The count a 386 shifts by for `cl` = v: the low five bits, 0 ... 31.
constexpr int shift_count(std::int32_t v) {
    return static_cast<int>(static_cast<std::uint32_t>(v) & 0x1fu);
}
// Signed division truncating toward zero (`idiv` on 16-bit operands, world.md "/"), the low
// word of the quotient: -0x8000 / -1 gives -0x8000. The original traps there and on d = 0;
// callers must not pass d = 0 [OPEN].
constexpr std::int16_t idiv16(std::int16_t n, std::int16_t d) {
    return to_i16(static_cast<std::uint32_t>(static_cast<std::int32_t>(n) / d));
}
// The remainder of the same division, with the dividend's sign.
constexpr std::int16_t imod16(std::int16_t n, std::int16_t d) {
    return to_i16(static_cast<std::uint32_t>(static_cast<std::int32_t>(n) % d));
}
// idiv16 and imod16 with 0 for a zero divisor, where the original faults [DESIGN ADR 0016
// decision 4].
constexpr std::int16_t div16_or_zero(std::int16_t n, std::int16_t d) {
    return d == 0 ? std::int16_t{0} : idiv16(n, d);
}
constexpr std::int16_t mod16_or_zero(std::int16_t n, std::int16_t d) {
    return d == 0 ? std::int16_t{0} : imod16(n, d);
}
// The low word of v halved toward zero: `cwd; sub ax, dx; sar ax, 1` (-3 gives -1).
constexpr std::int16_t half16(std::int32_t v) { return idiv16(lo16(v), 2); }
// The low word of v divided by 4 toward zero: `cwd; and dx, 3; add ax, dx; sar ax, 2` (-7 gives
// -1).
constexpr std::int16_t quarter16(std::int32_t v) { return idiv16(lo16(v), 4); }
// The absolute value of the low word of v; -0x8000 stays -0x8000 [BYTES seg9:0x88ba].
constexpr std::int16_t abs16(std::int32_t v) {
    const std::int16_t w = lo16(v);
    return w < 0 ? sub16(0, w) : w;
}
// The smaller and the larger of two words, compared signed.
constexpr std::int16_t min16(std::int16_t a, std::int16_t b) { return a < b ? a : b; }
constexpr std::int16_t max16(std::int16_t a, std::int16_t b) { return a > b ? a : b; }

// ---- 32-bit operations ----------------------------------------------------------------------

// The low 32 bits of the sum, the difference, the negation and the product (`add; adc`,
// `sub; sbb`, `neg; adc; neg`; the RTL's long multiply seg5:0x314 and ISPACE.DLL seg3:0xfe,
// `imul r32`) [BYTES seg5:0x314 ISPACE.DLL seg3:0xfe seg12:0x7395-0x739a].
constexpr std::int32_t add32(std::int32_t a, std::int32_t b) {
    return to_i32(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}
constexpr std::int32_t sub32(std::int32_t a, std::int32_t b) {
    return to_i32(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
}
constexpr std::int32_t neg32(std::int32_t a) { return to_i32(0u - static_cast<std::uint32_t>(a)); }
constexpr std::int32_t mul32(std::int32_t a, std::int32_t b) {
    return to_i32(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b));
}
// An unsigned dword (a clock value) plus a signed one, modulo 2^32.
constexpr std::uint32_t add32u(std::uint32_t a, std::int32_t b) {
    return a + static_cast<std::uint32_t>(b);
}
// The long shifted left (`shl ax, 1; rcl dx, 1` per bit), bits past 32 lost, n in 0..31
// [BYTES seg5:0x8c0].
constexpr std::int32_t shl32(std::int32_t a, int n) {
    return to_i32(static_cast<std::uint32_t>(a) << n);
}
// The absolute value; INT32_MIN stays INT32_MIN [BYTES seg9:0x88dc].
constexpr std::int32_t abs32(std::int32_t v) { return v < 0 ? neg32(v) : v; }
// The RTL long division seg5:0x110 and ISPACE.DLL seg3:0x130, truncating toward zero;
// INT32_MIN / -1 gives INT32_MIN. Callers must not pass d = 0 [BYTES seg5:0x110
// ISPACE.DLL seg3:0x130].
constexpr std::int32_t div32(std::int32_t n, std::int32_t d) { return d == -1 ? neg32(n) : n / d; }
// div32 with 0 for a zero divisor, where the original faults [DESIGN ADR 0016 decision 4].
constexpr std::int32_t div32_or_zero(std::int32_t n, std::int32_t d) {
    return d == 0 ? 0 : div32(n, d);
}
// v / 2 toward zero for any 32-bit v (half16 takes the low word first).
constexpr std::int32_t half32(std::int32_t v) { return v / 2; }

// seg8:0x1290(guess, n): one Newton step of the square root of n from g = max(guess, 3):
// (n / g + g) >> 1, the division toward zero, the sum wrapping, the shift arithmetic
// [BYTES seg8:0x129d-0x12c4].
constexpr std::int32_t newton_sqrt_step(std::int32_t guess, std::int32_t n) {
    const std::int32_t g = guess < 3 ? 3 : guess;
    return sar32(add32(n / g, g), 1);
}

}  // namespace is
