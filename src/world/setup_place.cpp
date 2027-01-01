// The wave set-up's placement seg9:0x6624: the placers of the rocks, pool 9, pool 4, the icons,
// the gates and the hazards, and the ship cell's sizes (setup.h, docs/re/world.md "Wave set-up").
// Portable.
#include "base/arith16.h"
#include "base/guard.h"
#include "nav/dir_offsets.h"
#include "world/ambulance.h"
#include "world/fuel_balls.h"
#include "world/hazard_blocks.h"
#include "world/hazard_images.h"
#include "world/missile.h"
#include "world/places.h"
#include "world/race.h"
#include "world/roster.h"
#include "world/setup_internal.h"
#include "world/shift.h"
#include "world/shots.h"
#include "world/smoke.h"

#include <array>
#include <optional>
#include <string>

namespace is::world {

namespace {

// The placers' common start: +0x08 = +0x0a = -1000 and the screen position copied from them
// [BYTES seg10:0x8c7 seg10:0x8e4].
void off_screen(ObjectRecord& r) {
    r.old_scr_x = -1000;
    r.scr_x = r.old_scr_x;
    r.old_scr_y = -1000;
    r.scr_y = r.old_scr_y;
}

// (rand() % (cells - 150) + 150) * 8, the placers' coordinate [BYTES seg10:0x8f8 seg10:0x910].
int16_t random_coord(shell::Rng& rng, int16_t cells) {
    return mul16(add16(mod16_or_zero(rng.rand(), sub16(cells, 150)), 150), 8);
}

bool in_place_range(const SpecialPlace& p, int k) { return p.first <= k && k < p.end; }

// The sounds of a race that its placement loads: the last lap's voice, the skid and the crowd [BYTES
// seg9:0x690c-0x6939].
constexpr std::array<int, 3> kRaceSoundsAhead = {0x4f, 0x28, 0x42};

}  // namespace

// ---------------------------------------------------------------- placement

Rect16 centre_exclusion(const World& w) {
    // [BYTES seg10:0x998 seg10:0x99d]: all 16-bit, << DGROUP:0x9150.
    const int16_t cx = idiv16(kWorldCells, 2), cy = idiv16(kWorldCells, 2);
    const int16_t hw = idiv16(w.W, 2), hh = idiv16(w.H, 2);
    return Rect16{shl16(sub16(cx, hw), w.shift), shl16(sub16(cy, hh), w.shift),
                  shl16(add16(cx, hw), w.shift), shl16(add16(cy, hh), w.shift)};
}

void place_rock(World& w, shell::Rng& rng, int i) {
    // seg10:0x864 [BYTES seg10:0x8e4-0x994]
    ObjectRecord& r = pool_object(w, kPoolRocks, i);
    const Rect16 ex = centre_exclusion(w);
    do {
        r.charge = 0;
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.vx = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.vy = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        if ((r.vx < 0 ? -r.vx : r.vx) < 10 && (r.vy < 0 ? -r.vy : r.vy) < 10) r.vx = add16(r.vx, 20);
        r.state = 0;
        r.flame = 0;
        r.vanish_state = 0;
        r.cool_at.set(0);
        r.angle = mod16_or_zero(rng.rand(), 1700);
    } while (pt_in_rect(ex, r.x, r.y));
}

void place_pool9(World& w, shell::Rng& rng, int i) {
    // seg10:0xa26 [BYTES seg10:0xa3a-0xaf3]
    ObjectRecord& r = pool_object(w, kPool9, i);
    const Rect16 ex = centre_exclusion(w);
    do {
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.vx = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.vy = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.state = 0;
        r.vanish_state = 0;
        r.angle = mod16_or_zero(rng.rand(), 900);
    } while (pt_in_rect(ex, r.x, r.y));
}

void place_pool4(World& w, shell::Rng& rng, int i) {
    // seg9:0xdf6 [BYTES seg9:0xdf6 seg9:0xe81 seg9:0xe99 seg9:0xfe1]
    const Rect16 ex = centre_exclusion(w);
    bool again = true;
    while (again) {
        ObjectRecord& r = pool_object(w, kPool4, i);
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.vx = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.vy = static_cast<int16_t>(-(mod16_or_zero(rng.rand(), 50) - 25));
        r.angle = 0;
        if ((w.meal == 3 || w.meal == 4) && i % 2 == 1) r.angle = 5;
        if (w.meal == 1 || w.meal == 2 || (w.meal == 4 && (i & 1) == 0))
            r.on_destroy.set(kDestroyPickup);
        else
            r.on_destroy.set(kDestroyGeneric);
        r.flame = 0;
        r.damage = 0;
        r.charge = 0;
        r.race_status = 0;
        r.state = w.kind == kRaceWave ? 1 : 0;
        again = pt_in_rect(ex, r.x, r.y);
        if (w.pools.in_use(kPool4) == 17 && i == 16) {
            // The ring of 17: the offsets DGROUP:0x104c + 4k (y) and 0x104e + 4k (x) from the
            // file, times 208 [BYTES DGROUP:0x104c seg9:0xfe1].
            static constexpr int16_t kOff[17][2] = {{0, 0}, {0, -16}, {6, -15}, {11, -11}, {15, -6}, {16, 0}, {15, 6}, {11, 11}, {6, 15}, {0, 16}, {-6, 16}, {-11, 11}, {-15, 6}, {-16, 0}, {-15, -6}, {-11, -11}, {-6, -15}};
            ObjectRecord& r0 = pool_object(w, kPool4, 0);
            r0.vy = 0;
            r0.vx = r0.vy;
            for (int k = 1; k < 17; ++k) {
                ObjectRecord& q = pool_object(w, kPool4, k);
                q.y = imod16(add16(mul16(kOff[k][0], 208), r0.y), shl16(kWorldCells, 3));
                q.x = imod16(add16(mul16(kOff[k][1], 208), r0.x), shl16(kWorldCells, 3));
                q.vy = 0;
                q.vx = q.vy;
            }
        }
    }
}

void place_icon(World& w, shell::Rng& rng, int i) {
    // seg10:0x736 [BYTES seg10:0x736 seg10:0x757 seg10:0x776]
    ObjectRecord& r = pool_object(w, kPoolIcons, i);
    const Rect16 ex = centre_exclusion(w);
    do {
        r.fixed = 0;
        r.x = random_coord(rng, kWorldCells);
        r.y = random_coord(rng, kWorldCells);
        off_screen(r);
        r.flame = 0;
    } while (pt_in_rect(ex, r.x, r.y));
}

namespace {

// The working state of the gates' and the hazards' placer: the locals of seg9:0x10d4 that its steps
// share.
struct GatePlacement {
    DirView d;            // the current directory's record
    int16_t n_posts = 0;  // the pool-8 records that are gate posts; the hazards follow them
    int16_t cells_x = kWorldCells, cells_y = kWorldCells;
    int16_t x = 0, y = 0;  // the position of the gate or the hazard in hand
};

// A gate post's record, with the stored position in a revisited directory.
void set_post_record(World& w, shell::Rng& rng, GatePlacement& s, ObjectRecord& r, int k) {
    off_screen(r);
    r.damage = w.added == 0 ? s.d.w(nav::kDirHazardDamage + 2 * k) : static_cast<int16_t>(0);
    if (w.added == 0) {
        s.x = s.d.w(nav::kDirHazardX + 4 * k);
        s.y = s.d.w(nav::kDirHazardY + 4 * k);
    } else {  // two numbers drawn and not used [BYTES seg9:0x10d4]
        s.x = mul16(add16(mod16_or_zero(rng.rand(), sub16(s.cells_x, 60)), 30), 8);
        s.y = mul16(add16(mod16_or_zero(rng.rand(), sub16(s.cells_y, 60)), 30), 8);
    }
    r.state = 0;
    r.gap = scaled_side(w, 6);
    r.flame = 2;
    r.fixed = 1;
    w.pool8[static_cast<std::size_t>(k)].at(HazardEntryLayout::kClass) = -1;
    r.mass = 0xdac;
    r.size = scaled_side(w, 34);
    r.extent = 272;
    r.hit_sound = 8;
    r.radar_brush = 1;
    r.radar_draw.set(kRadarDot);
    r.on_damage.set(kDamageRock);
    w.pool8[static_cast<std::size_t>(k)].at(HazardEntryLayout::kKind) = 3;
}

// The gate's position: the course's in a race, a drawn one in a new directory; a revisited directory
// keeps the stored one.
void choose_gate_position(World& w, shell::Rng& rng, const GateRecord& gr, GatePlacement& s) {
    if (w.kind == kRaceWave) {
        const RaceCourse& course = placed_course(w);
        s.x = lo16(course.gate_x - idiv16(gr.width, 2) - 160);
        s.y = course.gate_y;
    } else if (w.added != 0) {
        s.x = shl16(mod16_or_zero(rng.rand(), sub16(s.cells_x, 300)), 3);
        s.y = mul16(add16(mod16_or_zero(rng.rand(), sub16(s.cells_y, 200)), 200), 8);
    }
}

// Objects under the gate move down by 1600 [BYTES seg9:0x10d4].
void move_objects_off_gate(Pools& p, const GatePlacement& s) {
    const Rect16 gate = rect16(s.x - 720, s.y - 720, s.x + 2400, s.y + 1200);
    for (int pool : {0, 3, 4, 9}) {
        for (int a = 0; a < p.in_use(pool); ++a) {
            ObjectRecord& o = p.rec(pool, a);
            const Rect16 b = rect16(o.x - 160, o.y - 160, o.x + 320, o.y + 320);
            if (intersect(gate, b)) o.y = imod16(add16(o.y, 1600), shl16(s.cells_y, 3));
        }
    }
}

// Redrawn while the gate meets any in-use object of pools 0-13 [BYTES seg9:0x10d4].
void redraw_gate_until_clear(World& w, shell::Rng& rng, GatePlacement& s) {
    Pools& p = w.pools;
    bool clear = false;
    while (!clear) {
        const Rect16 gate = rect16(s.x - 720, s.y - 720, s.x + 2400, s.y + 1200);
        clear = true;
        for (int pool = 0; pool < w.roles.ships; ++pool) {
            for (int a = 0; a < p.in_use(pool); ++a) {
                const ObjectRecord& o = p.rec(pool, a);
                const Rect16 b = rect16(o.x - 160, o.y - 160, o.x + 320, o.y + 320);
                if (intersect(gate, b)) {
                    clear = false;
                    s.x = shl16(mod16_or_zero(rng.rand(), sub16(s.cells_x, 300)), 3);
                    s.y = mul16(add16(mod16_or_zero(rng.rand(), sub16(s.cells_y, 200)), 200), 8);
                    break;
                }
            }
        }
    }
}

// The gate's two posts, two centres and beam at the chosen position.
void set_gate_records(World& w, const GatePlacement& s, GateRecord& gr, int k) {
    Pools& p = w.pools;
    ObjectRecord& post = p.rec(kPoolGatePosts, k);
    ObjectRecord& post2 = p.rec(kPoolGatePosts, k + 1);
    post.x = s.x;
    post.y = s.y;
    post2.x = s.x;
    post2.y = s.y;
    post2.x = add16(post2.x, add16(post.extent, gr.width));
    gr.post = static_cast<int16_t>(k);
    ObjectRecord& c0 = p.rec(kPoolGateCentres, k);
    ObjectRecord& c1 = p.rec(kPoolGateCentres, k + 1);
    c0.x = add16(s.x, add16(idiv16(gr.width, 2), 160));
    c0.y = sub16(s.y, 150);
    c1.x = add16(s.x, add16(idiv16(gr.width, 2), 160));
    c1.y = s.y;
    const int16_t bx = add16(post.x, post.extent);
    const int16_t by = add16(idiv16(post.extent, 2), post.y);
    gr.beam = rect16(bx, by - 24, bx + gr.width, by + 24);
    c0.mass = 0;
    c0.size = 0;
    c0.extent = 0;
    c1.mass = 0;
    c1.size = 0;
    // The original writes the words of the second and the third gate alone. So a duel that the player left while its gate
    // still opened left the -1 in the first gate's word, and the gate of every ordinary wave after it slid shut and open
    // without end, because only a duel's gate stops at its bounds [BYTES seg9:0x14e9 seg9:0x1500 seg12:0x1835-0x184c]
    // [ORACLE duel-0002]. The port sets a wave up with its first gate at rest [DESIGN ADR 0019 decision 4].
    if (k == 0) w.gate[0].speed = 0;
    if (k == 2) w.gate[1].speed = 1;
    if (k == 4) w.gate[2].speed = 2;
}

// The gates: every post's record, and with the first post of each pair the gate itself.
void place_gate_posts(World& w, shell::Rng& rng, GatePlacement& s) {
    Pools& p = w.pools;
    for (int k = 0; k < s.n_posts; ++k) {
        ObjectRecord& r = p.rec(kPoolGatePosts, k);
        set_post_record(w, rng, s, r, k);
        if ((k & 1) != 0) continue;
        const int g = k / 2;
        GateRecord& gr = w.gate[static_cast<std::size_t>(g)];
        gr.width = 1200;
        gr.min_width = 80;
        choose_gate_position(w, rng, gr, s);
        if (w.added == 0 || w.kind == kRaceWave)
            move_objects_off_gate(p, s);
        else
            redraw_gate_until_clear(w, rng, s);
        set_gate_records(w, s, gr, k);
    }
}

// A free position for hazard k: drawn again while it is near a gate, a special place or an earlier
// record of the pool.
void draw_free_position(World& w, shell::Rng& rng, GatePlacement& s, int k) {
    Pools& p = w.pools;
    bool ok = false;
    while (!ok) {
        ok = true;
        s.x = shl16(mod16_or_zero(rng.rand(), s.cells_x), 3);
        s.y = shl16(mod16_or_zero(rng.rand(), s.cells_y), 3);
        int16_t dx = 0, dy = 0;
        for (int g = 0; g < w.gates; ++g) {
            const ObjectRecord& c = p.rec(kPoolGateCentres, 2 * g);
            if (distance_cells(c.x, c.y, s.x, s.y, dx, dy, s.cells_x, s.cells_y) < 150) ok = false;
        }
        for (int q = 0; q < w.place_count; ++q) {
            const SpecialPlace pl = place_at(w, q);
            if (distance_cells(pl.x, pl.y, s.x, s.y, dx, dy, s.cells_x, s.cells_y) <
                add16(sar16(pl.radius, 3), 200))
                ok = false;
        }
        for (int q = 0; q < k; ++q) {
            const ObjectRecord& o = p.rec(kPoolGatePosts, q);
            if (distance_cells(o.x, o.y, s.x, s.y, dx, dy, s.cells_x, s.cells_y) < 80) ok = false;
        }
    }
}

// A race's post or gun stands where its course has it. Its link, the post that its wall runs to, becomes a record number
// [BYTES seg9:0x2268-0x22a9].
void stand_on_course(const World& w, GatePlacement& s, ObjectRecord& r, int k) {
    const CourseEntry& e = placed_course(w).entry(k - s.n_posts);
    s.x = e.x;
    s.y = e.y;
    r.race_status = lo8(e.link + s.n_posts);
}

// Hazard k's damage and position: a revisited directory's stored ones, the race's course, its special place, or a free
// draw.
void choose_hazard_position(World& w, shell::Rng& rng, GatePlacement& s, ObjectRecord& r, Pool8Entry& e, int k) {
    off_screen(r);
    if (w.added == 0) {
        r.damage = s.d.w(nav::kDirHazardDamage + 2 * k);
        e.at(HazardEntryLayout::kAngle) = s.d.w(nav::kDirHazardAngle + 2 * k);
    } else {
        r.damage = 0;
    }
    s.x = r.x;
    s.y = r.y;
    if (w.added == 0 && w.kind != kRaceWave) {
        s.x = s.d.w(nav::kDirHazardX + 4 * k);
        s.y = s.d.w(nav::kDirHazardY + 4 * k);
        e.at(HazardEntryLayout::kPlace) = place_of_record(w, k);  // the last match [BYTES seg9:0x1837-0x1866]
    } else {
        bool found = false;
        for (int q = 0; q < w.place_count; ++q) {
            if (in_place_range(place_at(w, q), k)) {  // the first match [BYTES seg9:0x169a-0x16d5]
                found = true;
                e.at(HazardEntryLayout::kPlace) = static_cast<int16_t>(q);
                r.fixed = 1;
                break;
            }
        }
        if (!found) {
            e.at(HazardEntryLayout::kPlace) = -1;
            if (w.kind == kRaceWave)
                stand_on_course(w, s, r, k);  // [BYTES seg9:0x17e9-0x17fc]
            else
                draw_free_position(w, rng, s, k);
        }
    }
}

// The record and the entry of a block, its class from the two picks.
void set_block_record(World& w, const GatePlacement& s, ObjectRecord& r, Pool8Entry& e, int k) {
    r.mass = 0xdac;
    r.hit_sound = 8;
    r.radar_brush = 4;
    r.radar_draw.set(kRadarDot);
    r.on_damage.set(kDamageGeneric);
    r.on_destroy.set(kDestroyGeneric);
    const int16_t cls = k < add16(s.n_posts, w.block_counts[0]) ? w.block_classes[0] : w.block_classes[1];
    e.at(HazardEntryLayout::kWeapon) = hazard_class(w, cls).weapon;
    e.at(HazardEntryLayout::kClass) = cls;
    if (cls == 3) {
        r.gap = scaled_side(w, 4);
        r.size = scaled_side(w, 14);
        r.extent = 0x70;
        r.max_damage = 12000;
        r.blast_size = 0;
    } else {
        if (cls == 4) {
            r.gap = scaled_side(w, 4);
            r.size = scaled_side(w, 20);
            r.extent = 0x98;
        } else {
            r.gap = scaled_side(w, 6);
            r.size = scaled_side(w, 34);
            r.extent = 0x110;
        }
        r.max_damage = 120;
        r.blast_size = 8;
    }
    e.at(HazardEntryLayout::kKind) = 1;
    if (e.at(HazardEntryLayout::kWeapon) != 4) r.flame = 2;
}

// The record and the entry of a gun, its class from the two picks, and its picture.
void set_gun_record(World& w, SetupHost& h, const GatePlacement& s, ObjectRecord& r, Pool8Entry& e, int k) {
    shell::Rng& rng = h.rng;
    e.at(HazardEntryLayout::kKind) = 2;
    const std::size_t sel = (add16(add16(s.n_posts, w.categories[2]), w.gun_counts[0]) <= k) ? 1 : 0;
    const int16_t cls = w.hazard_class[sel];
    const HazardClass& hc = hazard_class(w, cls);
    e.at(HazardEntryLayout::kGraphicA) = hc.graphic_a;
    e.at(HazardEntryLayout::kGraphicB) = hc.graphic_b;
    e.at(HazardEntryLayout::kImageKey) = hc.image_key;
    e.at(HazardEntryLayout::kWeapon) = hc.weapon;
    e.at(HazardEntryLayout::kBurst) = hc.burst;
    r.mass = hc.mass;
    r.fixed = w.kind == kRaceWave ? 1 : hc.stationary;
    r.blast_size = 9;
    r.max_damage = hc.max_damage;
    if (r.max_damage < abs16(r.damage)) r.state = 1;  // seg9:0x88ba [BYTES seg9:0x1b19-0x1b2c]
    if (e.at(HazardEntryLayout::kWeapon) != 4) r.flame = 5;
    if (w.added != 0 && e.at(HazardEntryLayout::kWeapon) == -1) {
        if ((rng.rand() & 1) == 0) e.at(HazardEntryLayout::kWeapon) = -3;
    } else if (w.added == 0 && e.at(HazardEntryLayout::kWeapon) == -1 && r.damage < 0) {
        r.damage = sub16(0, r.damage);  // [BYTES seg9:0x1baf]
        e.at(HazardEntryLayout::kWeapon) = -3;
    }
    e.at(HazardEntryLayout::kClass) = cls;
    r.hit_sound = 6;
    r.radar_brush = 4;
    r.radar_draw.set(kRadarDot);
    r.on_damage.set(kDamageGeneric);
    r.on_destroy.set(kDestroyPickup);
    // seg10:0x18b0(+0x22, +0x20, +0x2a, fan, class) before the size stores, which read the
    // class bytes +8/+9 it writes (hc refers to the row) [BYTES seg9:0x1c18-0x1c32]; then
    // seg10:0x533a(weapon) for a weapon above 0 with W(w)+0x0a != 0 [BYTES seg9:0x1c38-0x1c54]
    // (hazard_images.h).
    HazardEntry he = hazard_entry(w, k);
    const std::optional<std::int16_t> built =
        h.hazard_image ? h.hazard_image(w, hazard_image_request(e, w.classes)) : std::nullopt;
    const std::int16_t image_slot = built.value_or(he.image_slot());
    const std::int16_t gun_weapon = he.weapon();
    if (gun_weapon > 0 && missile_state(w).words.word(gun_weapon, ww::kKind) != 0 && h.hazard_weapon_image)
        h.hazard_weapon_image(gun_weapon);
    r.gap = sprite_side(hc.cell_gap, w.size);
    r.size = sprite_side(hc.cell_side, w.size);
    r.extent = shl16(hc.cell_side, 3);
    he.image_slot() = image_slot;  // [BYTES seg9:0x1cb3]
}

// The fire timing, the balls' life and the coin of a hazard's entry.
void draw_fire_timing(World& w, shell::Rng& rng, Pool8Entry& e) {
    if (e.at(HazardEntryLayout::kWeapon) == 1)
        e.at(HazardEntryLayout::kFireBase) = static_cast<int16_t>(mod16_or_zero(rng.rand(), 7) * 500 + 600);
    else
        e.at(HazardEntryLayout::kFireBase) = static_cast<int16_t>(mod16_or_zero(rng.rand(), 7) * 500 + 1200);
    e.at(HazardEntryLayout::kNextFire) = 0;
    e.at(HazardEntryLayout::kNextFire + 2) = 0;
    e.at(HazardEntryLayout::kFireRandom) = static_cast<int16_t>(mod16_or_zero(rng.rand(), mul16(add16(w.wave, 1), 200)) + 20);
    int16_t t = mul16(add16(w.wave, 5), 3);
    e.at(HazardEntryLayout::kBallLife) = 22 < t ? static_cast<int16_t>(22) : t;
    e.at(HazardEntryLayout::kCoin) = mod16_or_zero(rng.rand(), 2);
}

// The position moved from the hazard's centre to its corner, but for the race's two classes, and the
// hazards of a special place fixed.
void settle_hazard(World& w, ObjectRecord& r, Pool8Entry& e, int k) {
    if (e.at(HazardEntryLayout::kClass) != 4 && e.at(HazardEntryLayout::kClass) != 3) {
        r.x = sub16(r.x, idiv16(r.extent, 2));
        r.y = sub16(r.y, idiv16(r.extent, 2));
    }
    for (int q = 0; q < w.place_count; ++q) {
        if (in_place_range(place_at(w, q), k)) {
            r.fixed = 1;
            break;
        }
    }
}

// The hazards [BYTES seg9:0x10d4 seg9:0x18b8 seg9:0x18cc seg9:0x1aaf seg9:0x1be0].
void place_hazards(World& w, SetupHost& h, GatePlacement& s) {
    Pools& p = w.pools;
    for (int k = s.n_posts; k < p.in_use(kPoolGatePosts); ++k) {
        ObjectRecord& r = p.rec(kPoolGatePosts, k);
        Pool8Entry& e = w.pool8[static_cast<std::size_t>(k)];
        choose_hazard_position(w, h.rng, s, r, e, k);
        r.x = s.x;
        r.y = s.y;
        r.state = 0;
        r.gap = scaled_side(w, 5);
        r.fixed = 1;
        if (k < add16(s.n_posts, w.categories[2]))
            set_block_record(w, s, r, e, k);
        else
            set_gun_record(w, h, s, r, e, k);
        draw_fire_timing(w, h.rng, e);
        settle_hazard(w, r, e, k);
    }
}

// Icons at the special places [BYTES seg9:0x10d4].
void place_icons_at_places(World& w) {
    Pools& p = w.pools;
    int16_t slot = 0;
    for (int q = 0; q < w.place_count; ++q) {
        const SpecialPlace pl = place_at(w, q);
        const bool first = q == 0;
        if (first || (place_at(w, q - 1).x != pl.x && place_at(w, q - 1).y != pl.y)) {
            if (slot < p.records(kPoolIcons)) {
                ObjectRecord& o = p.rec(kPoolIcons, slot);
                o.fixed = 1;
                o.vy = 0;
                o.vx = o.vy;
                o.x = sub16(pl.x, 0x80);
                o.y = sub16(pl.y, 0x80);
            }
            slot = add16(slot, 1);
            w.budget_spent = add16(w.budget_spent, mul16(add16(sub16(pl.end, pl.first), 5), 2));
        }
    }
}

// A race's icons stand in one row over its course [BYTES seg9:0x1ef6-0x1f90].
void line_up_race_icons(World& w) {
    Pools& p = w.pools;
    const int16_t y0 = placed_course(w).line_top;
    const int16_t x0 = p.rec(kPoolGateCentres, 0).x;
    const int16_t n = p.in_use(kPoolIcons);
    for (int k = 0; k < n; ++k) {
        ObjectRecord& o = p.rec(kPoolIcons, k);
        o.fixed = 1;
        o.vy = 0;
        o.vx = 0;
        o.x = add16(mul16(lo16(idiv16(mul16(sub16(n, 1), 64), 2) - k * 64 - 16), 8), x0);
        o.y = sub16(y0, 0x168);
    }
}

// Byte +0x52 of a race's flags, the way the course turns there. The original works it out from the flags' places on the
// screen (race_course.h RaceCourse::turns) [BYTES seg9:0x2012-0x2149].
void mark_course_turns(World& w, const GatePlacement& s) {
    const RaceCourse& course = placed_course(w);
    for (int f = 0; f < course.flags && s.n_posts + f < w.pools.records(kPoolGatePosts); ++f)
        w.pools.rec(kPoolGatePosts, s.n_posts + f).course_turn = course.turns[static_cast<std::size_t>(f)];
}

// The directory's record keeps the gate count and the positions for a revisit; a race stores its
// course in place of the count.
void store_gates_and_hazards(World& w, GatePlacement& s) {
    Pools& p = w.pools;
    s.d.at(nav::kDirGates) = static_cast<std::uint8_t>(w.gates);
    if (w.kind == kRaceWave) s.d.at(nav::kDirGates) = static_cast<std::uint8_t>(-1 - w.race.course);
    for (int k = 0; k < p.in_use(kPoolGatePosts) && 4 * k + 3 < static_cast<int>(kDirRecordSize); ++k) {
        s.d.set_w(nav::kDirHazardX + 4 * k, p.rec(kPoolGatePosts, k).x);
        s.d.set_w(nav::kDirHazardY + 4 * k, p.rec(kPoolGatePosts, k).y);
    }
}

}  // namespace

void place_gates(World& w, SetupHost& h) {
    // seg9:0x10d4 [BYTES seg9:0x10d4 seg9:0x11e7 seg9:0x1218 seg9:0x18b8 seg9:0x18cc seg9:0x1aaf
    // seg9:0x1be0]
    GatePlacement s{directory_view(w)};
    s.n_posts = mul16(w.gates, 2);
    place_gate_posts(w, h.rng, s);
    // seg9:0x4896 (places.h). Its view-origin copies DGROUP:0x240c / 0x2410 are not handed to
    // the view: seg8:0x0 rewrites them at the wave's first frame and no reader before it is
    // known [OPEN s6-places.md "Later stages" S3].
    if (w.added != 0 && w.kind != kRaceWave) (void)make_special_places(w, h.rng);  // [BYTES seg9:0x1655-0x1664]
    place_hazards(w, h, s);
    // seg10:0x1dd8, the image cache's eviction, after the hazard loop [BYTES seg9:0x1e54]
    // (hazard_images.h).
    if (h.evict_hazard_images) h.evict_hazard_images(w);
    place_icons_at_places(w);
    if (w.kind == kRaceWave && w.pools.in_use(kPoolIcons) != 0) line_up_race_icons(w);
    store_gates_and_hazards(w, s);
    if (w.kind == kRaceWave) mark_course_turns(w, s);  // seg9:0x2012 [BYTES seg9:0x1ffb-0x2003]
}

void ship_setup_minimal(World& w) {
    w.last_ship = 0;
    w.player = 0;
    w.pools.resize(kPoolShips, 1);
    w.pools.set_in_use(kPoolShips, 1);
    ObjectRecord& r = w.pools.rec(kPoolShips, 0);
    r.frame = 0;  // seg14:0x15fa: heading 0 [BYTES seg14:0x15fa]
}

ShipCellRaw ship_cell_raw(int16_t body_height) {
    // [bp-0xc] = 5 when ordinal 5's result has bit 0 set, else 6 [BYTES seg14:0x12e0-0x12f0]
    return ShipCellRaw{body_height, static_cast<int16_t>((body_height & 1) != 0 ? 5 : 6)};
}

void ship_cell_sizes(ObjectRecord& o, ShipCellRaw raw, int16_t size) {
    int16_t side = raw.side;  // [bp-0x24] from +0x22 [BYTES seg14:0xb97 seg14:0xb9b]
    int16_t gap = raw.gap;    // [bp-0x88] from +0x24 [BYTES seg14:0xbad seg14:0xbb1]
    if (size == 0 && (side & 1) != 0) {  // [BYTES seg14:0xbb5-0xbc5]
        side = add16(side, 1);
        gap = 4;
    }
    o.size = sar16(shl16(side, size), 1);  // [BYTES seg14:0xbcb-0xbe5]
    o.gap = sar16(shl16(gap, size), 1);    // [BYTES seg14:0xbf8-0xc04]
    o.extent = shl16(side, 3);             // [BYTES seg14:0xc2a-0xc30]
}

void place(World& w, SetupHost& h) {
    // seg9:0x6624 [BYTES seg9:0x6624 seg9:0x6633 seg9:0x663c]
    if (w.placed != 0) return;
    w.placed = 1;
    // The status dialog 0x65 (CreateDialog) while the state is not 3 is the renderer's [DESIGN].
    Pools& p = w.pools;
    w.frames = 0;
    w.burst_count = 0x65;
    // Every allocated pool-6 record: entry age DGROUP:0x66ec + 0x1c·i = 0x191 and `state` 1
    // [BYTES seg9:0x669c seg9:0x66a0 seg9:0x66ae seg9:0x66b7] (verified claim 72).
    for (int i = 0; i < p.allocated(6); ++i) {
        p.missile(i).age = 0x191;
        p.rec(6, i).state = 1;
    }
    for (int i = 0; i < p.allocated(10); ++i) p.rec(10, i).state = 1;
    // The link slots DGROUP:0x65cc + 0x20 k, k < DGROUP:0x9300: both ends' pools -1
    // [BYTES seg9:0x66ce seg9:0x66dd seg9:0x66e1].
    for (int k = 0; k < p.allocated(10) && k < kLinkSlots; ++k) {
        w.links[static_cast<std::size_t>(k)].pool_a = -1;
        w.links[static_cast<std::size_t>(k)].pool_b = -1;
    }
    w.entry_effect_pools.fill(-1);
    w.smoke_count = 0;
    w.effect_count = 0;
    // The nine shot slots DGROUP:0x6098: +0x74 = 50, +0x76 = -1 (shots.h) [BYTES seg9:0x6624].
    place_shot_slots(shot_state(w));
    clear_effects(w.effects);
    smoke_place(w.smoke);  // the smoke counters DGROUP:0x58cc + 0x14·k = -1 [BYTES seg9:0x6747-0x675d]
    // E(r)+0 = -1 and `state` 1 for every allocated pool-5 record (fuel_balls.h) [BYTES
    // seg9:0x677b-0x67af].
    pool5_wave_start(p, w.roles.pool5, pool5_tables(w));
    for (World::Particle& q : w.particles) {
        q.age = 0;
        q.x = -100;
        q.y = -100;
    }
    w.amb_state = 10;
    // The beam brush index DGROUP:0x9492 and its step DGROUP:0x9494 [BYTES
    // seg9:0x67f4 seg9:0x67f7 seg9:0x67fa].
    w.beam_step = 1;
    w.beam_index = 1;
    for (int i = 0; i < p.in_use(kPoolRocks); ++i) place_rock(w, h.rng, i);  // [BYTES seg9:0x6807]
    for (int i = 0; i < p.in_use(kPool9); ++i) place_pool9(w, h.rng, i);     // [BYTES seg9:0x6822]
    w.tank_mover_on = 1;
    for (int i = 0; i < p.in_use(kPool4); ++i) place_pool4(w, h.rng, i);     // [BYTES seg9:0x6843]
    place_gates(w, h);                                                         // [BYTES seg9:0x6854]
    w.clock = setup_now(h);                                               // [BYTES seg9:0x6859]
    p.set_in_use(7, 0);
    ambulance_placement(ambulance_state(w));  // DGROUP:0x9e5b, 0x9e4b, 0x9e45 = 0 [BYTES seg9:0x6865-0x686d]
    w.amb_state = 10;
    p.rec(7, 0).state = 1;  // the ambulance, DGROUP:0x1e14 [BYTES seg9:0x6876 seg9:0x687a] (claim 71)
    // seg14:0x3eda, seg14:0x0(-1), seg14:0x4074 [BYTES seg9:0x685e seg9:0x6883 seg9:0x688a seg9:0x6890]
    if (h.ship_setup)
        h.ship_setup(w);
    else
        ship_setup_minimal(w);
    w.entry_pending = 1;
    for (int q = 0; q < kStartupPools; ++q) {  // [BYTES seg9:0x6624]
        for (int i = 0; i < p.allocated(q) && i < p.records(q); ++i) {
            ObjectRecord& r = p.rec(q, i);
            r.src_y = r.gap;
            r.vanish_state = 0;
            r.owner_pool = -1;
            r.held_pool = -1;
        }
    }
    // seg9:0x6db0 (every ship's fuel to its design tank) only in a race, and three of its sounds loaded ahead of their
    // use. Every other wave keeps the roster's fuel (roster.h ship_from_roster) [BYTES seg9:0x6901-0x6939].
    if (w.kind == kRaceWave) {
        refuel_all(w);
        for (const int id : kRaceSoundsAhead)
            if (h.preload_sound) h.preload_sound(id);
    }
    w.defender_launch_due = w.clock + 10000;
    // `sub eax, eax; mov dword [0x6da8], eax`: the re-entry deadline cleared at every placement,
    // so a watch store of the tick (player_tick.cpp reentry_watch) whose step 20 has not run
    // when a wave ends does not reach the next wave [BYTES seg9:0x694a-0x694d].
    // The frame's FrameGlobals::reentry_due takes it at the next sync
    // (flight_hooks.cpp, ambulance.cpp).
    ambulance_state(w).reentry_due = 0;
    // seg11:0xae94 and seg11:0x2f8c (the weapon picture) run only for wave 1 or a restored game;
    // the program runs them at the wave start (src/hud/wave_win32.cpp) [BYTES seg9:0x6951
    // seg9:0x6958 seg9:0x695c seg9:0x695e seg9:0x6963].
    w.picture_due = w.restored != 0 ? PictureDue::kRestored : w.wave == 1 ? PictureDue::kFirstWave
                                                                          : PictureDue::kNone;
    // DGROUP:0x8e2c = 0 [BYTES seg9:0x6968-0x696b] (World::pilot, callin.h) and DGROUP:0x9378 =
    // PlayMode [BYTES seg9:0x6987-0x698a] (shift.h ShiftWords::saved_mode).
    w.pilot.callin_frame = 0;
    shift_words(w).saved_mode = w.play_mode;
    // DGROUP:0x92e4 holds for the set-up alone: the wave of a restored game plays by the rules of
    // every other [BYTES seg9:0x698d-0x698f].
    w.restored = 0;
    log_setup(h, "world: placement seg9:0x6624 wave " + std::to_string(w.wave) + ", gate 0 at (" +
                     std::to_string(p.rec(kPoolGatePosts, 0).x) + ", " + std::to_string(p.rec(kPoolGatePosts, 0).y) +
                     "), " + std::to_string(p.in_use(kPoolRocks)) + " rocks");
}

}  // namespace is::world
