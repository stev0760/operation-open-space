// The gun and its shots (shots.h). Every site cites the listing it ports.
#include "world/shots.h"

#include "base/arith16.h"
#include "world/bounce.h"
#include "world/damage.h"
#include "world/design_words.h"
#include "world/hazard_blocks.h"
#include "world/pilot.h"
#include "world/relations.h"
#include "world/ship_react.h"

namespace is::world {

namespace {

// The world size DGROUP:0x5a0 << 3 and DGROUP:0x5a2 << 3 (both 25600) [BYTES DGROUP:0x5a0].
constexpr std::int16_t kWrapX = kWorldUnits;
constexpr std::int16_t kWrapY = kWorldUnits;

// (sext32(v) + (sext32(DG5a0) << 3)) % sext32(lo16(DG5a0 << 3)) through seg5:0x8c0 and the
// signed remainder seg5:0x1aa, the low word kept [BYTES seg11:0x5338-0x5360 seg8:0x742a-0x747e].
std::int16_t wrap_mod(std::int16_t v, std::int16_t world) {
    const std::int32_t n = static_cast<std::int32_t>(v) + static_cast<std::int32_t>(world);
    return lo16(n % static_cast<std::int32_t>(world));
}

// seg8:0x29ea, the DGROUP:0x9130 = 0 path the flight view ports.
ScreenPoint to_screen(const ShotCtx& c, std::int16_t x, std::int16_t y) {
    return world_to_screen(c.x.view, x, y, c.x.g.wave_kind, c.x.g.race_over, c.x.g.inner_demon);
}

// The screen point of an object: (+0x00, +0x02) while `on_screen`, else seg8:0x29ea of its
// world position [BYTES seg11:0x4ed8-0x4f17].
ScreenPoint screen_of(const ShotCtx& c, const ObjectRecord& o) {
    if (o.on_screen != 0) return {o.scr_x, o.scr_y};
    return to_screen(c, o.x, o.y);
}

}  // namespace

// ---- the table

std::int16_t& ShotState::word(int j, int off) {
    const int i = kShotSlotWords * j + off / 2;
    if (j < 0 || off < 0 || (off & 1) != 0 || i >= static_cast<int>(words.size())) {
        scratch_ = 0;
        return scratch_;
    }
    return words[static_cast<std::size_t>(i)];
}

std::int16_t ShotState::word(int j, int off) const {
    const int i = kShotSlotWords * j + off / 2;
    if (j < 0 || off < 0 || (off & 1) != 0 || i >= static_cast<int>(words.size())) return 0;
    return words[static_cast<std::size_t>(i)];
}

std::uint32_t ShotState::dword(int j, int off) const {
    return static_cast<std::uint16_t>(word(j, off)) |
           (static_cast<std::uint32_t>(static_cast<std::uint16_t>(word(j, off + 2))) << 16);
}

void ShotState::set_dword(int j, int off, std::uint32_t v) {
    word(j, off) = to_i16(v & 0xffffu);
    word(j, off + 2) = to_i16(v >> 16);
}

std::int16_t& ShotState::muzzle_word(int n, int k, int xy) {
    if (n < 0 || n >= kShipCount || k < 0 || k >= 64) {
        scratch_ = 0;
        return scratch_;
    }
    return muzzle[static_cast<std::size_t>((64 * n + k) * 2 + xy)];
}

void place_shot_slots(ShotState& s) {
    for (int j = 0; j < kShotSlots; ++j) {
        s.word(j, shot::kAge) = -1;
        s.word(j, shot::kLife) = 50;
    }
}

ShotSlotView shot_view(const World& w, int k) {
    const ShotState& s = shot_state(w);
    ShotSlotView v;
    if (k < 0 || k >= kShotSlots) return v;
    // [BYTES seg8:0x47a7 seg8:0x47ae seg8:0x47b5 seg8:0x47bc seg8:0x47cb seg8:0x47d4]
    v.vx = s.word(k, shot::kVx);
    v.vy = s.word(k, shot::kVy);
    v.x = s.word(k, shot::kWorldX);
    v.y = s.word(k, shot::kWorldY);
    v.owner_pool = s.word(k, shot::kOwnerPool);
    v.owner_rec = s.word(k, shot::kOwnerRec);
    return v;
}

// ---- the muzzle tables

void fill_muzzles_single(ShotState& s, int n, const DesignWords& d) {
    const std::int16_t S = d.cell_side;              // [BYTES seg10:0x146f-0x1478]
    const std::int16_t r = add16(d.front_muzzle_radius, 3);    // [BYTES seg10:0x147b-0x1482]
    std::int16_t a = 0x1c2;                    // 450 [BYTES seg10:0x148a]
    for (int k = 0; k < 16; ++k) {
        // x = lo16(cos·r) / 128 + S / 2, y = S / 2 - lo16(sin·r) / 128, each / toward zero
        // [BYTES seg10:0x1491-0x14dd]
        s.mx(n, k) = add16(idiv16(mul16(cos128(a), r), 128), half16(S));
        s.my(n, k) = sub16(half16(S), idiv16(mul16(sin128(a), r), 128));
        a = sub16(a, static_cast<std::int16_t>((k + 1) % 2 + 22));  // [BYTES seg10:0x14e1-0x14f0]
    }
}

// seg10:0x1620, the rear muzzle table (core.md The muzzle tables; C033, C034): r = design word
// +0x02, a from 270, /127 and /(-127).
void fill_muzzles_rear(ShotState& s, int n, const DesignWords& d) {
    const std::int16_t S = d.cell_side;   // [BYTES seg10:0x1634]
    const std::int16_t r = d.rear_muzzle_radius;   // [BYTES seg10:0x163b]
    std::int16_t a = 0x10e;         // 270 [BYTES seg10:0x1647]
    for (int k = 0; k < 16; ++k) {
        // x = lo16(cos·r) / 127 + S / 2, y = S / 2 + lo16(sin·r) / -127 [BYTES seg10:0x164e-0x1694]
        s.mx(n, 16 + k) = add16(idiv16(mul16(cos128(a), r), 0x7f), half16(S));
        s.my(n, 16 + k) = add16(half16(S), idiv16(mul16(sin128(a), r), -0x7f));
        a = sub16(a, static_cast<std::int16_t>((k + 1) % 2 + 22));  // [BYTES seg10:0x1698-0x16a7]
    }
}

void fill_muzzles_twin(ShotState& s, int n, const DesignWords& d) {
    const std::int16_t S = d.cell_side;  // [BYTES seg10:0x1516]
    const std::int16_t ox[2] = {d.barrel0_x, d.barrel1_x}, oy[2] = {d.barrel0_y, d.barrel1_y};  // [BYTES seg10:0x1522-0x1549]
    for (int b = 0; b < 2; ++b) {
        std::int16_t a = 0;  // [BYTES seg10:0x160b-0x1610]
        for (int k = 0; k < 16; ++k) {
            const std::int16_t c = cos128(a), sn = sin128(a);
            // The /128 (toward zero) on the 16-bit difference and sum, s2-gun-verify.md 14
            // [BYTES seg10:0x156e-0x15fb]
            s.mx(n, 32 + 16 * b + k) = add16(half16(S), idiv16(sub16(mul16(ox[b], c), mul16(oy[b], sn)), 128));
            s.my(n, 32 + 16 * b + k) = add16(idiv16(add16(mul16(oy[b], c), mul16(ox[b], sn)), 128), half16(S));
            a = add16(a, static_cast<std::int16_t>((k + 1) % 2 + 22));  // [BYTES seg10:0x1553-0x1562]
        }
    }
}

DesignWords design_words_from_world(const World& w, int n) {
    const DesignWordSet& s = design_words(w, n);
    DesignWords d;
    d.front_muzzle_radius = s.front_muzzle_radius;  // DGROUP:0x96d2 + 0xad·n, seg14:0x0's s [BYTES seg14:0xc50]
    d.rear_muzzle_radius = s.rear_muzzle_radius;  // DGROUP:0x96d4 + 0xad·n [BYTES seg14:0xc54]
    d.cell_side = s.cell_side;  // DGROUP:0x96fc + 0xad·n
    d.barrel0_x = s.barrel0_x;  // DGROUP:0x973a ... 0x9740 + 0xad·n
    d.barrel0_y = s.barrel0_y;
    d.barrel1_x = s.barrel1_x;
    d.barrel1_y = s.barrel1_y;
    return d;
}

void fill_muzzles(ShotState& s, int n, const DesignWords& d) {
    fill_muzzles_single(s, n, d);
    fill_muzzles_rear(s, n, d);
    fill_muzzles_twin(s, n, d);
}

// ---- the brushes

// [BYTES seg10:0x4f52-0x5060] (Bright = 0)
const std::array<std::uint32_t, 20> kShotBrushes = {
    0x0200FFFF, 0x0200D7DC, 0x02008CC8, 0x020064AF, 0x02004187, 0x02001969, 0x02000550,
    0x02000032, 0x02000019, 0x0200000A, 0x02FFFF00, 0x02E6D700, 0x02CDAF00, 0x02A08200,
    0x02826400, 0x026E3C00, 0x025A1E00, 0x023C0000, 0x021A0000, 0x020A0000};
// [BYTES seg10:0x4e40-0x4f4f seg10:0x505b] (Bright != 0), s2-gun.md 3.2's RRGGBB as 0x02bbggrr
const std::array<std::uint32_t, 20> kShotBrushesBright = {
    0x0200FFFF, 0x0200EBEB, 0x0200D7DC, 0x0200B4D2, 0x02008CC8, 0x020078B9, 0x020064AF,
    0x02004187, 0x02004187, 0x02001969, 0x02FFFF00, 0x02F0EB00, 0x02E6D700, 0x02D7CD00,
    0x02CDAF00, 0x02C6A500, 0x02BE9B00, 0x02A08200, 0x02826400, 0x02826400};

std::int16_t shot_brush_index(std::int16_t age, std::int16_t lifetime, bool ship_shot, std::int8_t shot_row) {
    const std::int16_t b = div16_or_zero(shl16(age, 3), lifetime);  // [BYTES seg8:0x3c75-0x3c7d]
    if (ship_shot) return add16(b, mul16(10, shot_row));   // `imul byte` [BYTES seg8:0x3c91-0x3ca1]
    return add16(b, 10);                                 // DGROUP:0x3b60 + 2b [BYTES seg8:0x3caf]
}

// ---- seg8:0x764

void trail_point(ShotCtx& c, int k, int j) {
    ShotState& s = c.s;
    for (int a = 0; a < s.word(j, shot::kBarrels); ++a) {  // [BYTES seg8:0x779 seg8:0x7c2]
        const int o = 12 * a + 2 * k;
        const ScreenPoint p = to_screen(c, s.word(j, shot::kWorldX + o), s.word(j, shot::kWorldY + o));
        s.word(j, shot::kScrX + o) = p.x;  // [BYTES seg8:0x7ac]
        s.word(j, shot::kScrY + o) = p.y;  // [BYTES seg8:0x7b3]
    }
}

// ---- seg13:0x1fc2

void object_shot(ShotCtx& c, int pool, int rec) {
    World& w = c.x.w;
    WaveGlobals& g = c.x.g;
    ShotState& s = c.s;
    const std::int16_t e = obj(w, pool, rec).extent;  // [bp-0xa] [BYTES seg13:0x1fd1-0x1fe3]
    if (g.detail > 0) {  // signed `jle` [BYTES seg13:0x1fe6-0x1feb]
        bool owned = false;
        int free_count = 0;
        for (int j = 0; j < s.gun_slots; ++j) {  // [BYTES seg13:0x1ffa-0x202e]
            // The player's owner words, free slots too [BYTES seg13:0x1ffa-0x2011]
            if (s.word(j, shot::kOwnerPool) == g.ship_pool && s.word(j, shot::kOwnerRec) == g.player) owned = true;
            if (s.word(j, shot::kAge) == -1) ++free_count;  // [BYTES seg13:0x2016-0x2022]
        }
        if (!owned && free_count < 2) return;  // [BYTES seg13:0x2030-0x203a]
    }
    int j = 0;
    for (; j < s.gun_slots; ++j)
        if (s.word(j, shot::kAge) == -1) break;  // [BYTES seg13:0x2157-0x2169]
    if (j >= s.gun_slots) return;                // [BYTES seg13:0x215d]
    s.word(j, shot::kAge) = 0;                   // [BYTES seg13:0x216b-0x2175]
    s.word(j, shot::kHits) = 0;
    s.word(j, shot::kW80) = 0;
    // Trail points 0 and 1 of barrel 0, then seg8:0x764(a, j) with the slot's previous +0x78
    // [BYTES seg13:0x2046-0x206a]
    for (int a = 0; a < 2; ++a) {
        s.word(j, shot::kWorldX + 2 * a) = -100;
        s.word(j, shot::kWorldY + 2 * a) = -100;
        trail_point(c, a, j);
    }
    const ObjectRecord& O = obj(w, pool, rec);
    const int f = O.frame & 0xf;  // the table's 16 entries [DESIGN: the index guard]
    // The head: extent / 2 + ((heading << 3) + position), 16-bit, no wrap [BYTES seg13:0x206c-0x20b7]
    s.word(j, shot::kWorldX) = add16(half16(e), add16(shl16(heading_dx(f), 3), O.x));
    s.word(j, shot::kWorldY) = add16(half16(e), add16(shl16(heading_dy(f), 3), O.y));
    s.word(j, shot::kOwnerPool) = static_cast<std::int16_t>(pool);  // [BYTES seg13:0x20bb-0x20c5]
    s.word(j, shot::kOwnerRec) = static_cast<std::int16_t>(rec);
    s.word(j, shot::kBarrels) = 1;  // [BYTES seg13:0x20cc]
    s.word(j, shot::kAlive) = 1;    // [BYTES seg13:0x20d0]
    s.word(j, shot::kNoSkip) = 0;   // [BYTES seg13:0x20d4]
    s.word(j, shot::kVx) = mul16(heading_dx(f), 3);  // `imul ax, word, 3` [BYTES seg13:0x20e1-0x20e6]
    s.word(j, shot::kVy) = mul16(heading_dy(f), 3);  // [BYTES seg13:0x20f1-0x20f6]
    s.word(j, shot::kLife) = 0x14;                    // [BYTES seg13:0x20fa]
    if (g.wave_kind == 6) {                            // [BYTES seg13:0x2100-0x2115]
        s.word(j, shot::kLife) = 0x24;
        c.h.race_ricochet(j);  // seg11:0x5626(j) (M6)
    }
    // seg5:0x110(sext(+0x74) · max(W, H) as `imul cx`, 1000) [BYTES seg13:0x2116-0x213d]
    const std::int16_t big = w.W >= w.H ? w.W : w.H;  // signed `jge` [BYTES seg13:0x2124-0x212e]
    s.word(j, shot::kLife) = lo16(div32(static_cast<std::int32_t>(s.word(j, shot::kLife)) * big, 1000));
    c.x.h.sound(3, 0x1e, j, 2);  // seg10:0x754a(3, 0x1e, j, 2), ONE_SHOT [BYTES seg13:0x2141-0x214f]
}

// ---- seg11:0x4e0a

namespace {

// What the steps of fire share.
// `ships` has no first value, so that the compiler refuses a brace initialiser that forgets it.
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
struct GunFire {
    // Read once, at the routine's start.
    World& w;
    WaveGlobals& g;
    ShotState& s;
    const int ships;
    // What the slot scan finds.
    int ok = 1;            // 0: the ship's last shot is too young
    int player_owned = 0;  // a slot, free or busy, has the player's owner words
    int owned = 0;         // the ship has a shot in flight
    int free_count = 0;
};

// The aim test and the brake (s2-gun.md 1.1): false when the ship does not face its goal
// [BYTES seg11:0x4eb8-0x4fe2]
bool aim_and_brake(ShotCtx& c, const GunFire& gun, int ship, const ShipRecord& S, const ObjectRecord& O) {
    World& w = gun.w;
    const int ships = gun.ships;
    const ScreenPoint sp = screen_of(c, O);
    const ScreenPoint gp = screen_of(c, obj(w, S.goal_pool, S.goal_rec));
    // seg8:0x19b0(dy, dx) (Pascal: [bp+6] = the y difference) [BYTES seg11:0x4f8e-0x4f98]
    std::int16_t dir = direction16(sub16(gp.y, sp.y), sub16(gp.x, sp.x));
    const std::int16_t h = O.frame;  // [BYTES seg11:0x4faf]
    if (S.goal_pool == ships && ship_at(w, S.goal_rec).cloaked != 0) dir = h;  // [BYTES seg11:0x4fbf-0x4fd2]
    if (dir != h) return false;  // [BYTES seg11:0x4fd5]
    c.h.thrust_step(5, ship);  // seg11:0x5ab6(5, s) [BYTES seg11:0x4fe2]
    return true;
}

// The slot scan (s2-gun.md 1.1) [BYTES seg11:0x4ff5-0x5094]
void scan_slots(GunFire& gun, int ship) {
    World& w = gun.w;
    WaveGlobals& g = gun.g;
    ShotState& s = gun.s;
    const int ships = gun.ships;
    for (int j = 0; j < s.gun_slots; ++j) {
        if (s.word(j, shot::kAge) != -1) {
            if (s.word(j, shot::kOwnerPool) == ships && s.word(j, shot::kOwnerRec) == ship) {
                gun.owned = 1;  // [BYTES seg11:0x5020]
                const std::int16_t lim = div16_or_zero(w.W, mul16(sub16(s.gun_slots, 2), 10));  // 16-bit idiv [BYTES seg11:0x5025-0x5032]
                if (lim >= s.word(j, shot::kAge)) {  // signed `jl` [BYTES seg11:0x5034-0x5038]
                    gun.ok = 0;
                    break;  // [BYTES seg11:0x503a]
                }
            }
        } else {
            ++gun.free_count;  // [BYTES seg11:0x508b]
        }
        // Free slots too: the owner words outlive the shot [BYTES seg11:0x5056-0x506d]
        if (s.word(j, shot::kOwnerPool) == ships && s.word(j, shot::kOwnerRec) == g.player) gun.player_owned = 1;
    }
}

// The bookkeeping, before a free slot is known [BYTES seg11:0x5098-0x50fa]
void note_firing(ShotCtx& c, const GunFire& gun, int ship, ShipRecord& S, const ObjectRecord& O, std::uint32_t frame) {
    World& w = gun.w;
    WaveGlobals& g = gun.g;
    std::int16_t v = sub16(sub16(0, sub16(add16(w.complex_class, w.complex_class), 7)), w.score_level);
    if (v < 1) v = 1;
    S.gun_wait = lo8(v);
    S.last_shot_frame.set(frame);
    set_ship_d(S, pw::kGuessX, static_cast<std::uint16_t>(O.x) | (static_cast<std::uint32_t>(static_cast<std::uint16_t>(O.y)) << 16));
    S.guess_time.set(g.now);
    if (ship == g.player && computer_flies(w.play_mode)) c.h.player_sprite();  // seg7:0x1208
}

// The slot's start: the trail, the head at the ship, the owner and the barrels
// [BYTES seg11:0x5107-0x51a4]
void start_slot(ShotCtx& c, const GunFire& gun, int ship, const ShipRecord& S, const ObjectRecord& O, int j) {
    ShotState& s = gun.s;
    const int ships = gun.ships;
    // The fill: the trail -100, seg8:0x764 with the slot's previous barrel count
    // (s2-gun.md 1.2) [BYTES seg11:0x5107-0x514c]
    for (int k = 0; k < s.gun_slots; ++k) {
        for (int a = 0; a < S.barrels; ++a) {
            s.word(j, shot::kWorldX + 12 * a + 2 * k) = -100;
            s.word(j, shot::kWorldY + 12 * a + 2 * k) = -100;
            trail_point(c, k, j);
        }
    }
    // [BYTES seg11:0x514e-0x51a4]
    s.word(j, shot::kWorldX + 12) = O.x;
    s.word(j, shot::kWorldX) = O.x;
    s.word(j, shot::kWorldY + 12) = O.y;
    s.word(j, shot::kWorldY) = O.y;
    s.word(j, shot::kOwnerPool) = static_cast<std::int16_t>(ships);
    s.word(j, shot::kOwnerRec) = static_cast<std::int16_t>(ship);
    s.word(j, shot::kBarrels) = S.barrels;
    s.word(j, shot::kAlive) = s8(S.barrel0_alive);
    s.word(j, shot::kAlive + 2) = s8(S.barrel1_alive);
}

// The velocity, and the start moved by the ship's own [BYTES seg11:0x51a8-0x525b]
void set_shot_velocity(const GunFire& gun, int ship, const ObjectRecord& O, int j, int h) {
    WaveGlobals& g = gun.g;
    ShotState& s = gun.s;
    // The velocity: 3·DGROUP:0x1050[4h] + ((v / 10)·10) / DGROUP:0x9006, 16-bit [BYTES
    // seg11:0x51a8-0x51ed]
    const int ht = h & 0xf;  // the table's 16 entries [DESIGN: the index guard]
    s.word(j, shot::kVx) = add16(mul16(heading_dx(ht), 3), div16_or_zero(mul16(idiv16(O.vx, 10), 10), g.velocity_divisor));
    s.word(j, shot::kVy) = add16(mul16(heading_dy(ht), 3), div16_or_zero(mul16(idiv16(O.vy, 10), 10), g.velocity_divisor));
    s.set_dword(j, shot::kRicoAt, 0);  // [BYTES seg11:0x51f4]
    if (g.inner_demon == 0) {          // [BYTES seg11:0x51f9-0x525b]
        // The player's start goes back by the ship's velocity, any other ship's forward
        const bool back = ship == g.player;
        for (int off : {shot::kWorldX, shot::kWorldX + 12})
            s.word(j, off) = back ? sub16(s.word(j, off), O.vx) : add16(s.word(j, off), O.vx);
        for (int off : {shot::kWorldY, shot::kWorldY + 12})
            s.word(j, off) = back ? sub16(s.word(j, off), O.vy) : add16(s.word(j, off), O.vy);
    }
}

// The last word of a shot's start: the seg18 mode's call or the race's ricochet
// [BYTES seg11:0x53c2-0x53e5 seg11:0x55cb-0x55ed]
void finish_shot_start(ShotCtx& c, const GunFire& gun, int j) {
    WaveGlobals& g = gun.g;
    ShotState& s = gun.s;
    if (g.inner_demon != 0) {
        c.h.seg18_49d8(j, sub16(s.word(j, shot::kLife), s.word(j, shot::kAge)));
    } else if (g.wave_kind == 6 && g.race_over == 0) {
        c.h.race_ricochet(j);  // the only ricochet writer (M6) [BYTES seg11:0x53e1]
    }
}

// One barrel: entry 64n + h, x 8, the wrap, the sound [BYTES seg11:0x52ef-0x53bc]
void fire_one_barrel(ShotCtx& c, const GunFire& gun, int ship, int j, int n, int h) {
    WaveGlobals& g = gun.g;
    ShotState& s = gun.s;
    s.word(j, shot::kWorldX) = add16(s.word(j, shot::kWorldX), shl16(s.mx(n, h), 3));
    s.word(j, shot::kWorldY) = add16(s.word(j, shot::kWorldY), shl16(s.my(n, h), 3));
    s.word(j, shot::kWorldX) = wrap_mod(s.word(j, shot::kWorldX), kWrapX);
    s.word(j, shot::kWorldY) = wrap_mod(s.word(j, shot::kWorldY), kWrapY);
    if (ship == g.player) c.h.play(0x69);        // [BYTES seg11:0x5398]
    c.x.h.sound(3, 0x1e, j, 2);                  // [BYTES seg11:0x53a0-0x53a9]
    if (gun.owned != 0) s.word(j, shot::kAge) = 15;  // [BYTES seg11:0x53b1-0x53bc]
}

// Two barrels: the heads, their convergence and the sound [BYTES seg11:0x53e8-0x55c5]
void fire_two_barrels(ShotCtx& c, const GunFire& gun, int ship, const ShipRecord& S, int j, int n, int h) {
    WaveGlobals& g = gun.g;
    ShotState& s = gun.s;
    // Two barrels: both a = 0 and a = 1, entry 32 + 16a + h [BYTES seg11:0x53e8-0x54a4]
    for (int a = 0; a < 2; ++a) {
        const int ox = shot::kWorldX + 12 * a, oy = shot::kWorldY + 12 * a;
        s.word(j, ox) = add16(s.word(j, ox), shl16(s.mx(n, 32 + 16 * a + h), 3));
        s.word(j, oy) = add16(s.word(j, oy), shl16(s.my(n, 32 + 16 * a + h), 3));
        s.word(j, ox) = wrap_mod(s.word(j, ox), kWrapX);
        s.word(j, oy) = wrap_mod(s.word(j, oy), kWrapY);
    }
    // The convergence vector (s2-gun-verify.md 10) [BYTES seg11:0x54a8-0x5572]
    {
        const std::int32_t dx = sub16(s.word(j, shot::kWorldX + 12), s.word(j, shot::kWorldX));
        const std::int32_t dy = sub16(s.word(j, shot::kWorldY + 12), s.word(j, shot::kWorldY));
        s.word(j, shot::kConvX) = shl16(static_cast<std::int16_t>(dx), 4);
        s.word(j, shot::kConvY) = shl16(static_cast<std::int16_t>(dy), 4);
        const std::int32_t sq = static_cast<std::int32_t>(static_cast<std::uint32_t>(dy * dy) + static_cast<std::uint32_t>(dx * dx));
        const std::int32_t ab = static_cast<std::int32_t>(static_cast<std::uint32_t>(abs32(dy)) + static_cast<std::uint32_t>(abs32(dx)));
        std::int32_t L = lo16(newton_sqrt_step(ab, sq));  // AX, `cwd` [BYTES seg11:0x5529]
        if (L <= 1) L = 1;                           // [BYTES seg11:0x5530-0x553b]
        s.word(j, shot::kConvX) = lo16(div32(s.word(j, shot::kConvX), L));
        s.word(j, shot::kConvY) = lo16(div32(s.word(j, shot::kConvY), L));
        s.word(j, shot::kW6c) = 0x1c;  // dword 0x003e001c [BYTES seg11:0x5572]
        s.word(j, shot::kW6e) = 0x3e;
    }
    if (ship == g.player) c.h.play(0x69);  // [BYTES seg11:0x5583]
    // id 4 only with both barrel bytes set (s2-gun-verify.md 12, CORRECTED) [BYTES
    // seg11:0x5590-0x55b2]
    const int id = (S.barrel0_alive != 0 && S.barrel1_alive != 0) ? 4 : 3;
    c.x.h.sound(id, 0x1e, j, 2);
    if (gun.owned != 0) s.word(j, shot::kAge) = 15;  // [BYTES seg11:0x55ba-0x55c5]
}

}  // namespace

void fire(ShotCtx& c, int ship) {
    World& w = c.x.w;
    WaveGlobals& g = c.x.g;
    ShotState& s = c.s;
    const int ships = g.ship_pool;
    GunFire gun{w, g, s, ships};
    s.gun_slots = 7;  // [BYTES seg11:0x4e19]
    if (ship == g.served_ship && g.amb_state >= 3 && g.amb_state <= 6 && g.inner_demon == 0) return;  // [BYTES seg11:0x4e1f-0x4e3a]
    ShipRecord& S = ship_at(w, ship);
    if (S.gun_health == 0) return;  // the gun's health [BYTES seg11:0x4e43]
    // The intervals, unsigned 32-bit (the stage-1 repair's +0x8c, then 5 frames) [BYTES
    // seg11:0x4e51-0x4e7f]
    const std::uint32_t last = S.last_shot_frame.get();
    const std::uint32_t frame = g.game_frames;  // DGROUP:0x1e68
    if (S.gun_interval.get() != 0 && S.gun_interval.get() + last > frame) return;
    if (last + 5u > frame) return;
    const ObjectRecord& O = obj(w, ships, ship);
    // Off screen, a goal outside pools 0, 9 and the ships [BYTES seg11:0x4e93-0x4eb4]
    if (O.on_screen == 0 && S.goal_pool != 0 && S.goal_pool != 9 && S.goal_pool != ships) return;
    // The aim test: not for the player in action mode [BYTES seg11:0x4eb8-0x4fe2]
    if (!(ship == g.player && player_flies(w.play_mode)) && !aim_and_brake(c, gun, ship, S, O)) return;
    if (ship == g.player) w.player_fired_time = g.now;  // DGROUP:0x8e28, World::player_fired_time [BYTES seg11:0x4fed-0x4ff1]
    scan_slots(gun, ship);
    if (!(gun.free_count >= 2 || gun.player_owned != 0 || ship == g.player)) return;  // [BYTES seg11:0x503f-0x5053]
    if (gun.ok == 0) return;  // [BYTES seg11:0x5090]
    note_firing(c, gun, ship, S, O, frame);
    int j = 0;
    for (; j < s.gun_slots; ++j)
        if (s.word(j, shot::kAge) == -1) break;  // [BYTES seg11:0x55f2-0x5604]
    if (j == s.gun_slots) return;                // no slot, no shot [BYTES seg11:0x55f8]
    s.word(j, shot::kAge) = 0;                   // [BYTES seg11:0x5606-0x5610]
    s.word(j, shot::kHits) = 0;
    s.word(j, shot::kW80) = 0;
    start_slot(c, gun, ship, S, O, j);
    const int h = O.frame;
    set_shot_velocity(gun, ship, O, j, h);
    s.word(j, shot::kLife) = idiv16(w.W, 10);  // CX still 10 [BYTES seg11:0x525f-0x526a]
    if (ship == g.player && ship_at(w, g.player).goal_pool != 9) w.violence = add16(w.violence, 1);  // [BYTES seg11:0x5274-0x5281]
    c.h.seg13_4eec(ship, 1);  // [BYTES seg11:0x528a]
    s.word(j, shot::kNoSkip) = 0;  // [BYTES seg11:0x5297]
    for (int p = w.roles.radar_first; p <= ships; ++p)  // [BYTES seg11:0x529d-0x52df]
        for (int r = 0; r < w.pools.in_use(p) && r < w.pools.records(p); ++r)
            obj(w, p, r).near_miss[ix(j)] = 0;
    const int n = S.design_index;
    if (S.barrels == 1) {
        fire_one_barrel(c, gun, ship, j, n, h);
        finish_shot_start(c, gun, j);
        return;
    }
    fire_two_barrels(c, gun, ship, S, j, n, h);
    finish_shot_start(c, gun, j);
}

// ---- seg8:0x3aec

std::int16_t shot_update(ShotCtx& c, int i, int j) {
    World& w = c.x.w;
    WaveGlobals& g = c.x.g;
    ShotState& s = c.s;
    const int ships = g.ship_pool;
    auto age = [&]() -> std::int16_t& { return s.word(j, shot::kAge); };
    const auto life = [&]() { return s.word(j, shot::kLife); };
    const auto barrels = [&]() { return s.word(j, shot::kBarrels); };
    const auto alive = [&](int a) { return s.word(j, shot::kAlive + 2 * a) != 0; };
    const auto scr_x = [&](int a, int k) -> std::int16_t& { return s.word(j, shot::kScrX + 12 * a + 2 * k); };
    const auto scr_y = [&](int a, int k) -> std::int16_t& { return s.word(j, shot::kScrY + 12 * a + 2 * k); };
    std::int16_t e = 0;
    if (age() >= 0 && life() > age()) {  // [BYTES seg8:0x3b00-0x3b0f]
        const std::int16_t T = add16(sar16(add16(g.detail, 1), 1), 3);  // [BYTES seg8:0x3b14-0x3b1d]
        if (g.inner_demon != 0) {  // [BYTES seg8:0x3b20-0x3b36]
            e = add16(g.size, 1);
            c.h.seg18_4dc4(j);
        } else {
            e = sar16(shl16(2, g.size & 0x1f), 1);  // [BYTES seg8:0x3b38-0x3b43]
        }
        trail_point(c, 0, j);              // [BYTES seg8:0x3b4b]
        const std::int16_t r = shot_hit_test(c, j);  // [BYTES seg8:0x3b54]
        if (r != 0 && s.word(j, shot::kOwnerPool) == ships && s.word(j, shot::kOwnerRec) == g.player)
            s.word(j, shot::kHits) = add16(s.word(j, shot::kHits), 1);  // [BYTES seg8:0x3b5c-0x3b75]
        if (r == 2) {
            // The end: points T ... 0 of the live barrels blacked, 1 [BYTES seg8:0x3b7f-0x3be4]
            age() = -1;
            for (int k = T; k > -1; --k)
                for (int a = 0; a < barrels(); ++a)
                    if (alive(a)) c.h.patblt(scr_x(a, k), scr_y(a, k), e, e, kRopBlackness);
            return 1;
        }
        // The ricochet block (s2-gun-verify.md 23) [BYTES seg8:0x3bee-0x3c6a]
        if (r == 1 || s.dword(j, shot::kRicoAt) == s.substep) {
            if (s.substep != 0) {
                if (s.dword(j, shot::kRicoAt) == s.substep) {
                    c.x.h.sound(0x11, 0x1e, j, 2);
                    s.word(j, shot::kVx) = s.word(j, shot::kRicoVx);
                    s.word(j, shot::kVy) = s.word(j, shot::kRicoVy);
                    s.word(j, shot::kWorldX) = add16(s.word(j, shot::kWorldX), s.word(j, shot::kVx));
                    s.word(j, shot::kWorldY) = add16(s.word(j, shot::kWorldY), s.word(j, shot::kVy));
                }
                if (g.wave_kind == 6) c.h.race_ricochet(j);  // M6
            }
        }
        // The brush (s2-gun-verify.md 31) [BYTES seg8:0x3c75-0x3cb3]
        const bool ship_shot = s.word(j, shot::kOwnerPool) == ships;
        const std::int8_t row = ship_shot ? s8(ship_at(w, s.word(j, shot::kOwnerRec)).shot_row) : std::int8_t{0};
        c.h.select_brush(shot_brush_index(age(), life(), ship_shot, row));
        // The heads, moved by the owner's velocity·i / -50, drawn inside the play area
        // (s2-gun-verify.md 25) [BYTES seg8:0x3cb8-0x3d8d]
        const ObjectRecord& own = obj(w, s.word(j, shot::kOwnerPool), s.word(j, shot::kOwnerRec));
        const std::int16_t ovx = own.vx, ovy = own.vy;
        for (int a = 0; a < barrels(); ++a) {
            if (!alive(a)) continue;
            scr_x(a, 0) = add16(scr_x(a, 0), idiv16(mul16(ovx, static_cast<std::int16_t>(i)), -50));
            scr_y(a, 0) = add16(scr_y(a, 0), idiv16(mul16(ovy, static_cast<std::int16_t>(i)), -50));
            const bool inside = scr_x(a, 0) > 0 && scr_x(a, 0) < w.W && scr_y(a, 0) > 0 && scr_y(a, 0) < w.H;
            if (inside || g.inner_demon != 0) c.h.patblt(scr_x(a, 0), scr_y(a, 0), e, e, kRopPatCopy);
        }
        // The tail point T blacked while word +0x06 != -100 [BYTES seg8:0x3d90-0x3de8]
        if (s.word(j, shot::kScrX + 2 * 3) != -100)
            for (int a = 0; a < barrels(); ++a)
                if (alive(a)) c.h.patblt(scr_x(a, T), scr_y(a, T), e, e, kRopBlackness);
        age() = add16(age(), 1);  // [BYTES seg8:0x3def]
        // The shift, every barrel [BYTES seg8:0x3df3-0x3e3a]
        for (int k = T; k > 0; --k)
            for (int a = 0; a < barrels(); ++a) {
                scr_x(a, k) = scr_x(a, k - 1);
                scr_y(a, k) = scr_y(a, k - 1);
            }
        // The move and the wrap, live barrels [BYTES seg8:0x3e3c-0x3ee9]
        for (int a = 0; a < barrels(); ++a) {
            if (!alive(a)) continue;
            std::int16_t& wx = s.word(j, shot::kWorldX + 12 * a);
            wx = add16(wx, s.word(j, shot::kVx));
            if (g.inner_demon == 0) {
                if (wx > kWrapX) wx = 0;
                if (wx < 0) wx = kWrapX;
            }
            std::int16_t& wy = s.word(j, shot::kWorldY + 12 * a);
            wy = add16(wy, s.word(j, shot::kVy));
            if (g.inner_demon == 0) {
                if (wy > kWrapY) wy = 0;
                if (wy < 0) wy = kWrapY;
            }
        }
        // The convergence: (age & 0xf) = 0xf and exactly two barrels, no alive test, no wrap
        // (s2-gun-verify.md 28) [BYTES seg8:0x3eec-0x3f2c]
        if ((age() & 0xf) == 0xf && barrels() == 2) {
            const std::int16_t cx = sar16(s.word(j, shot::kConvX), 2), cy = sar16(s.word(j, shot::kConvY), 2);
            s.word(j, shot::kWorldX) = add16(s.word(j, shot::kWorldX), cx);
            s.word(j, shot::kWorldX + 12) = sub16(s.word(j, shot::kWorldX + 12), cx);
            s.word(j, shot::kWorldY) = add16(s.word(j, shot::kWorldY), cy);
            s.word(j, shot::kWorldY + 12) = sub16(s.word(j, shot::kWorldY + 12), cy);
        }
    }
    // The expiry: points 5 ... 0 of every barrel blacked [BYTES seg8:0x3f30-0x3f96]. A free slot
    // reaches here with e unset in the original ([bp-0xc]); its age -1 < lifetime skips the
    // erase unless the lifetime is <= -1 [OPEN].
    if (!(life() > age())) {
        age() = -1;
        for (int k = 5; k > -1; --k)
            for (int a = 0; a < barrels(); ++a) c.h.patblt(scr_x(a, k), scr_y(a, k), e, e, kRopBlackness);
    }
    return (age() == -1 && s.last_update_result == 0) ? std::int16_t{0} : std::int16_t{1};  // [BYTES seg8:0x3f98-0x3fae]
}

// ---- seg7:0x938-0x970

void run_shots(ShotCtx& c) {
    ShotState& s = c.s;
    s.last_update_result = 0;  // [BYTES seg7:0x938-0x93a]
    for (int i = 0; i < 5; ++i) {
        for (int j = 0; add16(s.defender_slots, s.gun_slots) > j; ++j) s.last_update_result = shot_update(c, i, j);  // [BYTES seg7:0x942-0x95d]
        ++s.substep;  // [BYTES seg7:0x965]
    }
}

// ---- seg8:0x3688

std::int16_t shot_hit_test(ShotCtx& c, int j) {
    World& w = c.x.w;
    WaveGlobals& g = c.x.g;
    ShotState& s = c.s;
    const int nb = s.word(j, shot::kBarrels);
    // The screen heads [BYTES seg8:0x3697-0x36e6]
    for (int a = 0; a < nb; ++a) {
        const std::int16_t x = s.word(j, shot::kWorldX + 12 * a), y = s.word(j, shot::kWorldY + 12 * a);
        if (2 * a + 1 >= static_cast<int>(s.heads.size())) continue;  // [DESIGN: past DGROUP:0x516e]
        const ScreenPoint p = to_screen(c, x, y);
        s.heads[static_cast<std::size_t>(2 * a)] = p.x;
        s.heads[static_cast<std::size_t>(2 * a + 1)] = p.y;
    }
    // The word the head loop's last seg8:0x29ea left at T - 44: every seg8:0x6f3c below reads it
    // as [bp-0x1e]. With no barrel the loop calls nothing and the word stays [OPEN: the stack's
    // earlier contents] [BYTES seg8:0x369e-0x36e6].
    if (nb > 0) s.stack_1e = seam_word(c.x.view, s.word(j, shot::kWorldY + 12 * (nb - 1)), g.wave_kind, g.race_over, g.inner_demon);
    // The visibility list [BYTES seg8:0x36fd-0x3730]
    if (const VisibilityGlobals* v = c.x.vis) {
        for (int k = 0; k < v->count && k < kVisibleMax; ++k) {
            const int p = static_cast<std::int8_t>(v->pool[static_cast<std::size_t>(k)]);
            if (p == g.pool5) continue;
            const int rr = static_cast<std::int8_t>(v->rec[static_cast<std::size_t>(k)]);
            const std::int16_t r = shot_hit_object(c, p, rr, j);
            if (r == 2) return 2;
            if (r == 1) return 1;
        }
    }
    // The owner's goal off screen, for every pool-14 owner (the literal 0xe) [BYTES
    // seg8:0x3733-0x3789]
    if (s.word(j, shot::kOwnerPool) == 0xe) {
        const ShipRecord& S = ship_at(w, s.word(j, shot::kOwnerRec));
        const int gp = S.goal_pool, gr = S.goal_rec;
        if (obj(w, gp, gr).on_screen == 0) {
            const std::int16_t r = shot_hit_object(c, gp, gr, j);
            if (r == 2 || r == 1) return r;
        }
    }
    // The world heads and the gates' beam rectangles (not the posts) [BYTES seg8:0x378c-0x3827]
    for (int a = 0; a < nb; ++a) {
        if (2 * a + 1 >= static_cast<int>(s.heads.size())) continue;
        s.heads[static_cast<std::size_t>(2 * a)] = s.word(j, shot::kWorldX + 12 * a);
        s.heads[static_cast<std::size_t>(2 * a + 1)] = s.word(j, shot::kWorldY + 12 * a);
    }
    for (int gi = 0; gi < w.gates && gi < kMaxGates; ++gi) {
        const Rect16& b = w.gate[static_cast<std::size_t>(gi)].beam;
        const Rect16 R = rect16(b.l, sub16(b.t, 5), b.r, add16(b.b, 5));  // SetRect [BYTES seg8:0x37d7-0x37f3]
        if (pt_in_rect(R, s.heads[0], s.heads[1]) || pt_in_rect(R, s.heads[2], s.heads[3])) return 2;
    }
    // The seg18 mode's tail seg8:0x3833-0x3adf (M6) [OPEN]
    return 0;  // [BYTES seg8:0x382a-0x3831]
}

std::int16_t seam_word(const ViewState& v, std::int16_t y, std::int16_t wave_kind, std::uint8_t race_over,
                       std::int16_t inner_demon) {
    // seg8:0x2b51: lo16(|DGROUP:0x88cc|) (claim 39) [OPEN M6]; the port holds 1
    // [DESIGN ADR 0016 decision 5, Alternatives: the held 1].
    if (inner_demon != 0) return 1;
    // shl ax, cl with cl = byte DGROUP:0x9150 - 1, then cwd [BYTES seg8:0x2abf-0x2acb], of the view's height
    // as world_to_screen takes it (view.h view_span)
    const std::int16_t half_h = shl16(view_span(v.play_h, v.shift), (v.shift - 1) & 31);
    // sext32(y) - sext32(that) - dword DGROUP:0x2410, 32-bit [BYTES seg8:0x2a02-0x2a0b seg8:0x2acb-0x2ad9]
    const std::int32_t off = static_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(y)) -
                                                       static_cast<std::uint32_t>(static_cast<std::int32_t>(half_h)) -
                                                       static_cast<std::uint32_t>(v.y0l));
    // seg9:0x88dc(cx:bx) > sext32(lo16(DGROUP:0x5a2 << 2)), not in a kind-6 wave before
    // DGROUP:0x9eb5 = 1 [BYTES seg8:0x2ae9-0x2b0c]
    const bool wrap = abs32(off) > static_cast<std::int32_t>(shl16(kWorldCells, 2)) && !(wave_kind == 6 && race_over != 1);
    if (wrap) return 0x2b4f;  // the return IP of the far call at seg8:0x2b4a [BYTES seg8:0x2b4a seg8:0x2b4f]
    return lo16(off);         // CX pushed at seg8:0x2ade [BYTES seg8:0x2ade]
}

