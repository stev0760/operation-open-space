// The wave set-up's record templates seg10:0xb94 (setup.h, docs/re/world.md "Wave set-up").
// Portable.
#include "base/arith16.h"
#include "world/records.h"
#include "world/setup_internal.h"

namespace is::world {

// (side << Size) >> 1 [BYTES seg10:0xbbd].
int16_t scaled_side(const World& w, int c) { return sprite_side(static_cast<int16_t>(c), w.size); }

namespace {

// Pool 0, the icons [BYTES seg10:0xbe5 seg10:0xc34].
void template_icons(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(0); ++i) {
        ObjectRecord& r = p.rec(0, i);
        r.size = scaled_side(w, 32);
        r.extent = 256;
        r.gap = scaled_side(w, 6);
        r.frame = static_cast<int16_t>(i);
        r.mass = 160;
        r.hit_sound = 0x12;
        r.radar_brush = 2;
        r.radar_draw.set(kRadarDot);
        r.on_damage.set(kDamageIcon);
        r.capturable = 1;
    }
}

// Pool 1, the icon fragments.
void template_icon_fragments(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(1); ++i) {
        ObjectRecord& r = p.rec(1, i);
        r.size = scaled_side(w, 20);
        r.gap = scaled_side(w, 6);
        r.extent = 160;
        r.mass = 60;
        r.hit_sound = 0x12;
        r.radar_color.set(0x00808000);
        r.max_damage = 14;
        r.damage = 0;
        r.state = 1;
        r.x = -1000;
        r.y = -1000;
        r.on_destroy.set(kDestroyPickup);
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamageGeneric);
        r.capturable = 0;
        r.blast_size = 1;
    }
}

// Pool 2, the defenders.
void template_defenders(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(2); ++i) {
        ObjectRecord& r = p.rec(2, i);
        r.size = scaled_side(w, 14);
        r.gap = scaled_side(w, 2);
        r.extent = 104;
        r.mass = 55;
        r.blast_size = 0;
        r.hit_sound = 7;
        r.flame = 4;
        r.radar_color.set(0x0000ffff);
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamagePool2);
        r.capturable = 0;
    }
}

// Pool 3, the rocks: the big ones first, then the small ones.
void template_rocks(World& w) {
    Pools& p = w.pools;
    const int16_t rocks = p.allocated(kPoolRocks);
    for (int i = 0; i < rocks && i < p.records(kPoolRocks); ++i) {
        ObjectRecord& r = p.rec(kPoolRocks, i);
        if (i < sub16(rocks, w.small_rocks)) {  // big rocks
            r.size = scaled_side(w, 44);
            r.extent = 344;
            r.mass = 1400;
            r.radar_draw.set(kRadarBig);
            r.max_damage = 60;
            r.gap = scaled_side(w, 4);
        } else {  // small rocks
            r.size = scaled_side(w, 22);
            r.extent = 168;
            r.mass = 350;
            r.radar_draw.set(kRadarSmall);
            r.max_damage = 200;
            r.gap = scaled_side(w, 4);
            if (w.size == 2) r.gap = 4;
            if (w.size == 1 && w.small_rocks_aliased != 0) r.gap = 2;
            if (w.size == 0 && w.small_rocks_aliased != 0) r.gap = 1;
        }
        r.blast_size = 9;
        r.hit_sound = 8;
        r.radar_brush = 4;
        r.radar_color.set(0x00c0c0c0);
        r.on_damage.set(kDamageRock);
        r.capturable = 0;
        r.fixed = 0;
    }
}

// Pool 4, the fuel tanks, their size by the meal.
void template_fuel_tanks(World& w) {
    Pools& p = w.pools;
    const int16_t c4 = w.meal == 0 ? 36 : 30, g4 = w.meal == 0 ? 6 : 4;
    for (int i = 0; i < p.allocated(kPool4); ++i) {
        ObjectRecord& r = p.rec(kPool4, i);
        r.size = scaled_side(w, c4);
        r.extent = shl16(c4, 3);
        r.gap = scaled_side(w, g4);
        r.mass = 110;
        r.hit_sound = 0x1e;
        r.radar_color.set(0x000000ff);
        r.blast_size = 10;
        r.radar_brush = 5;
        r.radar_draw.set(kRadarBig);
        r.on_damage.set(kDamagePool4);
        r.capturable = 1;
        r.fixed = 0;
    }
}

