// The pool-8 entry, the pool-8 mover seg12:0x633e and the blocks seg12:0x390e (hazard_blocks.h;
// docs/re/hazards.md 3.3, 3.6, 3.11).
#include "world/hazard_blocks.h"

#include <cstdint>
#include <optional>

#include "world/fuel_balls.h"
#include "world/hazard_guns.h"
#include "world/places.h"
#include "world/rock_images.h"
#include "world/smoke.h"
#include "world/update.h"
#include "world/view.h"

namespace is::world {

namespace {

// The log-once flags of this file's guards.
LogOnce g_once_entry;   // an entry outside the 80
LogOnce g_once_record;  // a pool-8 record outside the pool's storage
LogOnce g_once_marks;   // a mark past the five below DGROUP:0x6988
LogOnce g_once_fire_divide;

constexpr int kBlockDrawKind = 3;     // seg8:0xb76's kind argument [BYTES seg12:0x3c63]
constexpr int kBlockSlotCold = 1;     // DGROUP:0x39ea, the gate posts' colour sheet [BYTES seg12:0x3a5a]
constexpr int kBlockSlotHot = 2;      // DGROUP:0x39ec, the posts' monochrome sheet [BYTES seg12:0x3980]
constexpr int kWallSlot = 0x1f;       // DGROUP:0x3a26, a wall post's: no routine fills it [BYTES seg12:0x3967]; a flag's is kSlotFlag [BYTES seg12:0x394c]
constexpr int kSteamOneIn = 7;        // rand() % 7 == 2 steams [BYTES seg12:0x3a34-0x3a3a]
constexpr int kSteamHit = 2;
constexpr std::int8_t kHeatMax = 9;   // a FIREBALL partner's heat cap [BYTES seg12:0x3dde]
constexpr std::int16_t kFireBallMass = 0x78;  // a FIREBALL's `mass` [BYTES seg12:0x3dc9]
constexpr std::int16_t kSnowBallMass = 0xc8;  // a SNOWBALL's `mass` [BYTES seg12:0x3e1d]
constexpr std::uint32_t kRetargetMs = 1000;    // [BYTES seg12:0x6468]
constexpr std::uint32_t kFireWindow = 8, kRaceFireWindow = 3;  // frames [BYTES seg12:0x6496 seg12:0x648a]

// ---- seg12:0x633e's parts

// The head [BYTES seg12:0x634b-0x6399].
void start_pass(World& w) {
    w.dust_mark_count = add16(idiv16(add16(w.detail, 1), 2), 2);  // the marks' count DGROUP:0x94a0
    if (w.places_toggle == 0) move_places(w);                    // seg12:0x7006, every second frame
    w.places_toggle = add16(w.places_toggle, 1);
    if (w.places_toggle > 1) w.places_toggle = 0;
    // The block brushes' oscillator DGROUP:0xd08 turns once it leaves 2 ... 4, so it runs 1 ... 5
    // [BYTES seg12:0x6375-0x638a].
    w.block_brush = add16(w.block_brush, w.block_brush_step);
    if (w.block_brush > 4 || w.block_brush < 2) w.block_brush_step = sub16(0, w.block_brush_step);
    w.no_fan_yet = 1;  // no FAN has run
    w.gun_aimed = 0;  // no aim pass
    w.gun_retargeted = 0;  // no re-target
}

// The dispatch [BYTES seg12:0x639c-0x6406]: the in-use count DGROUP:0x9416 is read again at
// every step; a gate's first post runs the gate and the second is skipped.
void dispatch_records(UpdateCtx& c, World& w) {
    Pools& p = w.pools;
    for (int k = 0; k < p.in_use(kPoolGatePosts); ++k) {
        if (k >= p.records(kPoolGatePosts) || k >= kPool8Max) {
            // The original reads the block past its records [DESIGN ADR 0016 decision 2].
            guard_todo(g_once_record, "a pool-8 record past the pool's storage", "seg12:0x63db");
            return;
        }
        ObjectRecord& o = p.rec(kPoolGatePosts, k);
        if (o.state != 0) continue;
        o.collided = 0;
        const std::int16_t kind = hazard_entry(w, k).kind();
        if (kind == kHazardKindBlock) {
            move_block(c, w, k);
        } else if (kind == kHazardKindGun) {
            move_gun_hazard(c, w, k);  // seg12:0x5636(k)
        } else if (kind == kHazardKindGatePost) {
            move_gate(c, w, k / 2);
            ++k;
        }
    }
}

// The marks' erase when no FAN ran this pass [BYTES seg12:0x6408-0x6458]: BLACKNESS over every
// FAN dust mark (hazard_guns.h DustMark) with 0 != age < life, a (2 << Size) >> 1 square at the
// screen point it was last drawn at. The marks are never reset between waves, so a FAN wave's
// leftovers are blacked in every later wave (hazards.md 3.8).
void erase_marks(UpdateCtx& c, World& w, const DustMarks& marks) {
    if (w.no_fan_yet == 0) return;
    Blitter* out = c.host.blitter();
    const std::int16_t side = sprite_side(2, c.flight.g.size);
    for (int k = 0; k < w.dust_mark_count; ++k) {
        if (k >= kDustMarks) {
            // A count above five (a hand-edited Detail of 7 or more) reads the words from
            // DGROUP:0x6988 on in the original; the port stops at five [DESIGN ADR 0016 decision 2].
            guard_todo(g_once_marks, "a dust mark past the five below DGROUP:0x6988", "seg12:0x6416");
            return;
        }
        const DustMark& m = marks[static_cast<std::size_t>(k)];
        if (m.age != 0 && m.age < m.life && out) out->pat_blt(kDcWindow, m.scr_x, m.scr_y, side, side, kBlackness);
    }
}

// The tail [BYTES seg12:0x645a-0x649f]: the shared re-target and fire-window deadlines.
void end_pass(UpdateCtx& c, World& w) {
    const WaveGlobals& g = c.flight.g;
    if (w.gun_retargeted != 0) w.gun_retarget_due = g.now + kRetargetMs;  // DGROUP:0x6988
    if (w.gun_aimed != 0) w.gun_aim_frame = g.game_frames + (w.kind == kRaceWave ? kRaceFireWindow : kFireWindow);  // DGROUP:0x666c
}

// ---- seg12:0x390e's parts

// What a block draws with this frame.
struct BlockPicture {
    int slot = kBlockSlotCold;   // [bp-8]
    int masked = 0;              // [bp-0xc]
    std::uint16_t old_brush = 0; // [bp-0xe], the brush to put back
};

// The heat byte +0x2f and its picture [BYTES seg12:0x396e-0x3a5f]. Hot (above 2): the posts'
// monochrome sheet under heat brush n = h - DGROUP:0xd08 (h > 4) or h + DGROUP:0xd08 - 2, at
// least 1, and 1 degree off every 3000 ms. Cold: the colour sheet; below 0 the block steams
// (seg7:0x5b68(8, r, 0) on rand() % 7 = 2) and rises by 1.
BlockPicture block_heat(UpdateCtx& c, World& w, int r, ObjectRecord& o) {
    const WaveGlobals& g = c.flight.g;
    BlockPicture pic;
    const std::int8_t heat = static_cast<std::int8_t>(o.flame);
    if (heat > kBlockHotAbove) {
        pic.slot = kBlockSlotHot;
        pic.masked = 1;
        std::int16_t n = heat > 4 ? sub16(heat, w.block_brush) : sub16(add16(heat, w.block_brush), 2);
        if (n < 1) n = 1;
        pic.old_brush = c.host.select_rock_brush(n);  // SelectObject(DGROUP:0x13dc, DGROUP:0x3b74[n])
        if (o.cool_at.get() < g.now) {  // [BYTES seg12:0x39dd-0x3a06]
            o.flame = static_cast<std::uint8_t>(o.flame - 1);
            o.cool_at.set(g.now + kBlockCoolMs);
        }
        return pic;
    }
    if (heat < 0) {  // [BYTES seg12:0x3a28-0x3a56]
        const std::int16_t roll = imod16(shell::rand_word(c.flight.rng), kSteamOneIn);
        if (roll == kSteamHit) c.flight.host.puff(kPoolGatePosts, r, 0);
        o.flame = static_cast<std::uint8_t>(o.flame + 1);
    }
    return pic;
}

// The damage percentage of the guns' smoke (hazard_guns.h gun_damage_percent), 0 past max_damage
// [BYTES seg12:0x3a70-0x3a9d]. Where the original's `idiv` traps (max_damage / 2 = 0) the block
// makes no smoke [DESIGN ADR 0016 decision 4].
std::int16_t damage_percent(const ObjectRecord& o) {
    const std::optional<std::int16_t> p = gun_damage_percent(o.damage, o.max_damage);
    if (!p || o.damage > o.max_damage) return 0;
    return *p;
}

// The sparks of a damaged block [BYTES seg12:0x3a9d-0x3b64]: p > 30, rand() % 200 < p and
// rand() % 25 < 2 start a smoke record (seg7:0x5d6a) beside the block, on one of its four sides
// q = rand() % 4, flying out at twice the heading 4q's vector.
void block_sparks(UpdateCtx& c, World& w, const ObjectRecord& o) {
    const std::int16_t p = damage_percent(o);
    if (p <= 30) return;
    const std::int16_t roll = imod16(shell::rand_word(c.flight.rng), 200);
    if (roll >= p) return;
    const std::int16_t chance = imod16(shell::rand_word(c.flight.rng), 25);
    if (chance >= 2) return;
    const std::int16_t side = imod16(shell::rand_word(c.flight.rng), 4);
    const std::int16_t hx = heading_dx(4 * side), hy = heading_dy(4 * side);  // DGROUP:0x1050 + 16q
    const std::int16_t half_size = idiv16(o.size, 2), half_extent = idiv16(o.extent, 2);
    // ((size / 2)·h / 14 - 5)·8 + extent / 2, the product's high word dropped (`cwd`) [BYTES
    // seg12:0x3b01-0x3b46].
    const std::int16_t ox = add16(shl16(sub16(idiv16(mul16(half_size, hx), 14), 5), 3), half_extent);
    const std::int16_t oy = add16(shl16(sub16(idiv16(mul16(half_size, hy), 14), 5), 3), half_extent);
    smoke_start(w.smoke, w.smoke_count, w.detail, c.flight.rng, add16(o.x, ox), add16(o.y, oy), 1,
                add16(hx, hx), add16(hy, hy));
}

// The cell of a FIRE BLOCK or SNOW BLOCK [BYTES seg12:0x3c11-0x3c48]: cell 2 of the post sheet,
// cell 3 (the rubble) once damage passes max_damage.
void block_cell(ObjectRecord& o) {
    o.src_x = add16(add16(o.size, o.size), mul16(o.gap, 3));
    if (o.damage > o.max_damage) o.src_x = add16(o.src_x, add16(o.size, o.gap));
}

// The cell of a race's flag [BYTES seg12:0x3b72-0x3bba]: of the sheet's four the one of the frame counter, 0 1 2 3 3 2 1 0,
// two frames each.
void flag_cell(ObjectRecord& o, std::uint32_t game_frames) {
    const auto half_turn = static_cast<std::int16_t>((game_frames >> 3) & 1u);
    const auto step = static_cast<std::int16_t>((game_frames >> 1) & 3u);
    const std::int16_t cell = abs16(sub16(mul16(half_turn, 3), step));
    o.src_x = add16(mul16(add16(o.size, o.gap), cell), o.gap);
}

// The cell of a wall post [BYTES seg12:0x3bcc-0x3c0b], by its frame and the byte +0x52, in a sheet that is never there.
void wall_cell(ObjectRecord& o) {
    const std::int16_t pitch = add16(o.size, o.gap);
    o.src_x = add16(mul16(pitch, o.frame), o.gap);
    o.src_y = add16(mul16(pitch, s8(o.course_turn)), o.gap);
}

// The fire [BYTES seg12:0x3c88-0x3d5c]: when the timer +0x00 has passed (unsigned), the weapon is
// set and damage < max_damage, a heading of up, right, down or left (rand() % 4·4); then, if
// seg12:0x6ed8 allows it, the timer now + rand() % +0x0e + +0x10 and a ball of the weapon with
// the life +0x0c. A refused block keeps its passed timer and draws a heading every frame.
void block_fire(UpdateCtx& c, World& w, int r, ObjectRecord& o, HazardEntry e) {
    const WaveGlobals& g = c.flight.g;
    if (!(e.next_fire() < g.now)) return;
    if (e.weapon() == 0) return;
    if (!(o.damage < o.max_damage)) return;
    const std::int16_t way = imod16(shell::rand_word(c.flight.rng), 4);
    o.frame = shl16(way, 2);
    if (!may_fire(w, r, c.flight.rng, frame_to_screen(c))) return;
    const std::int16_t roll = shell::rand_word(c.flight.rng);
    const std::int16_t spread = e.fire_random();
    std::int16_t jitter = 0;
    if (spread == 0) {
        // The `idiv` traps in the original; the remainder is taken as 0 [DESIGN ADR 0016
        // decision 4] (the placement always writes +0x0e >= 20).
        guard_todo(g_once_fire_divide, "a block's fire interval divides by entry +0x0e = 0", "seg12:0x3cf8");
    } else {
        jitter = imod16(roll, spread);
    }
    e.set_next_fire(g.now + static_cast<std::uint32_t>(static_cast<std::int32_t>(jitter) + e.fire_base()));
    // seg12:0x3d1e reads entry +0x08 into a register that no push uses: nothing to port.
    fire_hazard_ball(c, w, r, o.frame, e.ball_life(), e.weapon());
}

// The collision [BYTES seg12:0x3d5f-0x3e8a]: an on-screen block not yet collided this pass, and with
// `Detail` above 1 a race's flag wherever it is, finds its pair (seg8:0x50aa, which finds none for a
// collided one); a pool-5 partner of mass 0x78 heats it (at most 9, the cool
// timer now + 3000) and one of mass 0xc8 turns a positive heat h into -5h; then the response
// seg8:0x546c and the hit dispatch seg8:0x5df2(8, r, pool, rec, amount), as for a post.
void block_collide(UpdateCtx& c, World& w, int r, ObjectRecord& o) {
    const WaveGlobals& g = c.flight.g;
    const bool flag_far_off = hazard_entry(w, r).class_id() == kCourseFlag && w.detail > 1;
    if ((o.on_screen == 0 || o.collided != 0) && !flag_far_off) return;
    c.f.collider_pool = kPoolGatePosts;
    c.f.collider_rec = static_cast<std::int16_t>(r);
    const std::uint16_t hit = c.host.collide(pool_rec(kPoolGatePosts, r));
    if (hit == 0xffffu) return;
    const int hp = hit >> 8, hr = hit & 0xff;
    // The pair search never returns a pool below the caller's, so the two branches below do not
    // run in the game (hazards.md 3.6 step 7); they are the bytes' [BYTES seg12:0x3daa-0x3e3c].
    if (hp == g.pool5 && hp < kPoolCount && hr < w.pools.records(hp)) {
        const std::int16_t mass = w.pools.rec(hp, hr).mass;
        const std::int8_t heat = static_cast<std::int8_t>(o.flame);
        if (mass == kFireBallMass) {
            std::int16_t b = add16(heat, 1);
            if (b > kHeatMax) b = kHeatMax;
            o.flame = static_cast<std::uint8_t>(b & 0xff);
            o.cool_at.set(g.now + kBlockCoolMs);
        } else if (mass == kSnowBallMass && heat > 0) {
            o.flame = static_cast<std::uint8_t>((0u - static_cast<unsigned>(5 * heat)) & 0xffu);
        }
    }
    c.host.post_hit(r, hit);  // seg8:0x546c(hit, &vx, &vy, extent + 2, mass), seg8:0x5df2
}

}  // namespace

// ---- the entry

HazardEntry hazard_entry(World& w, int k) {
    if (k < 0 || k >= kPool8Max) {
        // The World's scratch entry, zeroed at each access [DESIGN ADR 0016 decision 2].
        w.pool8_scratch = Pool8Entry{};
        guard_todo(g_once_entry, "a pool-8 entry outside DGROUP:0x3d50's 80", "DGROUP:0x3d50");
        return HazardEntry(w.pool8_scratch);
    }
    return HazardEntry(w.pool8[static_cast<std::size_t>(k)]);
}

HazardEntryView hazard_entry(const World& w, int k) {
    if (k < 0 || k >= kPool8Max) {
        static const Pool8Entry kZero{};
        guard_todo(g_once_entry, "a pool-8 entry outside DGROUP:0x3d50's 80", "DGROUP:0x3d50");
        return HazardEntryView(kZero);
    }
    return HazardEntryView(w.pool8[static_cast<std::size_t>(k)]);
}

std::int16_t hazard_name_id(std::int16_t kind, std::int16_t cls, const HazardClassTable& classes) {
    switch (kind) {
    case kHazardKindGun: return hazard_class_row(classes, cls).name_id;  // [BYTES seg3:0x181d-0x183f]
    case kHazardKindGatePost: return kGateBlockName;                      // [BYTES seg3:0x1870-0x187e]
    case kHazardKindBlock: return kHazardBlockName;                       // [BYTES seg3:0x1889-0x1899]
    default: return -1;
    }
}

// ---- seg12:0x633e

void move_hazard_pool(UpdateCtx& c, World& w) {
    MoverScope scope(c.host, c);
    start_pass(w);
    dispatch_records(c, w);
    erase_marks(c, w, w.gun_words.marks);
    end_pass(c, w);
}

// ---- seg8:0x29ea on the frame's view

ToScreen frame_to_screen(UpdateCtx& c) {
    return [&c](std::int16_t x, std::int16_t y) {
        const WaveGlobals& g = c.flight.g;
        const ScreenPoint p = world_to_screen(c.view, x, y, g.wave_kind, c.flight.race.phase, g.inner_demon);
        return Point16{p.x, p.y};
    };
}

// ---- seg12:0x2db6 for a pool-8 record

bool fire_hazard_ball(UpdateCtx& c, World& w, int r, std::int16_t heading, std::int16_t life,
                      std::int16_t kind) {
    FlightHost& fh = c.flight.host;
    SoundFuelHost sound([&fh](int id, int pool, int rec, int mode) { fh.sound(id, pool, rec, mode); });
    FuelCtx fc{w, c.flight.g, c.host.collide_globals(), sound};
    return spawn_fuel_ball(fc, kPoolGatePosts, r, heading, life, kind);
}

// ---- seg12:0x390e

void move_block(UpdateCtx& c, World& w, int r) {
    MoverScope scope(c.host, c);
    if (r < 0 || r >= w.pools.records(kPoolGatePosts)) {
        guard_todo(g_once_record, "a pool-8 record past the pool's storage is not moved [DESIGN ADR 0016 decision 2]",
                   "seg12:0x391d");
        return;
    }
    ObjectRecord& o = w.pools.rec(kPoolGatePosts, r);
    HazardEntry e = hazard_entry(w, r);
    const std::int16_t cls = e.class_id();
    // A race's flags and wall posts go on off the screen, without the heat; a FIRE BLOCK or SNOW BLOCK off screen does
    // nothing [BYTES seg12:0x391d-0x396c seg12:0x3d6b seg12:0x3d7d].
    const bool on_course = cls == kCourseFlag || cls == kWall;
    if (o.on_screen == 0 && !on_course) return;
    BlockPicture pic;
    if (on_course)
        pic.slot = cls == kCourseFlag ? kSlotFlag : kWallSlot;
    else
        pic = block_heat(c, w, r, o);
    block_sparks(c, w, o);
    if (cls == kCourseFlag)
        flag_cell(o, c.flight.g.game_frames);
    else if (cls == kWall)
        wall_cell(o);
    else
        block_cell(o);
    if (o.on_screen != 0)  // seg8:0xb76(r | 0x800, 3, DGROUP:0x39e8[slot], masked) [BYTES seg12:0x3c54-0x3c71]
        c.flight.host.draw_sprite(pool_rec(kPoolGatePosts, r), kBlockDrawKind, pic.slot, pic.masked);
    if (pic.old_brush != 0) c.host.restore_brush(pic.old_brush);  // [BYTES seg12:0x3c76-0x3c83]
    block_fire(c, w, r, o, e);
    block_collide(c, w, r, o);
}

}  // namespace is::world