// ---- seg8:0x6f3c

std::int16_t shot_power(ShotCtx& c, int j) {
    World& w = c.x.w;
    WaveGlobals& g = c.x.g;
    ShotState& s = c.s;
    const int ships = g.ship_pool;
    const int op = s.word(j, shot::kOwnerPool), orr = s.word(j, shot::kOwnerRec);
    const std::int16_t a = s.word(j, shot::kAge);
    std::int16_t p = sub16(14, div16_or_zero(mul16(a, 14), s.word(j, shot::kLife)));  // [BYTES seg8:0x715d-0x7171]
    if (a < 20) p = 23;                                                     // [BYTES seg8:0x7174-0x717b]
    if (op == ships && orr == g.player) {
        p = half16(mul16(p, 3));  // [BYTES seg8:0x7180-0x719b seg8:0x71c9-0x71ce]
    } else if (op == ships) {
        const ShipRecord& S = ship_at(w, orr);
        const DamageDesign D = c.x.h.design(w, S.design_index);
        if (D.team == 7 && ship_sb(S, pw::kClass) == 0) p = half16(mul16(p, 5));  // [BYTES seg8:0x719d-0x71ce]
    }
    if (op == ships)  // the design mass DGROUP:0x9704 [BYTES seg8:0x71d1-0x71f8]
        // `ships` is the ships' pool and `orr` the record: the order design_mass declares.
        // NOLINTNEXTLINE(readability-suspicious-call-argument)
        p = idiv16(mul16(c.h.design_mass(w, ships, orr), p), 250);
    if (g.demons_gate != 0 && orr != g.player) p = mul16(p, 3);  // the record only (claim 39) [BYTES seg8:0x71fb-0x7210]
    if (op == ships) {
        const ShipRecord& S = ship_at(w, orr);
        if (S.roster_index != -1)  // [BYTES seg8:0x7213-0x724b]
            p = idiv16(mul16(mul16(add16(c.h.guns_powerup(w, S.roster_index), 5), p), 20), 100);
    }
    return p;
}