// Pool 5, the fuel balls.
void template_fuel_balls(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(5); ++i) {
        ObjectRecord& r = p.rec(5, i);
        r.mass = 120;
        r.hit_sound = 100;
        r.radar_color.set(0x000000ff);
        r.radar_draw.set(kRadarSmall);
        // seg7:0x570a, pool 5's handler [BYTES seg10:0x1056 seg10:0x105a] (M4 s2 MISSILE).
        r.on_damage.set(kDamagePool5);
        r.capturable = 0;
        r.fixed = 0;
    }
}

// Pool 6, the missiles, every allocated record (DGROUP:0x1e10, bound DGROUP:0x92f8) [BYTES
// seg10:0x108a-0x1101] (s2-missile.md 6.1, verified claim 69; M4 s2 MISSILE).
void template_missiles(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(6); ++i) {
        ObjectRecord& r = p.rec(6, i);
        r.mass = 20;
        r.hit_sound = 6;
        r.radar_color.set(0x00007f00);
        r.max_damage = -1;
        r.blast_size = 5;
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamageGeneric);
        r.capturable = 0;
        r.fixed = 0;
    }
}

// Pool 7, record 0 (DGROUP:0x1e14), the ambulance [BYTES seg10:0x1103-0x11ac] (verified claim 70;
// M4 s2 MISSILE).
void template_ambulance(World& w) {
    Pools& p = w.pools;
    ObjectRecord& r = p.rec(7, 0);
    r.size = scaled_side(w, 40);
    r.extent = 320;
    r.gap = scaled_side(w, 6);
    r.mass = 800;
    r.hit_sound = 8;
    r.state = 1;
    r.max_damage = 800;
    r.radar_brush = 1;
    r.blast_size = 7;
    r.on_destroy.set(kDestroyGeneric);
    r.radar_draw.set(kRadarShip);
    r.on_damage.set(kDamagePool7);
    r.capturable = 0;
    r.fixed = 0;
}

// Pool 8, the gate posts and the hazards.
void template_posts_and_hazards(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(kPoolGatePosts); ++i) {
        ObjectRecord& r = p.rec(kPoolGatePosts, i);
        r.vx = 0;
        r.vy = 0;
        r.capturable = 0;
    }
}

// Pool 9, the viruses.
void template_viruses(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(kPool9); ++i) {
        ObjectRecord& r = p.rec(kPool9, i);
        r.size = scaled_side(w, 38);
        r.extent = 296;
        r.gap = scaled_side(w, 4);
        r.mass = 360;
        r.state = 1;
        r.hit_sound = 0x12;
        r.radar_brush = 6;
        r.max_damage = 80;
        r.blast_size = 4;
        r.radar_draw.set(kRadarDot);
        r.on_damage.set(kDamageGeneric);
        r.on_destroy.set(kDestroyGeneric);
        r.capturable = 0;
        r.fixed = 0;
        r.flame = 7;
    }
}

// Pool 10, the hooks.
void template_hooks(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(10); ++i) {
        ObjectRecord& r = p.rec(10, i);
        r.size = scaled_side(w, 12);
        r.extent = 96;
        r.gap = scaled_side(w, 6);
        r.vx = 0;
        r.vy = 0;
        r.mass = 11;
        r.state = 1;
        r.hit_sound = 6;
        r.radar_brush = 4;
        r.radar_color.set(0x007f7f7f);
        r.max_damage = -1;
        r.blast_size = 0;
        r.on_destroy.set(kDestroyGeneric);
        r.radar_draw.set(kRadarSmall);
        r.on_damage.set(kDamageGeneric);
        r.capturable = 0;
        r.fixed = 0;
    }
}

// Pool 11, the pods.
void template_pods(World& w) {
    Pools& p = w.pools;
    for (int i = 0; i < p.allocated(11); ++i) {
        ObjectRecord& r = p.rec(11, i);
        r.gap = scaled_side(w, 4);
        r.mass = 101;
        r.state = 1;
        r.hit_sound = 0x12;
        r.radar_brush = 2;
        r.max_damage = 400;
        r.blast_size = 5;
        r.radar_draw.set(kRadarDot);
        r.on_damage.set(kDamageGeneric);
        r.on_destroy.set(kDestroyPool11);
        r.capturable = 1;
        r.fixed = 0;
    }
}

}  // namespace

void apply_templates(World& w) {
    // seg10:0xb94 [BYTES seg10:0xb94-0x145f]
    template_icons(w);
    template_icon_fragments(w);
    template_defenders(w);
    template_rocks(w);
    template_fuel_tanks(w);
    template_fuel_balls(w);
    template_missiles(w);
    template_ambulance(w);
    template_posts_and_hazards(w);
    template_viruses(w);
    template_hooks(w);
    template_pods(w);
    // DGROUP:0x2408 (dword) and DGROUP:0x238c = 0 [BYTES seg10:0x1450].
}

}  // namespace is::world
