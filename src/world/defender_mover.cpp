// owner: M5 stage 5 track MOVER. See defender_mover.h.
#include "world/defender_mover.h"

#include <cstddef>

#include "world/ambulance.h"  // newton_root, seg8:0x1290
#include "world/bounce.h"     // lmul32, ldiv32 (seg5:0x314, seg5:0x110)
#include "world/collide.h"
#include "world/flight.h"
#include "world/pilot.h"
#include "world/shots.h"

namespace is::world {

namespace {

constexpr int kPool = kPoolDefenders;  // pool 2, the far pointer DGROUP:0x1e00
constexpr int kPoolGates = 12;         // the gate posts' pool, the leaving target (12, 1)
constexpr int kLiteralShips = 0x0e;    // the literal 14 of seg8:0x853c, 0x85f3, 0x8dea, 0x8fda (pitfalls.md)

std::int32_t sext(std::int16_t v) { return v; }
// The two's-complement value of a 32-bit register.
std::int32_t lo32(std::uint32_t v) {
    return v < 0x80000000u ? static_cast<std::int32_t>(v) : -static_cast<std::int32_t>(~v) - 1;
}

// seg9:0x88dc's low word (labs, cdecl, the mover keeps AX) [BYTES seg9:0x88dc].
std::int16_t labs_lo(std::int16_t v) { return lo16(abs32(sext(v))); }

// seg8:0x1290(y·y + x·x, sext(lo16(|y|) + lo16(|x|))), the low word.
std::int16_t length16(std::int16_t x, std::int16_t y) {
    const std::int32_t n = lo32(static_cast<std::uint32_t>(lmul32(sext(y), sext(y))) +
                                static_cast<std::uint32_t>(lmul32(sext(x), sext(x))));  // 32-bit `add; adc`
    const std::int16_t g = add16(labs_lo(y), labs_lo(x));
    return lo16(newton_root(n, sext(g)));
}

// A record of a pool through the far pointer table DGROUP:0x1df8 + 4·pool: a pool outside the
// 21 or a record outside the storage reads a zeroed scratch record (collide.h obj)
// [DESIGN ADR 0016 decision 2].
ObjectRecord& object(World& w, int pool, int rec) { return obj(w, pool, rec); }

// The allocated count DGROUP:0x92ec + 2·pool; a pool outside the 21 reads 0 [DESIGN ADR 0016
// decision 2].
std::int16_t allocated_word(const World& w, int pool) {
    if (pool >= 0 && pool < kPoolCount) return w.pools.allocated(pool);
    static bool once = false;
    guard_todo(once, "the defender's target pool past the 21 allocated counts reads 0", "seg8:0x8f72");
    return 0;
}

// The icon word DGROUP:0x57aa + 0x23·rec (IconRecord::w02, the burning icon's word); a record
// past the eight reads 0 [DESIGN ADR 0016 decision 2].
std::int16_t icon_word_57aa(const World& w, int rec) {
    if (rec >= 0 && rec < kIconRecords) return w.icons[static_cast<std::size_t>(rec)].w02;
    static bool once = false;
    guard_todo(once, "a defender contact's icon record past the eight reads 0", "seg8:0x86b6");
    return 0;
}

// The heading table DGROUP:0x1050 + 4h (dx) and + 4h + 2 (dy); a heading outside 0 ... 15 reads
// 0 [DESIGN ADR 0016 decision 2].
std::int16_t heading_word(std::int16_t h, bool dy) {
    if (h >= 0 && h < 16) return dy ? heading_dy(h) : heading_dx(h);
    static bool once = false;
    guard_todo(once, "a defender shot's heading outside 0 ... 15 reads 0 from DGROUP:0x1050", "seg8:0x91f3");
    return 0;
}

// The draw of either path [BYTES seg8:0x8495-0x8511 seg8:0x88c8-0x8941]: the source cell from the
// heading and the row (16-bit `imul`), then the brush, seg8:0xb76 and the old brush.
void draw(DefenderMoverCtx& c, int k, std::int16_t gutter, std::int16_t cell) {
    const Defender& E = c.t.at(k);
    ObjectRecord& d = c.w.pools.rec(kPool, k);
    const std::int16_t pitch = add16(gutter, cell);
    d.src_x = add16(mul16(d.frame, pitch), gutter);  // +0x10 [BYTES seg8:0x84cc-0x84d7 seg8:0x88f4-0x8906]
    d.src_y = add16(mul16(E.row, pitch), gutter);    // +0x12 [BYTES seg8:0x84db-0x84ec seg8:0x890f-0x891e]
    int brush = add16(E.state, c.fx.dg_b6a);         // DGROUP:0x576c[state + DGROUP:0xb6a] [BYTES seg8:0x84a2-0x84ac]
    if (brush < 0 || brush >= kDefenderBrushes) {
        static bool once = false;
        guard_todo(once, "a defender's brush index past the 20 of DGROUP:0x576c selects nothing", "seg8:0x84ac");
        brush = -1;  // [DESIGN ADR 0016 decision 2]
    }
    if (c.links.draw)
        c.links.draw(k, brush);
    else
        draw_defender(c.u, c.fx, k, brush);
}

// The contact sites [BYTES seg8:0x864b-0x86cf seg8:0x8e2d-0x8ea9] (defenders.md 3.10): DGROUP:0x943a
// = 2, DGROUP:0x943c = k, seg8:0x50aa(0x200 | k); on a pair the response seg8:0x546c(hit, &vx,
// &vy, `size` + 2, mass) and the dispatcher with the defender as the target (2, k). Site 1
// (path H) passes the record's `mass` and dispatches the amount for any pool, then 180 to a
// burning icon; site 2 (path O) passes the literal 55 and dispatches the amount only for a pool
// other than 0, and for pool 0 only the 180 of a burning icon.
void contact(DefenderMoverCtx& c, int k, int site) {
    c.u.f.dg_943a = static_cast<std::int16_t>(kPool);  // [BYTES seg8:0x864b seg8:0x8e2d]
    c.u.f.dg_943c = static_cast<std::int16_t>(k);      // [BYTES seg8:0x8654 seg8:0x8e36]
    const std::uint16_t hit = c.u.host.collide(pool_rec(kPool, k));  // seg8:0x50aa
    if (hit == 0xffffu) return;
    CollideCtx x = frame_collide_ctx(c.u, c.w);
    std::int16_t a = 0;
    {
        ObjectRecord& d = c.w.pools.rec(kPool, k);
        const std::int16_t mass = site == 1 ? d.mass : kDefenderContactMass;  // +0x44 or 0x37
        // `size` + 2, not `extent` (pitfalls.md) [BYTES seg8:0x867a-0x867f seg8:0x8e60-0x8e65]
        a = respond(x, mass, add16(d.size, 2), &d.vy, &d.vx, hit);
    }
    const int hp = hit >> 8, hr = hit & 0xff;
    if (site == 1) {
        dispatch(x, kPool, k, hp, hr, a);  // cdecl, the result dropped [BYTES seg8:0x868a-0x86aa]
        if (hp == 0 && icon_word_57aa(c.w, hr) != 0)
            dispatch(x, kPool, k, 0, hr, kDefenderBurnAmount);  // [BYTES seg8:0x86ad-0x86cc]
        return;
    }
    if (hp == 0) {
        if (icon_word_57aa(c.w, hr) != 0) dispatch(x, kPool, k, 0, hr, kDefenderBurnAmount);  // [BYTES seg8:0x8e71-0x8e8a]
        return;
    }
    dispatch(x, kPool, k, hp, hr, a);  // [BYTES seg8:0x8e8c-0x8ea9]
}

// The spin of either path [BYTES seg8:0x844e-0x847e seg8:0x8d22-0x8d52]: while the dword spin
// deadline is above now (unsigned), `heading` + 1, above 15 (signed) back to 0.
void spin(ObjectRecord& d, const Defender& E, std::uint32_t now) {
    if (!(E.spin_until > now)) return;
    d.frame = add16(d.frame, 1);
    if (d.frame > 15) d.frame = 0;
}

void target_change(DefenderMoverCtx& c, int k, int s, int pool, int rec) {
    if (c.links.target_change) {
        c.links.target_change(k, s, pool, rec);
        return;
    }
    defender_target_change(c.t, k, s, pool, rec);  // defenders.h, seg8:0x9028 [BYTES seg8:0x8623]
}

// Path O, the entry states 0, 5 and 10 [BYTES seg8:0x86db-0x8ebe] (defenders.md 3.3).
void path_o(DefenderMoverCtx& c, int k, std::int16_t gutter, std::int16_t cell) {
    World& w = c.w;
    const std::uint32_t now = c.u.flight.g.now;
    // 1. The owner out of play: state 15 and the gate (12, 1); the homing flag is kept and the
    // rest of path O still runs [BYTES seg8:0x86db-0x8704].
    {
        Defender& E = c.t.at(k);
        if (object(w, E.owner_pool, E.owner_rec).state != 0) {
            E.state = 15;
            E.target_pool = kPoolGates;
            E.target_rec = 1;
        }
    }
    // 2. The reversal, once dword DGROUP:0x57a0 is non-zero and below now [BYTES seg8:0x870d-0x8801].
    if (c.t.reverse_at != 0 && c.t.reverse_at < now) {
        const Defender& E = c.t.at(k);
        const ObjectRecord& o = object(w, E.owner_pool, E.owner_rec);
        ObjectRecord& d = w.pools.rec(kPool, k);
        if (orbit_reverses(E.ox, E.oy, d.vx, d.vy, o.vx, o.vy)) {
            d.vx = sub16(0, d.vx);  // [BYTES seg8:0x87f1-0x87f9]
            d.vy = sub16(0, d.vy);  // [BYTES seg8:0x8801]
        }
    }
    // 3. The pin to the owner, each axis wrapped once by DGROUP:0x5a0 << 3 (signed compares)
    // [BYTES seg8:0x8805-0x88b5].
    {
        const Defender& E = c.t.at(k);
        const ObjectRecord& o = object(w, E.owner_pool, E.owner_rec);
        const std::int16_t ox = o.x, oy = o.y;
        ObjectRecord& d = w.pools.rec(kPool, k);
        const std::int16_t span = shl16(kWorldCells, 3);  // DGROUP:0x5a0 << 3, DGROUP:0x5a2 << 3
        d.x = add16(ox, E.ox);
        d.y = add16(oy, E.oy);
        if (d.x < 0) d.x = add16(d.x, span);
        if (d.x > span) d.x = sub16(d.x, span);
        if (d.y < 0) d.y = add16(d.y, span);
        if (d.y > span) d.y = sub16(d.y, span);
    }
    // 4. The draw on screen [BYTES seg8:0x88b9-0x8941].
    if (w.pools.rec(kPool, k).on_screen != 0) draw(c, k, gutter, cell);
    // 5. The new offset: the velocity before this frame's pull plus the offset [BYTES seg8:0x8943-0x8966].
    {
        const Defender& E = c.t.at(k);
        const ObjectRecord& d = w.pools.rec(kPool, k);
        c.s.next_ox = add16(d.vx, E.ox);
        c.s.next_oy = add16(d.vy, E.oy);
    }
    // 6. The pull when DGROUP:0x1874 = 0 or on screen, and the spin deadline below now; else the
    // spin [BYTES seg8:0x8969-0x8992 seg8:0x8d22-0x8d52].
    {
        const Defender& E = c.t.at(k);
        ObjectRecord& d = w.pools.rec(kPool, k);
        const bool force_frame = c.s.step5 == 0 || d.on_screen != 0;
        if (force_frame && E.spin_until < now) {
            const ObjectRecord& o = object(w, E.owner_pool, E.owner_rec);
            OrbitIn in;
            in.ox = E.ox;
            in.oy = E.oy;
            in.vx = d.vx;
            in.vy = d.vy;
            in.owner_vx = o.vx;
            in.owner_vy = o.vy;
            in.gain = E.gain;
            in.on_screen = d.on_screen != 0;
            const OrbitOut out = orbit_pull(in);
            if (out.zero_d) {
                static bool once = false;
                guard_todo(once, "a defender's orbit distance of 0 skips the pull (a divide fault)", "seg8:0x8a43");
            }
            d.vx = out.vx;
            d.vy = out.vy;
        } else {
            spin(d, E, now);
        }
    }
    // 7. seg8:0x1b54(0x200 | k, 1) [BYTES seg8:0x8d58-0x8d62].
    integrate(c.u.flight, 1, pool_rec(kPool, k));
    // 8. The dead word E+0x0e: 100 when the offset x and the new vx have one sign, else 50
    // [BYTES seg8:0x8d67-0x8dab].
    {
        Defender& E = c.t.at(k);
        const std::int16_t vx = w.pools.rec(kPool, k).vx;
        E.w0e = ((E.ox < 0 && vx < 0) || (E.ox > 0 && vx > 0)) ? 100 : 50;
    }
    // 9. State 10 and above, on or off screen: the shot and the escalation to 15 on a steering
    // frame inside the DGROUP:0xb6a = 4 step [BYTES seg8:0x8db1-0x8e18].
    if (c.t.at(k).state >= 10) {
        const bool tick = c.fx.dg_b6a == 4 && c.s.steer != 0;
        if (tick) defender_shot(c, k);  // seg8:0x90fa(k) [BYTES seg8:0x8dca-0x8dce]
        if (tick && w.wave > 4) {       // `jle` [BYTES seg8:0x8ddf-0x8de4]
            Defender& E = c.t.at(k);
            if (E.target_pool == kLiteralShips) {
                const ShipRecord& t = ship_at(w, E.target_rec);
                if (ship_w(t, pw::kGoalPool) == E.owner_pool && ship_w(t, pw::kGoalRec) == E.owner_rec &&
                    ship_w(t, pw::kGoalAct) == 1) {
                    E.state = 15;  // [BYTES seg8:0x8e12]
                    E.w0e = 50;    // [BYTES seg8:0x8e18]
                }
            }
        }
    }
    // 10. Contact site 2 on screen [BYTES seg8:0x8e1e-0x8ea9].
    if (w.pools.rec(kPool, k).on_screen != 0) contact(c, k, 2);
    // 11. The offset of step 5 [BYTES seg8:0x8eac-0x8eba].
    Defender& E = c.t.at(k);
    E.ox = c.s.next_ox;
    E.oy = c.s.next_oy;
}

// Path H, state 15 [BYTES seg8:0x8f68-0x9000 seg8:0x8300-0x86cf] (defenders.md 3.4, 3.9).
void path_h(DefenderMoverCtx& c, int k, std::int16_t gutter, std::int16_t cell) {
    World& w = c.w;
    const std::uint32_t now = c.u.flight.g.now;
    // The target's validity: a record above the target pool's allocated count (`jge` passes
    // equality), then a target object out of play, goes to the gate (12, 1)
    // [BYTES seg8:0x8f68-0x8fb0].
    {
        Defender& E = c.t.at(k);
        if (!(allocated_word(w, E.target_pool) >= E.target_rec)) {
            w.pools.bad_index_count = add16(w.pools.bad_index_count, 1);  // DGROUP:0x9498
            E.target_pool = kPoolGates;
            E.target_rec = 1;
        }
        if (object(w, E.target_pool, E.target_rec).state != 0) {
            E.target_pool = kPoolGates;
            E.target_rec = 1;
        }
    }
    // The steering on a steering frame with the spin deadline below now, else the spin
    // [BYTES seg8:0x8fb4-0x8fd6].
    {
        Defender& E = c.t.at(k);
        if (c.s.steer == 0 || !(E.spin_until < now)) {
            spin(w.pools.rec(kPool, k), E, now);
        } else {
            // The aim: a cloaked ship's ghost point +0x14a/+0x14c for the literal pool 14, else the
            // target object [BYTES seg8:0x8fda-0x9000 seg8:0x8300-0x8321].
            std::int16_t ax = 0, ay = 0;
            bool ghost = false;
            if (E.target_pool == kLiteralShips) {
                const ShipRecord& t = ship_at(w, E.target_rec);
                if (ship_b(t, pw::kCloaked) != 0) {
                    ax = ship_w(t, pw::kGuessX);
                    ay = ship_w(t, pw::kGuessY);
                    ghost = true;
                }
            }
            if (!ghost) {
                const ObjectRecord& t = object(w, E.target_pool, E.target_rec);
                ax = t.x;
                ay = t.y;
            }
            // seg8:0x285a(&dx, &dy, defender, aim): dx, dy = aim - defender in cells; d < 4 -> 4
            // (the second call for d >= 4 repeats the first); d = 0 -> 1 cannot follow
            // [BYTES seg8:0x8325-0x837b].
            ObjectRecord& d = w.pools.rec(kPool, k);
            std::int16_t dx = 0, dy = 0;
            std::int16_t dist = distance_cells(ax, ay, d.x, d.y, dx, dy);
            if (dist < kDefenderAimFloor) dist = kDefenderAimFloor;
            if (E.homing == 0) {
                // -100·dx / d and -100·dy / d into [bp-6] / [bp-4], which nothing reads; the flag
                // only [BYTES seg8:0x8386-0x83ab].
                if (dist > kDefenderHomeRange) E.homing = 1;
            } else {
                const HomeOut h = home_step(dx, dy, dist, d.vx, d.vy);
                d.vx = h.vx;
                d.vy = h.vy;
                d.frame = h.heading;
            }
        }
    }
    // The tail seg8:0x8484. a. The draw and the shot on screen [BYTES seg8:0x8484-0x8523].
    if (w.pools.rec(kPool, k).on_screen != 0) {
        draw(c, k, gutter, cell);
        if (c.fx.dg_b6a == 4 && c.s.steer != 0) defender_shot(c, k);
    }
    // b. The return to state 10 of an icon's defender, rand() drawn first [BYTES seg8:0x8526-0x85eb].
    if (c.fx.dg_b6a == 4 && c.s.steer != 0 && c.t.at(k).target_pool == kLiteralShips) {
        const int r = c.u.flight.rng.rand() % 6;  // seg5:0xdc, `cwd; idiv 6`, the remainder
        Defender& E = c.t.at(k);
        if (r == 1 && E.owner_pool == 0) {
            const ObjectRecord& icon = object(w, 0, E.owner_rec);  // DGROUP:0x1df8 + 4·0
            if (icon.state == 0) {
                const ShipRecord& t = ship_at(w, E.target_rec);
                if (!(ship_w(t, pw::kGoalPool) == E.owner_pool && ship_w(t, pw::kGoalRec) == E.owner_rec)) {
                    const ObjectRecord& d = w.pools.rec(kPool, k);
                    E.state = 10;                    // [BYTES seg8:0x8593]
                    E.ox = sub16(d.x, icon.x);       // -(icon x - x) [BYTES seg8:0x85b5-0x85c9]
                    E.oy = sub16(d.y, icon.y);       // [BYTES seg8:0x85cd-0x85eb]
                }
            }
        }
    }
    // c. A ship owner out of play while alive: seg8:0x9028(k, 15, 12, 1), which returns at once
    // for an entry of a ship in state 15 [BYTES seg8:0x85ef-0x8626].
    {
        const Defender& E = c.t.at(k);
        if (E.owner_pool == kLiteralShips && object(w, kLiteralShips, E.owner_rec).state != 0 &&
            ship_b(ship_at(w, E.owner_rec), pw::kAlive) != 0)
            target_change(c, k, 15, kPoolGates, 1);
    }
    // d. seg8:0x1b54(0x200 | k, 1) [BYTES seg8:0x8629-0x8635].
    integrate(c.u.flight, 1, pool_rec(kPool, k));
    // e. Contact site 1 on screen [BYTES seg8:0x863a-0x86cf].
    if (w.pools.rec(kPool, k).on_screen != 0) contact(c, k, 1);
}

}  // namespace

DefenderMoverState& defender_mover_state() {
    static DefenderMoverState s;
    return s;
}

DefenderMoverLinks& defender_mover_links() {
    static DefenderMoverLinks l;
    return l;
}

std::int16_t orbit_distance(std::int16_t ox, std::int16_t oy) {
    // a = -ox, b = -oy (16-bit `neg`, `cdq`) [BYTES seg8:0x89a4-0x89b5]
    return length16(sub16(0, ox), sub16(0, oy));
}

std::int16_t orbit_length(std::int16_t x, std::int16_t y) { return length16(x, y); }

bool orbit_reverses(std::int16_t ox, std::int16_t oy, std::int16_t vx, std::int16_t vy,
                    std::int16_t owner_vx, std::int16_t owner_vy) {
    const std::int32_t rvx = sext(sub16(vx, owner_vx));  // [BYTES seg8:0x8777-0x8787]
    const std::int32_t rvy = sext(sub16(vy, owner_vy));  // [BYTES seg8:0x87ab-0x87b6]
    // rvy·ox (`imul ecx`) - rvx·oy (seg5:0x314), 32-bit [BYTES seg8:0x87b9-0x87df]
    const std::uint32_t c = static_cast<std::uint32_t>(lmul32(rvy, sext(ox))) -
                            static_cast<std::uint32_t>(lmul32(rvx, sext(oy)));
    const std::int32_t cs = lo32(c);
    return cs > 0;  // `jl` on the high word, then a non-zero low word [BYTES seg8:0x87e7-0x87ef]
}

OrbitOut orbit_pull(const OrbitIn& in) {
    OrbitOut out;
    out.vx = in.vx;
    out.vy = in.vy;
    const std::int32_t a = sext(sub16(0, in.ox));  // [bp-0x12]
    const std::int32_t b = sext(sub16(0, in.oy));  // [bp-0x16]
    out.d = orbit_distance(in.ox, in.oy);           // [bp-0x28] [BYTES seg8:0x89fb]
    const std::int32_t G = sext(in.gain);           // [BYTES seg8:0x8a21 seg8:0x8a8a]
    const std::int32_t d = sext(out.d);
    if (d == 0) {
        out.zero_d = true;  // [DESIGN ADR 0016 decision 4]
    } else if (!in.on_screen) {
        // lo16((G·a << 2) / d), the shift on the 32-bit product [BYTES seg8:0x8a36-0x8a74]
        const std::int32_t ga = lo32(static_cast<std::uint32_t>(lmul32(G, a)) << 2);
        const std::int32_t gb = lo32(static_cast<std::uint32_t>(lmul32(G, b)) << 2);
        out.vx = add16(out.vx, lo16(ldiv32(ga, d)));
        out.vy = add16(out.vy, lo16(ldiv32(gb, d)));
    } else {
        // lo16((G·a) / d) [BYTES seg8:0x8a98-0x8ad6]
        out.vx = add16(out.vx, lo16(ldiv32(lmul32(G, a), d)));
        out.vy = add16(out.vy, lo16(ldiv32(lmul32(G, b), d)));
    }
    // The tangent rule [BYTES seg8:0x8af4-0x8cc8].
    if (out.d < kDefenderTangentRange && in.on_screen) {
        const std::int32_t ox = sext(in.ox), oy = sext(in.oy);
        const std::int16_t rvx16 = sub16(out.vx, in.owner_vx);  // the new velocity [BYTES seg8:0x8b46-0x8b57]
        const std::int16_t rvy16 = sub16(out.vy, in.owner_vy);  // [BYTES seg8:0x8b6b-0x8b72]
        // ox·rvx + oy·rvy, two seg5:0x314 products, 32-bit [BYTES seg8:0x8b78-0x8b98]
        const std::int32_t dot = lo32(static_cast<std::uint32_t>(lmul32(ox, sext(rvx16))) +
                                      static_cast<std::uint32_t>(lmul32(oy, sext(rvy16))));
        if (dot < 0) {  // `jl` on the high word [BYTES seg8:0x8ba0-0x8ba2]
            std::int16_t rO = orbit_length(in.ox, in.oy);  // [BYTES seg8:0x8ba7-0x8bef]
            std::int16_t rV = orbit_length(rvx16, rvy16);   // [BYTES seg8:0x8bf2-0x8c3a]
            if (rV == 0) rV = 1;                             // [BYTES seg8:0x8c3d-0x8c41]
            if (rO == 0) rO = 1;                             // [BYTES seg8:0x8c46-0x8c4c]
            // (dot·100) / (rO·rV), `imul ecx` twice, `cdq; idiv ecx` [BYTES seg8:0x8c51-0x8c7f]
            const std::int32_t q = ldiv32(lmul32(dot, kDefenderTangentSpeed), lmul32(sext(rO), sext(rV)));
            if (q < kDefenderTangentCos) {  // `jge` skips [BYTES seg8:0x8c82-0x8c88]
                out.vx = lo16(ldiv32(lmul32(oy, kDefenderTangentSpeed), sext(rO)));   // [BYTES seg8:0x8c8a-0x8caa]
                out.vy = lo16(ldiv32(lmul32(ox, -kDefenderTangentSpeed), sext(rO)));  // [BYTES seg8:0x8cae-0x8cc8]
                out.tangent = true;
            }
        }
    }
    // The clamp [BYTES seg8:0x8ccc-0x8d1a].
    if (out.vx > kDefenderOrbitClamp) out.vx = kDefenderOrbitClamp;
    if (out.vy > kDefenderOrbitClamp) out.vy = kDefenderOrbitClamp;
    if (out.vx < -kDefenderOrbitClamp) out.vx = -kDefenderOrbitClamp;
    if (out.vy < -kDefenderOrbitClamp) out.vy = -kDefenderOrbitClamp;
    return out;
}

HomeOut home_step(std::int16_t dx, std::int16_t dy, std::int16_t d, std::int16_t vx, std::int16_t vy) {
    HomeOut h;
    const std::int16_t q = sar16(d, 2);              // `sar cx, 2` [BYTES seg8:0x83b4-0x83b7]
    const std::int16_t ax = idiv16(shl16(dx, 3), q);  // [BYTES seg8:0x83ae-0x83bd]
    const std::int16_t ay = idiv16(shl16(dy, 3), q);  // [BYTES seg8:0x83c2-0x83cd]
    h.vx = add16(vx, ax);                              // [BYTES seg8:0x83da]
    h.vy = add16(vy, ay);                              // [BYTES seg8:0x83e5]
    h.heading = direction16(ay, ax);                   // seg8:0x19b0(dvx, dvy) [BYTES seg8:0x83e9-0x83f8]
    if (h.vx > kDefenderHomeClamp) h.vx = kDefenderHomeClamp;    // [BYTES seg8:0x8400-0x8407]
    if (h.vy > kDefenderHomeClamp) h.vy = kDefenderHomeClamp;    // [BYTES seg8:0x8415-0x841c]
    if (h.vx < -kDefenderHomeClamp) h.vx = -kDefenderHomeClamp;  // [BYTES seg8:0x842a-0x8431]
    if (h.vy < -kDefenderHomeClamp) h.vy = -kDefenderHomeClamp;  // [BYTES seg8:0x843f-0x8446]
    return h;
}

bool defender_mover_head(DefenderMoverState& s, EffectState& fx, std::uint32_t now, std::int16_t wave) {
    s.steer = 0;                                         // [BYTES seg8:0x8277]
    if (s.steer_due < now) {                             // `jae` skips [BYTES seg8:0x827d-0x8286]
        std::int16_t t = shl16(sub16(kDefenderSteerBase, wave), 2);
        if (t < kDefenderSteerFloor) t = kDefenderSteerFloor;  // signed `jge` [BYTES seg8:0x8295-0x829a]
        s.steer_due = now + static_cast<std::uint32_t>(sext(t));  // `cdq; add; adc` [BYTES seg8:0x829d-0x82a9]
        s.steer = 1;                                     // [BYTES seg8:0x82ad]
    }
    if (s.step5 >= 4)                                    // signed `jl` [BYTES seg8:0x82b3-0x82c2]
        s.step5 = 0;
    else
        s.step5 = add16(s.step5, 1);
    effect_colour_cycle(fx, now);                        // seg8:0x82c6-0x82f4
    return s.steer != 0;
}

void move_defenders(DefenderMoverCtx& c) {
    MoverScope scope(c.u.host, c.u);
    World& w = c.w;
    const std::uint32_t now = c.u.flight.g.now;
    // Record 0's `gap` and `size`, read once [BYTES seg8:0x8265-0x8274].
    std::int16_t gutter = 0, cell = 0;
    {
        const ObjectRecord& r0 = object(w, kPool, 0);
        gutter = r0.gap;
        cell = r0.size;
    }
    defender_mover_head(c.s, c.fx, now, w.wave);
    for (int k = 0; k < w.pools.in_use(kPool); ++k) {  // re-read each pass [BYTES seg8:0x8ebe-0x8ec7]
        if (k >= w.pools.records(kPool)) {
            static bool once = false;
            guard_todo(once, "the defender mover past the pool-2 records", "seg8:0x8ecb");  // [DESIGN ADR 0016 decision 2]
            break;
        }
        // The loop head [BYTES seg8:0x8ecb-0x8f57]. The dead mark DGROUP:0x1870.
        {
            const Defender& E = c.t.at(k);
            bool marked = E.owner_pool == kLiteralShips && E.owner_rec == c.u.flight.g.player;
            if (!marked && c.links.info_mark) {
                const std::pair<int, int> m = c.links.info_mark();
                marked = m.first == 2 && m.second == k;
            }
            if (marked && now - 2000u > c.s.mark) c.s.mark = now;  // unsigned `jbe` skips
        }
        {
            const Defender& E = c.t.at(k);
            ObjectRecord& d = w.pools.rec(kPool, k);
            if (d.on_screen != 0 && E.state != 15 && E.spin_until < now)
                d.frame = direction16(d.vy, d.vx);  // seg8:0x19b0(vx, vy) [BYTES seg8:0x8f2c-0x8f41]
            if (d.state != 0) continue;             // [BYTES seg8:0x8f4a-0x8f57]
        }
        if (c.t.at(k).state == 15)
            path_h(c, k, gutter, cell);  // [BYTES seg8:0x8f5b-0x8f64]
        else
            path_o(c, k, gutter, cell);  // [bp-0x24] = 1 on every pass [BYTES seg8:0x8f45 seg8:0x86d2]
    }
    // The reversal word's clear [BYTES seg8:0x9003-0x9016].
    if (c.t.reverse_at != 0 && c.t.reverse_at < now) c.t.reverse_at = 0;
}

void move_defenders(UpdateCtx& u, World& w) {
    DefenderMoverCtx c{u, w, defender_table(), defender_mover_state(), effect_state(), defender_mover_links()};
    move_defenders(c);
}

bool defender_shot(DefenderMoverCtx& c, int k) {
    World& w = c.w;
    {
        const Defender& E = c.t.at(k);
        // Signed `jl` twice, then the gate target [BYTES seg8:0x9109-0x9122].
        if (w.wave < 4 || w.score_level < 5 || E.target_pool == kPoolGates) return false;
    }
    ShotState& s = c.u.host.shots();
    CollideCtx x = frame_collide_ctx(c.u, c.w);
    ShotCtx sc{x, s, c.u.host.shot_host(), c.fx};
    for (int j = s.dg_594; j < add16(s.dg_598, s.dg_594); ++j) {  // re-read [BYTES seg8:0x922a-0x9237]
        if (s.word(j, shot::kAge) != -1) continue;                 // [BYTES seg8:0x9239-0x9243]
        for (int i = 0; i < 2; ++i) {  // barrel 0's trail points 0 and 1 [BYTES seg8:0x9245-0x926e]
            s.word(j, shot::kWorldX + 2 * i) = kDefenderShotTrail;
            s.word(j, shot::kWorldY + 2 * i) = kDefenderShotTrail;
            trail_point(sc, i, j);  // seg8:0x764(j, i)
        }
        const Defender& E = c.t.at(k);
        // The cloak byte of ship record E.target_rec, whatever the target pool: it picks the ghost
        // point or the target object into [bp-0x10], which no instruction reads; a record past the
        // eight ships reads 0 [DESIGN ADR 0016 decision 2] [BYTES seg8:0x9270-0x9291 seg8:0x912e-0x914f].
        if (E.target_rec < 0 || E.target_rec >= kShipCount) {
            static bool once = false;
            guard_todo(once, "the defender shot's cloak byte past the eight ship records reads 0", "seg8:0x927a");
        } else {
            (void)ship_b(w.ships[static_cast<std::size_t>(E.target_rec)], pw::kCloaked);
        }
        // seg8:0x285a(&dx, &dy, defender, target object): the target object's own point, not
        // [bp-0x10] [BYTES seg8:0x9153-0x918b].
        const ObjectRecord& t = object(w, E.target_pool, E.target_rec);
        const std::int16_t tx = t.x, ty = t.y;
        ObjectRecord& d = w.pools.rec(kPool, k);
        std::int16_t dx = 0, dy = 0;
        const std::int16_t dist = distance_cells(tx, ty, d.x, d.y, dx, dy);
        if (!(dist < kDefenderShotRange)) continue;                 // signed `jge` [BYTES seg8:0x9193-0x9196]
        if (d.frame != direction16(dy, dx)) continue;              // seg8:0x19b0(dx, dy) [BYTES seg8:0x919a-0x91ab]
        s.word(j, shot::kWorldX) = add16(d.x, kDefenderShotHead);  // +0x30 [BYTES seg8:0x91af-0x91bb]
        s.word(j, shot::kWorldY) = add16(d.y, kDefenderShotHead);  // +0x48 [BYTES seg8:0x91bf-0x91c6]
        s.word(j, shot::kBarrels) = 1;                             // +0x78 [BYTES seg8:0x91cd]
        s.word(j, shot::kAlive) = 1;                               // +0x84 [BYTES seg8:0x91d1]
        s.word(j, shot::kAlive + 2) = 0;                           // +0x86 [BYTES seg8:0x91d7]
        s.word(j, shot::kNoSkip) = 0;                              // +0x82 [BYTES seg8:0x91db]
        s.word(j, shot::kOwnerPool) = static_cast<std::int16_t>(kPool);  // +0x7a [BYTES seg8:0x91df]
        s.word(j, shot::kOwnerRec) = static_cast<std::int16_t>(k);       // +0x7c [BYTES seg8:0x91e8]
        s.word(j, shot::kVx) = mul16(heading_word(d.frame, false), kDefenderShotSpeed);  // +0x70 [BYTES seg8:0x91ec-0x91f8]
        s.word(j, shot::kVy) = mul16(heading_word(d.frame, true), kDefenderShotSpeed);   // +0x72 [BYTES seg8:0x91fc-0x9208]
        s.word(j, shot::kAge) = 0;                                 // +0x76 [BYTES seg8:0x920c]
        s.word(j, shot::kLife) = kDefenderShotLife;                // +0x74 [BYTES seg8:0x9210]
        s.word(j, shot::kW80) = 0;                                 // +0x80 [BYTES seg8:0x9216]
        c.u.host.sound(kDefenderShotSound, kPool, k, 1);           // seg10:0x754a(3, 2, k, 1)
        return true;
    }
    return false;
}

void draw_defender(UpdateCtx& u, const EffectState& fx, int k, int brush) {
    Blitter* out = u.host.blitter();
    BrushId old = 0;
    const bool select = out && brush >= 0 && brush < kDefenderBrushes;
    if (select) old = out->select_brush(kDcWindow, fx.brushes[static_cast<std::size_t>(brush)]);  // GDI.45 [BYTES seg8:0x84b2 seg8:0x88e0]
    u.host.draw_sprite(pool_rec(kPool, k), 3, kDefenderSheetSlot, 1);  // seg8:0xb76(0x200 | k, 3, DGROUP:0x39e8, 1)
    if (select) out->select_brush(kDcWindow, old);                       // GDI.45 [BYTES seg8:0x850c seg8:0x893e]
}

}  // namespace is::world