namespace {

// What the steps of shot_hit_object share.
// `ships` has no first value, so that the compiler refuses a brace initialiser that forgets it.
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
struct ShotImpact {
    // Read once, at the routine's start.
    World& w;
    WaveGlobals& g;
    CollideGlobals& cg;
    CollideHost& ch;
    ShotState& s;
    const int ships;
    // The hit.
    int op = 0, orr = 0;      // the shot's owner, pool and record
    std::int16_t p = 0;       // the shot's power
    std::int16_t res_od = 0;  // on_damage's result, not 0 when the object is destroyed
    int flag = 0;             // 1: the kill carried out an order
};

// The objects a shot does not test: out of play, still skipped after a near miss, vanished
// [BYTES seg8:0x6f59-0x6fc9]
bool passes_untested(const ShotImpact& hit, int pool, int rec, int j) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    ShotState& s = hit.s;
    const int ships = hit.ships;
    ObjectRecord& O = obj(w, pool, rec);
    if (O.state != 0) return true;  // [BYTES seg8:0x6f59]
    // The near-miss skip byte (claim 36) [BYTES seg8:0x6f7d-0x6fa0]
    std::uint8_t& skip = O.near_miss[ix(j)];
    if (static_cast<std::int8_t>(skip) > 1 && s.word(j, shot::kNoSkip) == 0 && g.inner_demon == 0) {
        skip = static_cast<std::uint8_t>(skip - 1);
        return true;
    }
    // [BYTES seg8:0x6fb0-0x6fc9]
    if (O.vanish_state != 0 && !(pool == ships && ship_at(w, rec).w2e == 2)) return true;
    return false;
}

