// The design words of the sheet build and the wing tear (src/world/design_words.h).
#include "world/design_words.h"

#include <array>

#include "base/arith16.h"

namespace is::world {

namespace {

constexpr int kDesigns = 8;  // kShipCount: one design per ship slot [DESIGN]

struct Store {
    std::array<DesignWordSet, kDesigns> words{};
    std::array<DesignBody, kDesigns> bodies{};
};

Store& store() {
    static Store s;
    return s;
}

bool ok(int n) { return n >= 0 && n < kDesigns; }

}  // namespace

const DesignWordSet& design_words(int n) {
    static const DesignWordSet none{};
    return ok(n) ? store().words[static_cast<std::size_t>(n)] : none;
}

void set_design_words(int n, const DesignWordSet& d) {
    if (ok(n)) store().words[static_cast<std::size_t>(n)] = d;
}

void reset_design_words() { store() = Store{}; }

const DesignBody& design_body(int n) {
    static const DesignBody none{};
    return ok(n) ? store().bodies[static_cast<std::size_t>(n)] : none;
}

void set_design_body(int n, std::int8_t wing_band, std::int8_t barrel_x, std::int8_t barrel_y) {
    if (ok(n)) store().bodies[static_cast<std::size_t>(n)] = DesignBody{wing_band, barrel_x, barrel_y, true};
}

std::int16_t design_half_side(std::int16_t side, int size_level) {
    // inc [bp-0x24] at Size 0 for an odd side [BYTES seg14:0xbb5-0xbc2]
    const std::int16_t s = (size_level == 0 && (side & 1) != 0) ? lo16(static_cast<long>(side) + 1) : side;
    return half16(s);  // [BYTES seg14:0xc42-0xc48]
}

std::int16_t design_band(std::int8_t body_wing_band, int size_level) {
    const std::int16_t v = static_cast<std::int16_t>(body_wing_band);    // cbw [BYTES seg14:0x2070]
    // shl ax, cl [BYTES seg14:0x207e]; the word is shifted unsigned, since C++17 leaves a left
    // shift of a negative value undefined
    const std::uint32_t u = static_cast<std::uint32_t>(static_cast<std::uint16_t>(v)) << (size_level & 0x1f);
    const std::int16_t sh = lo16(static_cast<long>(u & 0xffffu));
    return half16(static_cast<std::int16_t>(sh >> 1));                        // sar 1; cwd; sub; sar 1 [BYTES seg14:0x2080-0x208b]
}

void design_band_recompute(int n, int size_level) {
    if (!ok(n)) return;
    const DesignBody& b = store().bodies[static_cast<std::size_t>(n)];
    if (!b.known) return;
    store().words[static_cast<std::size_t>(n)].wing_band = design_band(b.wing_band, size_level);  // [BYTES seg8:0x2d6f-0x2d8d]
}

void design_barrels(DesignWordSet& d, std::int8_t barrel_x, std::int8_t barrel_y, std::int16_t side, int size_level) {
    const std::int16_t c = half16(side);  // [BYTES seg14:0x1387-0x138d]
    const std::int16_t sz = static_cast<std::int16_t>(size_level);  // DGROUP:0x9156
    d.barrel0_x = lo16(static_cast<long>(barrel_x) - c - sz);  // [BYTES seg14:0x13a2-0x13b2]
    d.barrel0_y = lo16(static_cast<long>(barrel_y) - c);       // [BYTES seg14:0x13c3-0x13ca]
    d.barrel1_x = lo16(-(static_cast<long>(d.barrel0_x) + sz));  // [BYTES seg14:0x13d2-0x13d8]
    d.barrel1_y = d.barrel0_y;                                   // [BYTES seg14:0x13e0]
}

}  // namespace is::world