// The near miss (claim 38): how many tests the slot may skip this object for
// [BYTES seg8:0x7026-0x714f]
void note_near_miss(const ShotImpact& hit, ObjectRecord& O, int j, std::int16_t dx, std::int16_t dy) {
    WaveGlobals& g = hit.g;
    ShotState& s = hit.s;
    const int sz = g.size & 0x1f;
    const std::int16_t m = shl16(-25, sz), M = shl16(40, sz);
    std::uint8_t& skip = O.near_miss[ix(j)];
    if (m <= dx && M >= dx && m <= dy && M >= dy) {
        skip = 0;  // [BYTES seg8:0x714a]
        return;
    }
    const std::int16_t hs = half16(O.size);
    std::int16_t sd = sub16(magnitude(add16(hs, dx), add16(hs, dy)), 5);  // seg8:0x35d0 [BYTES seg8:0x704b-0x707d]
    if (sd == 0) sd = 1;
    const std::int16_t v = add16(mul16(sub16(idiv16(O.vx, 5), s.word(j, shot::kVx)), dx),
                                 mul16(sub16(idiv16(O.vy, 5), s.word(j, shot::kVy)), dy));
    const std::int16_t q = div16_or_zero(v, shl16(sd, 3));  // [BYTES seg8:0x70c3-0x70ca]
    if (q > 0) {
        const std::int32_t d2 = static_cast<std::int32_t>(add16(g.detail, 2));
        skip = static_cast<std::uint8_t>(div32(div32(sd, q), d2 == 0 ? 1 : d2) & 0xff);  // [BYTES seg8:0x70dd-0x70fc]
    } else {
        const std::int16_t dd = mul16(add16(g.detail, 4), 10);
        const std::uint8_t al = static_cast<std::uint8_t>(div16_or_zero(sd, dd) & 0xff);
        skip = static_cast<std::uint8_t>(al - static_cast<std::uint8_t>(g.detail & 0xff) + 10);  // [BYTES seg8:0x7108-0x711c]
    }
}

// The two parties and the bounce of barrel a's shot off the object; false when they separate
// [BYTES seg8:0x724e-0x7504]
bool bounce_shot(ShotCtx& c, const ShotImpact& hit, ObjectRecord& O, int pool, int rec, int j, int a) {
    WaveGlobals& g = hit.g;
    CollideGlobals& cg = hit.cg;
    CollideHost& ch = hit.ch;
    ShotState& s = hit.s;
    const int ships = hit.ships;
    cg.a_pool = static_cast<std::int16_t>(pool);  // [BYTES seg8:0x724e-0x726d]
    cg.a_rec = static_cast<std::int16_t>(rec);
    c.x.collider_pool = 0x1e;
    cg.b_pool = 0x1e;
    c.x.collider_rec = static_cast<std::int16_t>(j);
    cg.b_rec = static_cast<std::int16_t>(j);
    if (hit.op == ships && hit.orr == g.player && pool != ships) ch.push_hit(pool, rec);  // [BYTES seg8:0x7271-0x7290]
    std::int16_t bvx = mul16(s.word(j, shot::kVx), 5), bvy = mul16(s.word(j, shot::kVy), 5);  // [BYTES seg8:0x7296-0x72a8]
    std::int16_t& hx = s.word(j, shot::kWorldX + 12 * a);
    std::int16_t& hy = s.word(j, shot::kWorldY + 12 * a);
    if (s.stack_1e != 0) {  // the seam fix (claim 43), seam_word's value [BYTES seg8:0x72ab-0x7393]
        if (hx < 1000 && O.x > 5000)
            hx = add16(hx, kWrapX);
        else if (hx > 5000 && O.x < 1000)
            hx = sub16(hx, kWrapX);
        if (hy < 1000 && O.y > 5000)
            hy = add16(hy, kWrapY);
        else if (hy > 5000 && O.y < 1000)
            hy = sub16(hy, kWrapY);
    }
    const std::int16_t tvx0 = O.vx, tvy0 = O.vy;
    // ISPACE.DLL ordinal 29 through seg10:0x7dd4: the shot is party B (5·v, its head,
    // extent 30, mass p), the target party A (extent + 8, mass +0x44) (claim 41)
    // [BYTES seg8:0x73b3-0x7422]
    const int res = bounce(&cg.dA, &cg.dB, O.mass, hit.p, add16(O.extent, 8), 30, &O.y, &O.x, &hy, &hx,
                           &O.vy, &O.vx, &bvy, &bvx);
    if (s.stack_1e != 0) {  // [BYTES seg8:0x742a-0x747e]
        hx = wrap_mod(hx, kWrapX);
        hy = wrap_mod(hy, kWrapY);
    }
    if (res == 0) return false;  // [BYTES seg8:0x7480-0x7486]
    if (O.fixed != 0) {  // `fixed` [BYTES seg8:0x7499-0x74b0]
        O.vy = 0;
        O.vx = O.vy;
    } else {  // [BYTES seg8:0x74b6-0x74e8]
        O.vx = half16(add16(O.vx, tvx0));
        O.vy = half16(add16(O.vy, tvy0));
    }
    s.word(j, shot::kVx) = idiv16(bvx, 5);  // [BYTES seg8:0x74ec-0x7504]
    s.word(j, shot::kVy) = idiv16(bvy, 5);
    return true;
}

// The sound (claim 47) [BYTES seg8:0x74ef-0x7546]
void play_hit_sound(const ShotImpact& hit, int pool, int rec, int j) {
    World& w = hit.w;
    CollideHost& ch = hit.ch;
    bool fuel = pool == 4;
    if (pool == 8 && rec >= 0 && rec < kPool8Max) {
        const HazardEntryView e8(w.pool8[static_cast<std::size_t>(rec)]);
        // The kind first, then the class row's weapon byte DGROUP:0x4d93 + 0x14·class, 5
        // (CL from the divisor) or 4 [BYTES seg8:0x7514-0x752f].
        if (e8.kind() == kHazardKindGun) {
            const int weapon = hazard_class_row(w.classes, e8.class_id()).weapon;
            if (weapon == kWeaponFireballs || weapon == kWeaponSnowballs) fuel = true;
        }
    }
    if (fuel)
        ch.sound(0x1e, pool, rec, 1);
    else
        ch.sound(0x11, 0x1e, j, 2);
}

// 1. A computer owner's goal (s2-gun.md 4.7), and the ships that hunt the same object
// [BYTES seg8:0x7559-0x75d7]
void stir_hunters(ShotCtx& c, const ShotImpact& hit, int pool, int rec) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    ShipRecord& S = ship_at(w, hit.orr);
    if (S.goal_act == 1 && S.goal_pool == pool && S.goal_rec == rec) S.goal_since.set(g.now);
    for (int i = 0; i <= w.last_ship && i < kShipCount; ++i) {
        if (i == hit.orr) continue;
        const ShipRecord& I = ship_at(w, i);
        if (I.alive != 0 && I.goal_pool == pool && I.goal_rec == rec && I.goal_act == 1)
            attitude_change(w, attitude_out(c.x), i, hit.orr, 5, 10, 0, -1);  // seg13:0x2714 (relations.h)
    }
}

// 3. The player's target and DGROUP:0x9432 (claim 48) [BYTES seg8:0x7603-0x768b]
void mark_player_target(const ShotImpact& hit, const ObjectRecord& O, int pool, int rec) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& cg = hit.cg;
    const int ships = hit.ships;
    cg.hit_rec = static_cast<std::int16_t>(rec);
    cg.hit_time = g.now;
    cg.hit_pool = static_cast<std::int16_t>(pool);
    if (pool == ships || pool == g.rock_pool || pool == 8 || (pool == 0 && O.capturable == 1))
        w.violence = add16(w.violence, idiv16(cg.dA, 3));
    if (pool == ships && ship_at(w, rec).goal_act == 4 && ship_at(w, rec).goal_rec == g.player)
        w.violence = add16(w.violence, half16(cg.dA));
}

// 8. The goals and the escort messages of a destroyed object [BYTES seg8:0x7715-0x792d]
void settle_goals(ShotCtx& c, ShotImpact& hit, int pool, int rec) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideHost& ch = hit.ch;
    const int ships = hit.ships;
    ShipRecord& S = ship_at(w, hit.orr);
    if (pool == 0 && obj(w, 0, rec).capturable == 1 && S.goal_pool == 0 && S.goal_rec == rec && S.goal_act == 1) ch.crime_report(hit.orr, 1);
    if (pool == 8 && rec >= 0 && rec < kPool8Max && w.pool8[static_cast<std::size_t>(rec)].at(HazardEntryLayout::kWeapon) == 0x10 &&
        S.goal_pool == 8 && S.goal_rec == rec && S.goal_act == 1)
        ch.crime_report(hit.orr, 6);
    bool second = true;  // seg8:0x785a
    if (S.order >= 2 && S.order <= 4) {
        if (S.order_by != hit.orr && S.order_pool == pool) {
            second = false;
            bool said = false;
            if (pool == 9) {
                ch.message(hit.orr, ships, S.order_by, 0x75);
                attitude_change(w, attitude_out(c.x), S.order_by, hit.orr, 15, 0x2d, 0, 6);  // seg13:0x2714
                said = true;
            } else if (S.order_rec == rec) {
                ch.message(hit.orr, ships, S.order_by, 0x76);
                attitude_change(w, attitude_out(c.x), S.order_by, hit.orr, 0x28, 0x5a, 0, 6);
                said = true;
            }
            if (said) {  // [BYTES seg8:0x77ff-0x7820]
                if (player_flies(w.play_mode) || !(hit.orr == g.player || g.player_game != 0)) S.order = 0;
                hit.flag = 1;
            }
        }
    }
    if (second) {
        if ((S.order == 1 || S.order == 5) && pool == ships) {  // [BYTES seg8:0x785a-0x78c5]
            const ShipRecord& T = ship_at(w, rec);
            if (T.goal_pool == ships && S.order_by == T.goal_rec && T.goal_act == 1) {
                ch.message(hit.orr, ships, S.order_by, 0x77);
                attitude_change(w, attitude_out(c.x), S.order_by, hit.orr, 0x3c, 0x78, 0, 8);
                hit.flag = 1;
            }
        } else {  // [BYTES seg8:0x78c8-0x792d]
            for (int i = 0; i <= w.last_ship && i < kShipCount; ++i) {
                if (i == hit.orr) continue;
                const ShipRecord& I = ship_at(w, i);
                if (I.alive != 0 && I.goal_pool == pool && I.goal_rec == rec && I.goal_act == 1) {
                    attitude_change(w, attitude_out(c.x), i, hit.orr, 0x19, 0x28, 0, 6);
                    ch.message(hit.orr, ships, i, 0x77);
                }
            }
        }
    }
}

// 9 to 14. The bookkeeping of the hit: the icon, the race marker, the ship killed, the score and the
// virus [BYTES seg8:0x792f-0x7a87]
void book_hit(ShotCtx& c, const ShotImpact& hit, int pool, int rec) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& cg = hit.cg;
    CollideHost& ch = hit.ch;
    const int ships = hit.ships;
    // 9. A nasty icon: message 0x5e and 3000 on the score, not the rating (claim 51)
    // [BYTES seg8:0x792f-0x7977]
    if (hit.res_od != 0 && pool == 0 && hit.op == ships && hit.orr == g.player && obj(w, 0, rec).capturable == 2) {
        ch.message(hit.orr, 7, 0, 0x5e);
        w.score = add32u(w.score, 3000);
    }
    // 10. The race marker (M6) [BYTES seg8:0x797c-0x79e2]
    if (hit.res_od != 0 && pool == 8 && g.wave_kind == 6) {
        const std::size_t k = static_cast<std::size_t>(w.course) % w.race_block_count.size();
        if (add16(w.race_block_count[k], add16(w.gates, w.gates)) <= rec) ch.race_marker(rec);
    }
    // 11. [BYTES seg8:0x79e7-0x7a19]
    if (hit.res_od != 0 && pool == ships) {
        ship_killed(c.x, rec, hit.op, hit.orr, hit.flag);  // seg4:0x7636 (ship_react.h)
        if (hit.op == ships && hit.orr == g.player) w.violence = add16(w.violence, 200);
    }
    // 12. (claim 52) [BYTES seg8:0x7a1f-0x7a3c]
    if (hit.res_od != 0) ship_at(w, g.player).refresh_at.set(g.now - 1u);
    // 13. The kill scorer, destroyed or not (claim 53) [BYTES seg8:0x7a40-0x7a5e]
    if (hit.op == ships && hit.orr == g.player) kill_score(c.x, pool, rec, cg.dA, hit.res_od);
    // 14. A virus: message 0x5b (its %R draw is the message display's) [BYTES seg8:0x7a64-0x7a87]
    if (hit.res_od != 0 && pool == 9 && hit.op == ships && hit.flag == 0) ch.message(hit.orr, 7, 0, 0x5b);
}

// 15. The tumble and the lock-out; pool 8's lock-out (claim 54) [BYTES seg8:0x7a8f-0x7b1c]
void lock_out_target(const ShotImpact& hit, int pool, int rec) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& cg = hit.cg;
    const int ships = hit.ships;
    if (pool == ships && ship_at(w, rec).alive != 0) {
        ShipRecord& T = ship_at(w, rec);
        if (g.demons_gate != 0 && rec != g.player) cg.dA = idiv16(cg.dA, 2);
        T.tumbling = 1;
        ObjectRecord& TO = obj(w, ships, rec);
        if (TO.angle == 0) TO.angle = 1;
        T.lockout.set(add32u(g.now, mul16(cg.dA, 12)));
    } else if (pool == 8 && rec >= 0 && rec < kPool8Max) {
        // The hold dword entry +0x04 (hazard_blocks.h HazardEntry::hold_until).
        HazardEntry(w.pool8[static_cast<std::size_t>(rec)]).set_hold_until(add32u(g.now, mul16(cg.dA, 120)));
    }
}

}  // namespace

std::int16_t shot_hit_object(ShotCtx& c, int pool, int rec, int j) {
    World& w = c.x.w;
    WaveGlobals& g = c.x.g;
    CollideGlobals& cg = c.x.c;
    CollideHost& ch = c.x.h;
    ShotState& s = c.s;
    const int ships = g.ship_pool;
    ShotImpact hit{w, g, cg, ch, s, ships};
    if (passes_untested(hit, pool, rec, j)) return 0;
    hit.op = s.word(j, shot::kOwnerPool);
    hit.orr = s.word(j, shot::kOwnerRec);
    if (hit.op == pool && hit.orr == rec && s.word(j, shot::kAge) < 0x18) return 0;  // [BYTES seg8:0x6fde-0x6fef]
    const ScreenPoint t = to_screen(c, obj(w, pool, rec).x, obj(w, pool, rec).y);  // [BYTES seg8:0x700c]
    for (int a = 0; a < s.word(j, shot::kBarrels); ++a) {  // [BYTES seg8:0x7b30-0x7b51]
        if (s.word(j, shot::kAlive + 2 * a) == 0) continue;
        if (2 * a + 1 >= static_cast<int>(s.heads.size())) continue;  // [DESIGN: past DGROUP:0x516e]
        const std::int16_t dx = sub16(s.heads[static_cast<std::size_t>(2 * a)], t.x);      // [BYTES seg8:0x7b58]
        const std::int16_t dy = sub16(s.heads[static_cast<std::size_t>(2 * a + 1)], t.y);  // [BYTES seg8:0x7b62]
        ObjectRecord& O = obj(w, pool, rec);
        if (!(O.size > dx && dx > -1 && O.size > dy && dy > -1)) {  // [BYTES seg8:0x7b7a-0x7b8e]
            note_near_miss(hit, O, j, dx, dy);
            continue;
        }
        // HIT(a) (s2-gun.md 4.3)
        hit.p = shot_power(c, j);
        if (!bounce_shot(c, hit, O, pool, rec, j, a)) continue;
        play_hit_sound(hit, pool, rec, j);
        if (hit.op == ships) stir_hunters(c, hit, pool, rec);
        // 2. [BYTES seg8:0x75d9-0x75f0]
        if (hit.op == ships && pool == ships) fight_record(w, contact_words(w), hit.orr, rec, cg.dA);  // seg4:0x7d36 (relations.h)
        if (hit.op == ships && hit.orr == g.player && !(pool == ships && rec == g.player)) mark_player_target(hit, O, pool, rec);
        // 4. on_damage, attacker pool 30 [BYTES seg8:0x768f-0x76ae]
        hit.res_od = call_on_damage(c.x, pool, rec, cg.dA);
        // 5. The spark (claim 49) [BYTES seg8:0x76b1-0x76d3]
        if (hit.res_od == 0 && g.detail >= 2 && mul16(hit.p, cg.dB) > 600) spark(c, j, mul16(hit.p, cg.dB), a);
        // 6. [BYTES seg8:0x76d6-0x76e8]
        defender_hit_tail(c.x, pool, rec, hit.op, hit.orr, add16(hit.res_od, 2));
        // 7. [BYTES seg8:0x76f0-0x770d]
        if (pool == 15) c.h.seg18_3f02(s.word(j, shot::kWorldX + 12 * a), s.word(j, shot::kWorldY + 12 * a), cg.dA);
        if (hit.res_od != 0 && hit.op == ships) settle_goals(c, hit, pool, rec);
        book_hit(c, hit, pool, rec);
        lock_out_target(hit, pool, rec);
        return hit.res_od != 0 ? 2 : 1;  // 16. [BYTES seg8:0x7b20-0x7b2e]
    }
    return 0;  // [BYTES seg8:0x7b41]
}

// ---- seg8:0x804a

void spark(ShotCtx& c, int j, std::int16_t v, int a) {
    World& w = c.x.w;
    EffectTable& t = w.effects;
    EffectSides& sd = c.fx.sides;
    int e = 0;
    for (; e <= 3; ++e) {  // [BYTES seg8:0x81c1-0x81d7]
        const EffectEntry& x = t[static_cast<std::size_t>(e)];
        if (x.frame == kEffectFree || x.type < 6) break;
    }
    if (e > 3) return;
    EffectEntry& E = t[static_cast<std::size_t>(e)];
    if (E.frame < 0x8000) {
        // A busy entry moves to the first free one of 4 ... 44 (not its +0x04)
        // [BYTES seg8:0x8058-0x8105]
        for (int k = 4; k < kEffectCount; ++k) {
            EffectEntry& F = t[static_cast<std::size_t>(k)];
            if (F.frame != kEffectFree) continue;
            F.frame = E.frame;
            F.end = E.end;
            F.pool = E.pool;
            F.rec = E.rec;
            F.start = E.start;
            F.type = E.type;
            sd.centre[static_cast<std::size_t>(k)] = sd.centre[static_cast<std::size_t>(e)];
            sd.point[static_cast<std::size_t>(k)] = sd.point[static_cast<std::size_t>(e)];
            if (w.last_effect < k) w.last_effect = static_cast<std::int16_t>(k);
            F.side = E.side;
            F.brush = E.brush;
            break;
        }
    }
    // [BYTES seg8:0x8105-0x81b8]
    E.frame = 1;
    std::int16_t n = add16(idiv16(v, 0x276), 2);
    if (n > 0xe) n = 0xe;
    E.end = n;
    E.type = 7;
    E.side = 2;
    if (w.last_effect < e) w.last_effect = static_cast<std::int16_t>(e);
    const ShotState& s = c.s;
    const bool row = s.word(j, shot::kOwnerPool) == c.x.g.ship_pool &&
                     ship_at(w, s.word(j, shot::kOwnerRec)).shot_row != 0;
    E.brush = row ? 10 : 15;
    w.effect_count = add16(w.effect_count, 1);
    E.step = 2;
    E.pool = 0x1e;
    E.rec = static_cast<std::int16_t>(j);
    sd.point[static_cast<std::size_t>(e)] = {s.word(j, shot::kWorldX + 12 * a), s.word(j, shot::kWorldY + 12 * a)};
    sd.centre[static_cast<std::size_t>(e)] = {s.word(j, shot::kScrX + 12 * a), s.word(j, shot::kScrY + 12 * a)};
}

}  // namespace is::world
