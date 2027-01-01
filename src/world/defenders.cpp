// See defenders.h; docs/re/defenders.md.
#include "world/defenders.h"

#include "world/collide.h"
#include "world/effects.h"
#include "world/guard_scratch.h"
#include "world/missile.h"
#include "world/update.h"

namespace is::world {

namespace {

// The one-time logs, one flag for each kind of line: the first place that meets it logs its own
// address, the other places stay silent.
struct DefendersLogOnce {
    LogOnce entry, word, record, icon, block, ship;
    LogOnce gate, gate_rec, tail_icon;
};
DefendersLogOnce g_log_once;

constexpr int kLiteralShips = 14;   // the literal 14 of seg8:0x9037, seg8:0x9a23, seg8:0x9b8b (pitfalls.md)
constexpr int kLiteralGate = 12;    // `cmp word [si + 0x5308], 0xc` [BYTES seg8:0x9ae7]

// Pool `pool` record k, or the zeroed scratch record outside the pool's records [DESIGN ADR 0016
// decision 2].
ObjectRecord& rec_or_scratch(World& w, int pool, int k, LogOnce& once, const char* what, const char* at) {
    if (pool >= 0 && pool < kPoolCount && k >= 0 && k < w.pools.records(pool)) return w.pools.rec(pool, k);
    guard_todo(once, what, at);
    return guard_scratch(w).defender_object = ObjectRecord{};
}
ObjectRecord& def_obj(World& w, int k, const char* at) {
    return rec_or_scratch(w, kPoolDefenders, k, g_log_once.record, "a pool-2 record outside the pool reads 0", at);
}
ShipRecord& ship_or_scratch(World& w, int i, const char* at) {
    if (i >= 0 && i < kShipCount) return w.ships[static_cast<std::size_t>(i)];
    // DGROUP:0x7090 + 0x15a·i past the eight records [DESIGN ADR 0016 decision 2]
    guard_todo(g_log_once.ship, "a ship record past the eight of DGROUP:0x7090 reads 0", at);
    return guard_scratch(w).defender_ship = ShipRecord{};
}

bool owned_by(const Defender& e, int pool, int rec) { return e.owner_pool == pool && e.owner_rec == rec; }

// seg8:0x9028 through the caller's hook, else on the table.
void change_target(DefenderTable& t, const TargetChange& change, int k, int s, int tp, int tr) {
    if (change)
        change(k, s, tp, tr);
    else
        defender_target_change(t, k, s, tp, tr);
}

}  // namespace

// ---------------------------------------------------------------- the entry

std::int16_t Defender::word(int off) const {
    switch (off) {
    case 0x00: return ox;
    case 0x02: return oy;
    case 0x04: return w04;
    case 0x06: return w06;
    case 0x08: return w08;
    case 0x0a: return homing;
    case 0x0c: return w0c;
    case 0x0e: return w0e;
    case 0x10: return w10;
    case 0x12: return state;
    case 0x14: return row;
    case 0x16: return gain;
    case 0x18: return owner_pool;
    case 0x1a: return owner_rec;
    case 0x1c: return target_pool;
    case 0x1e: return target_rec;
    case 0x20: return to_i16(spin_until);
    case 0x22: return to_i16(spin_until >> 16);
    default: break;
    }
    // [DESIGN ADR 0016 decision 2]
    guard_todo(g_log_once.word, "a defender entry word outside the 0x24 bytes reads 0", "DGROUP:0x52ec");
    return 0;
}

void Defender::set_word(int off, int v) {
    const std::int16_t x = lo16(v);
    switch (off) {
    case 0x00: ox = x; return;
    case 0x02: oy = x; return;
    case 0x04: w04 = x; return;
    case 0x06: w06 = x; return;
    case 0x08: w08 = x; return;
    case 0x0a: homing = x; return;
    case 0x0c: w0c = x; return;
    case 0x0e: w0e = x; return;
    case 0x10: w10 = x; return;
    case 0x12: state = x; return;
    case 0x14: row = x; return;
    case 0x16: gain = x; return;
    case 0x18: owner_pool = x; return;
    case 0x1a: owner_rec = x; return;
    case 0x1c: target_pool = x; return;
    case 0x1e: target_rec = x; return;
    case 0x20: spin_until = (spin_until & 0xffff0000u) | static_cast<std::uint16_t>(x); return;
    case 0x22:
        spin_until = (spin_until & 0xffffu) | (static_cast<std::uint32_t>(static_cast<std::uint16_t>(x)) << 16);
        return;
    default: break;
    }
    // [DESIGN ADR 0016 decision 2]
    guard_todo(g_log_once.word, "a defender entry word outside the 0x24 bytes reads 0", "DGROUP:0x52ec");
}

Defender& DefenderTable::at(int k) {
    if (holds(k)) return e[static_cast<std::size_t>(k)];
    // The brush table DGROUP:0x576c and what follows in the original [DESIGN ADR 0016 decision 2]
    guard_todo(g_log_once.entry, "a defender entry past the 32 of DGROUP:0x52ec reads 0", "DGROUP:0x52ec");
    return scratch_ = Defender{};
}

const Defender& DefenderTable::at(int k) const {
    if (holds(k)) return e[static_cast<std::size_t>(k)];
    guard_todo(g_log_once.entry, "a defender entry past the 32 of DGROUP:0x52ec reads 0", "DGROUP:0x52ec");
    return scratch_ = Defender{};
}

void DefenderHost::gate_exit(int pool, int rec) {
    (void)pool, (void)rec;
    guard_todo(g_log_once.gate, "a defender's gate exit seg12:0x2288(2, k) is not bound", "seg8:0x9b31");
}

// ---------------------------------------------------------------- seg10:0x69a

std::int16_t defender_gain(int k) {
    // k / 8 as `cdq; and dx, 7; add ax, dx; sar ax, 3` (toward zero) [BYTES seg10:0x6ee-0x6f7]
    switch (idiv16(static_cast<std::int16_t>(k), 8)) {
    case 0: return 0x11;  // [BYTES seg10:0x6b3]
    case 1: return 0x0d;  // [BYTES seg10:0x70d]
    case 2: return 0x0b;  // [BYTES seg10:0x719]
    case 3: return 0x09;  // [BYTES seg10:0x725]
    default: return 0;    // no store [BYTES seg10:0x707]
    }
}

void defender_entry_template(World& w, DefenderTable& t) {
    // k < DGROUP:0x92f0, re-read each pass [BYTES seg10:0x6bc-0x6c2]
    for (int k = 0; k < w.pools.allocated(kPoolDefenders); ++k) {
        def_obj(w, k, "seg10:0x6cc").state = 1;  // [BYTES seg10:0x6cc]
        Defender& e = t.at(k);
        e.w10 = -1;      // DGROUP:0x52fc [BYTES seg10:0x6d6]
        e.state = 0;     // DGROUP:0x52fe [BYTES seg10:0x6de]
        e.row = 0;       // DGROUP:0x5300 [BYTES seg10:0x6e2]
        e.w08 = 0;       // DGROUP:0x52f4 [BYTES seg10:0x6e6]
        e.homing = 0;    // DGROUP:0x52f6 [BYTES seg10:0x6ea]
        const int unit = idiv16(static_cast<std::int16_t>(k), 8);
        if (unit >= 0 && unit <= 3) e.gain = defender_gain(k);  // DGROUP:0x5302 [BYTES seg10:0x6fa-0x72b]
    }
}

// ---------------------------------------------------------------- seg8:0x9464

namespace {
// The records of pool 2 that the load made, 8 for each unit: its templates fill them. The block of a
// load without a unit still holds one record, which no template fills: it is zeroed, or holds what an
// earlier wave left in it, in play or not [BYTES seg9:0x2600-0x2619 seg10:0x6bc-0x6cc seg10:0xd31-0xdc5]
// [ORACLE defenders-0002].
int loaded_defenders(const Pools& p) {
    const int in_block = p.records(kPoolDefenders);
    return in_block < kIconRecords ? 0 : in_block;
}
}  // namespace

void launch_defenders(DefenderCtx& c) {
    World& w = c.w;
    Pools& p = w.pools;
    if (c.demons_gate != 0 || c.defender_launches == 0) return;  // [BYTES seg8:0x9472-0x9480]
    const int loaded = loaded_defenders(p);
    // i < DGROUP:0x9406 (pool 0's in-use count, re-read) [BYTES seg8:0x952c-0x9535]
    for (int i = 0; i < p.in_use(kPoolIcons); ++i) {
        const ObjectRecord& icon = rec_or_scratch(w, kPoolIcons, i, g_log_once.icon,
                                                  "an icon record outside pool 0 reads 0", "seg8:0x953b");
        if (icon.state != 0) continue;  // [BYTES seg8:0x953b-0x9544]
        // k = i, i + DGROUP:0x9406, ... < DGROUP:0x92f0, both re-read [BYTES seg8:0x948b-0x9497]
        for (int k = i; k < p.allocated(kPoolDefenders); k = add16(static_cast<std::int16_t>(k), p.in_use(kPoolIcons))) {
            if (k >= loaded || !c.t.holds(k)) {
                // The placement's rewrite raised DGROUP:0x92f0 above the records of the load
                // (defenders.md 1.2). The original reads record k past the pool-2 block and faults
                // there, or in the recount below when no launch gets that far [BYTES seg8:0x94a3
                // seg7:0x20f6] [ORACLE defenders-0002]. No defender is launched into a record outside the
                // block [DESIGN ADR 0016 decision 2], nor into the one of a load without defenders,
                // whatever it holds [DESIGN ADR 0016 "A wave loaded without defenders"].
                guard_todo(g_log_once.block, "a defender launch into a record that the load has not made is refused",
                           "seg8:0x9464");
                break;
            }
            ObjectRecord& o = p.rec(kPoolDefenders, k);
            if (o.state == 0) continue;  // in play [BYTES seg8:0x949f-0x94a8]
            c.h.sound(0x18, kPoolIcons, i, 1);  // seg10:0x754a(0x18, 0, i, 1) [BYTES seg8:0x94aa-0x94b8]
            Defender& e = c.t.at(k);
            e.ox = -48;    // dword 0xff10ffd0 at DGROUP:0x52ec [BYTES seg8:0x94bf]
            e.oy = -240;
            o.vx = 70;     // [BYTES seg8:0x94ce]
            o.vy = -130;   // [BYTES seg8:0x94d8]
            o.state = 0;   // [BYTES seg8:0x94e2]
            o.vanish_state = 0;     // [BYTES seg8:0x94ec]
            e.w10 = -1;    // DGROUP:0x52fc, dead [BYTES seg8:0x94f3]
            o.damage = 0;  // [BYTES seg8:0x94fd]
            e.w08 = 0;     // DGROUP:0x52f4, dead [BYTES seg8:0x9507]
            e.owner_pool = 0;                              // [BYTES seg8:0x950b]
            e.owner_rec = static_cast<std::int16_t>(i);    // [BYTES seg8:0x9512]
            e.row = 0;                                     // [BYTES seg8:0x9516]
            e.target_pool = 0;                             // [BYTES seg8:0x951a]
            e.target_rec = static_cast<std::int16_t>(i);   // [BYTES seg8:0x951e]
            e.state = 0;                                   // [BYTES seg8:0x9522]
            break;  // [bp-6] = DGROUP:0x92f0 [BYTES seg8:0x9526-0x9529]
        }
    }
    // The recount passes over the records past the block, where the original faults. Without a loaded
    // record it does not run, and DGROUP:0x940a stays the 0 of the load: a zeroed record 0 would count as
    // a defender in play [DESIGN ADR 0016 "A wave loaded without defenders"].
    if (loaded != 0) recount_in_use(p, kPoolDefenders);  // seg7:0x2080(2, -1) [BYTES seg8:0x954f-0x9558]
}

// ---------------------------------------------------------------- seg8:0x9564

void launch_warning(DefenderCtx& c, std::int16_t& launch_warned) {
    World& w = c.w;
    Pools& p = w.pools;
    if (c.demons_gate != 0 || c.defender_launches == 0) return;  // [BYTES seg8:0x9572-0x957e]
    for (int i = 0; i < p.in_use(kPoolIcons); ++i) {    // [BYTES seg8:0x95bd-0x95c6]
        const ObjectRecord& icon = rec_or_scratch(w, kPoolIcons, i, g_log_once.icon,
                                                  "an icon record outside pool 0 reads 0", "seg8:0x95d4");
        if (icon.state != 0 || icon.on_screen == 0) continue;  // [BYTES seg8:0x95d4-0x95e0]
        // k < DGROUP:0x940a, the in-use count [BYTES seg8:0x9587-0x9593]
        for (int k = i; k < p.in_use(kPoolDefenders); k = add16(static_cast<std::int16_t>(k), p.in_use(kPoolIcons))) {
            if (def_obj(w, k, "seg8:0x959d").state == 0) continue;  // [BYTES seg8:0x959d-0x95a2]
            c.h.sound(0x17, kPoolIcons, i, 1);  // seg10:0x754a(0x17, 0, i, 1) [BYTES seg8:0x95a4-0x95b2]
            launch_warned = 1;                  // [BYTES seg8:0x95b5]
            return;
        }
    }
}

// ---------------------------------------------------------------- seg8:0x95f2

std::int16_t defender_on_damage(DefenderCtx& c, int pool, int rec, std::int16_t a) {
    (void)pool;  // pool 2 through DGROUP:0x1e00 whatever the argument [BYTES seg8:0x961d]
    World& w = c.w;
    if (a > 0) {  // [BYTES seg8:0x95fd-0x9611]
        if (a < 60) a = 60;
    } else {
        a = sub16(0, a);  // `neg` [BYTES seg8:0x9613]
    }
    ObjectRecord& o = def_obj(w, rec, "seg8:0x9621");
    Defender& e = c.t.at(rec);
    o.damage = add16(o.damage, a);       // [BYTES seg8:0x9619-0x9621]
    c.t.reverse_at = c.now + 500u;       // dword DGROUP:0x57a0 [BYTES seg8:0x9625-0x962f]
    if (o.damage > 80) e.row = 1;        // DGROUP:0x5300 [BYTES seg8:0x9633-0x9642]
    e.spin_until = c.now + 350u;         // dword DGROUP:0x530c [BYTES seg8:0x9648-0x965d]
    // lo16((DGROUP:0x9334 + 26)·5) [BYTES seg8:0x9661-0x9676]
    const std::int16_t strength = mul16(add16(w.score_level, 26), 5);
    if (o.damage > strength) {
        defender_burst(c, kPoolDefenders, rec);  // seg8:0x92a0(2, rec) [BYTES seg8:0x9678-0x9681]
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- seg8:0x92a0

void defender_burst(DefenderCtx& c, int pool, int rec) {
    (void)pool;  // DGROUP:0x1e00 whatever the argument [BYTES seg8:0x92b2]
    World& w = c.w;
    ObjectRecord& o = def_obj(w, rec, "seg8:0x92b6");
    o.state = 1;                                  // [BYTES seg8:0x92ae-0x92b6]
    c.h.sound(0x16, kPoolDefenders, rec, 1);      // seg10:0x754a(0x16, 2, rec, 1) [BYTES seg8:0x92bc-0x92ca]
    w.score += 400u;                              // `add dword [0x1e58], 0x190` [BYTES seg8:0x92cd]
    // PatBlt(DGROUP:0x13dc, scr_x - 1, scr_y - 1, size + 2, size + 2, BLACKNESS), on or off
    // screen [BYTES seg8:0x92d6-0x92f7]
    const std::int16_t side = add16(o.size, 2);
    c.h.erase(sub16(o.scr_x, 1), sub16(o.scr_y, 1), side, side);
    // The first of entries 0 ... 3 that is free or of type <= 5 [BYTES seg8:0x942b-0x9444]
    EffectTable& t = w.effects;
    EffectSides& sd = c.sides ? *c.sides : effect_state(w).sides;
    int e = 0;
    for (; e < 4; ++e) {
        const EffectEntry& x = t[static_cast<std::size_t>(e)];
        if (x.frame == kEffectFree || x.type <= 5) break;
    }
    if (e >= 4) return;  // [BYTES seg8:0x942e-0x9432]
    const auto ue = static_cast<std::size_t>(e);
    EffectEntry& E = t[ue];
    if (E.frame < 0x8000u) {  // not `cmp word, -1; jle`, signed [BYTES seg8:0x9446-0x944f]
        // The busy entry moves to the first free one of 4 ... 44; with none free it is
        // overwritten [BYTES seg8:0x9453-0x939c]
        for (int f = 4; f < kEffectCount; ++f) {
            const auto uf = static_cast<std::size_t>(f);
            EffectEntry& F = t[uf];
            if (F.frame != kEffectFree) continue;  // `cmp word, -1; jne` [BYTES seg8:0x9313-0x9318]
            F.frame = E.frame;   // +0x00 [BYTES seg8:0x931e-0x9322]
            F.end = E.end;       // +0x02 [BYTES seg8:0x9326-0x932a]
            F.pool = E.pool;     // +0x06 [BYTES seg8:0x932e-0x9332]
            F.rec = E.rec;       // +0x08 [BYTES seg8:0x9336-0x933a]
            F.start = E.start;   // dword +0x10 [BYTES seg8:0x933e-0x9343]
            F.type = E.type;     // +0x0a [BYTES seg8:0x9348-0x934c]
            sd.centre[uf] = sd.centre[ue];  // DGROUP:0x5170 [BYTES seg8:0x9350-0x9368]
            sd.point[uf] = sd.point[ue];    // DGROUP:0x5224 [BYTES seg8:0x936c-0x9371]
            if (w.last_effect < f) w.last_effect = static_cast<std::int16_t>(f);  // [BYTES seg8:0x9376-0x9381]
            F.side = E.side;     // +0x0c [BYTES seg8:0x9384-0x9390]
            F.brush = E.brush;   // +0x0e [BYTES seg8:0x9394-0x9398]
            break;               // the step +0x04 stays F's own
        }
    }
    // [BYTES seg8:0x939c-0x9429]
    E.frame = 1;   // dword 0x000e0001 [BYTES seg8:0x93a0]
    E.end = 14;
    E.type = 7;    // dword 0x00020007 at +0x0a [BYTES seg8:0x93a9]
    E.side = 2;
    if (w.last_effect < e) w.last_effect = static_cast<std::int16_t>(e);  // [BYTES seg8:0x93b2-0x93bd]
    E.brush = c.t.at(rec).state;                            // DGROUP:0x52fe [BYTES seg8:0x93c0-0x93cc]
    w.effect_count = add16(w.effect_count, 1);              // [BYTES seg8:0x93d0]
    E.step = e > w.detail ? 2 : 1;                          // DGROUP:0x9208, signed [BYTES seg8:0x93d4-0x93e8]
    E.pool = 2;                                             // [BYTES seg8:0x93f2]
    E.rec = static_cast<std::int16_t>(rec);                 // [BYTES seg8:0x93f8-0x93fb]
    sd.point[ue] = {o.x, o.y};                              // DGROUP:0x5224 [BYTES seg8:0x940a-0x941c]
    sd.centre[ue] = {o.scr_x, o.scr_y};                     // dword DGROUP:0x5170 [BYTES seg8:0x9420-0x9424]
}

// ---------------------------------------------------------------- seg8:0x9028

void defender_target_change(DefenderTable& t, int k, int s, int tp, int tr) {
    Defender& e = t.at(k);
    if (e.owner_pool == kLiteralShips) {  // [BYTES seg8:0x9033-0x9054]
        if (e.state == 15) return;
        if (tp == kLiteralShips && e.owner_rec == tr) return;
    }
    if (owned_by(e, tp, tr)) return;  // [BYTES seg8:0x9058-0x906c]
    if (tp == 2) {                    // entry tr's owner [BYTES seg8:0x9070-0x9090]
        const Defender& o = t.at(tr);
        if (o.owner_pool == e.owner_pool && o.owner_rec == e.owner_rec) return;
    }
    if (s == 5) {  // [BYTES seg8:0x9092-0x90c1]
        e.row = 0;
        if (e.state <= 5) e.state = 5;
    } else {       // [BYTES seg8:0x90c3-0x90eb]
        if (e.state < s) e.state = static_cast<std::int16_t>(s);
    }
    e.target_pool = static_cast<std::int16_t>(tp);
    e.target_rec = static_cast<std::int16_t>(tr);
    // The original tests s != 5 first, which s == 15 implies [BYTES seg8:0x90e5-0x90eb].
    if (s == 15) e.homing = 0;  // DGROUP:0x52f6
}

// ---------------------------------------------------------------- seg8:0x99ce

void defender_hit_tail(World& w, DefenderTable& t, int tp, int tr, int cp, int cr, const TargetChange& change) {
    // [BYTES seg8:0x99dc-0x99fc]
    if (tp == 0 && (cp == 9 || cp == kLiteralShips)) {
        if (tr >= 0 && tr < kIconRecords) {
            IconRecord& ic = w.icons[static_cast<std::size_t>(tr)];
            ic.killer_pool = static_cast<std::uint8_t>(cp);  // DGROUP:0x57b2 + 0x23·tr
            ic.killer_rec = static_cast<std::uint8_t>(cr);  // DGROUP:0x57b3
        } else {
            // DGROUP:0x57a8 + 0x23·tr past the eight records [DESIGN ADR 0016 decision 2]
            guard_todo(g_log_once.tail_icon, "seg8:0x99ce's icon bytes past the eight records are dropped", "seg8:0x99f5");
        }
    }
    // k < DGROUP:0x940a, re-read [BYTES seg8:0x9a07-0x9a10]
    for (int k = 0; k < w.pools.in_use(kPoolDefenders); ++k) {
        if (def_obj(w, k, "seg8:0x9a1c").state != 0) continue;  // [BYTES seg8:0x9a14-0x9a21]
        if (cp != kLiteralShips && cp != 2) continue;          // [BYTES seg8:0x9a23-0x9a2d]
        const Defender& e = t.at(k);
        if (cp == 2) {  // [BYTES seg8:0x9a40-0x9a65]
            const Defender& d = t.at(cr);
            if (d.state != 15) continue;
            if (e.owner_pool == d.owner_pool && e.owner_rec == d.owner_rec) continue;
        }
        if (!owned_by(e, tp, tr)) continue;            // [BYTES seg8:0x9a67-0x9a7b]
        if (owned_by(e, cp, cr) || e.state == 15) continue;  // [BYTES seg8:0x9a7d-0x9a98]
        change_target(t, change, k, 15, cp, cr);      // seg8:0x9028(k, 15, cp, cr) [BYTES seg8:0x9a9d-0x9aac]
        return;  // the call falls into the epilogue [BYTES seg8:0x9aaf]
    }
}

// ---------------------------------------------------------------- the dispatcher's block

void defenders_on_attacker(World& w, DefenderTable& t, int tp, int tr, int cp, int cr, const TargetChange& change) {
    // k < DGROUP:0x940a, no `state` test [BYTES seg8:0x619b-0x61d4]
    for (int k = 0; k < w.pools.in_use(kPoolDefenders); ++k)
        if (owned_by(t.at(k), tp, tr)) change_target(t, change, k, 10, cp, cr);  // seg8:0x9028(k, 10, cp, cr)
}

// ---------------------------------------------------------------- seg8:0x4cd1

void defenders_owner_died(World& w, DefenderTable& t, int ship_pool, int ship, DeathCredit credit) {
    // k < DGROUP:0x940a, no `state` test [BYTES seg8:0x4cf8-0x4d17]
    for (int k = 0; k < w.pools.in_use(kPoolDefenders); ++k) {
        Defender& e = t.at(k);
        if (!owned_by(e, ship_pool, ship)) continue;  // DGROUP:0x9324, the ship [BYTES seg8:0x4d03-0x4d17]
        e.state = 15;                                 // [BYTES seg8:0x4d19]
        if (credit.set) {                             // [BYTES seg8:0x4d1f-0x4d38 seg8:0x4cd8-0x4cf4]
            e.target_pool = credit.pool;
            e.target_rec = credit.rec;
        }
    }
}

// ---------------------------------------------------------------- seg13:0x1b5c

std::int16_t defenders_hand_over(World& w, DefenderTable& t, int icon, int ship_pool, int ship) {
    std::int16_t n = 0;  // DGROUP:0x9602 = 0 [BYTES seg13:0x1b5c-0x1b5e]
    for (int k = 0; k < w.pools.in_use(kPoolDefenders); ++k) {  // [BYTES seg13:0x1b9b-0x1ba4]
        if (def_obj(w, k, "seg13:0x1b6e").state != 0) continue;  // [BYTES seg13:0x1b66-0x1b73]
        Defender& e = t.at(k);
        if (!owned_by(e, 0, icon)) continue;                    // [BYTES seg13:0x1b75-0x1b87]
        e.owner_pool = static_cast<std::int16_t>(ship_pool);    // DGROUP:0x9324 [BYTES seg13:0x1b89-0x1b8c]
        e.owner_rec = static_cast<std::int16_t>(ship);          // [BYTES seg13:0x1b90-0x1b93]
        n = add16(n, 1);                                        // [BYTES seg13:0x1b97]
    }
    return n;
}

// ---------------------------------------------------------------- seg8:0x9ab8

void defenders_gate_check(DefenderCtx& c) {
    World& w = c.w;
    for (int k = 0; k < w.pools.in_use(kPoolDefenders); ++k) {  // [BYTES seg8:0x9b39-0x9b42]
        const ObjectRecord& o = def_obj(w, k, "seg8:0x9adc");
        if (o.state != 0) continue;                                // [BYTES seg8:0x9adc-0x9ae1]
        const Defender& e = c.t.at(k);
        if (e.target_pool != kLiteralGate) continue;              // [BYTES seg8:0x9ae3-0x9aec]
        if (o.on_screen != 0) continue;                           // [BYTES seg8:0x9aee-0x9af3]
        // Pool-12 record target rec / 2 (`cwd; sub ax, dx; sar ax, 1`) [BYTES seg8:0x9b0a-0x9b1a]
        const int g = idiv16(e.target_rec, 2);
        const ObjectRecord& gate = rec_or_scratch(w, kPoolGateCentres, g, g_log_once.gate_rec,
                                                  "a pool-12 record outside the pool reads 0", "seg8:0x9b1a");
        std::int16_t dx = 0, dy = 0;
        const std::int16_t d = distance_cells(o.x, o.y, gate.x, gate.y, dx, dy);  // seg8:0x285a [BYTES seg8:0x9b1f]
        if (d >= 0xaa) continue;                                  // 170, signed [BYTES seg8:0x9b24-0x9b2a]
        c.h.gate_exit(kPoolDefenders, k);                         // seg12:0x2288(2, k) [BYTES seg8:0x9b2c-0x9b36]
    }
}

// ---------------------------------------------------------------- seg8:0x9b4e

void ship_defenders_tick(World& w, DefenderTable& t, const TargetChange& change) {
    for (int k = 0; k < w.pools.in_use(kPoolDefenders); ++k) {  // [BYTES seg8:0x9b6d-0x9b76]
        if (def_obj(w, k, "seg8:0x9b80").state != 0) continue;   // [BYTES seg8:0x9b78-0x9b85]
        Defender& e = t.at(k);
        if (e.owner_pool != kLiteralShips) continue;             // [BYTES seg8:0x9b87-0x9b90]
        if (e.state == 15) continue;                             // [BYTES seg8:0x9b92-0x9b97]
        const ShipRecord& s = ship_or_scratch(w, e.owner_rec, "seg8:0x9b9f");
        if (s.goal_act != 1) {                                   // ship word +0x38 (DGROUP:0x70c8) [BYTES seg8:0x9b99-0x9ba4]
            e.state = 5;                                         // [BYTES seg8:0x9b63-0x9b67]
            continue;
        }
        // seg8:0x9028(k, 10, ship +0x32, ship +0x34) [BYTES seg8:0x9ba6-0x9bb4]
        change_target(t, change, k, 10, s.goal_pool, s.goal_rec);
    }
}

// ---------------------------------------------------------------- the program's calls

namespace {

class CollideForward final : public DefenderHost {
public:
    explicit CollideForward(CollideHost& h) : h_(h) {}
    void sound(int id, int pool, int rec, int mode) override { h_.sound(id, pool, rec, mode); }
    void erase(int x, int y, int w, int h) override { h_.erase(x, y, w, h); }

private:
    CollideHost& h_;
};

class UpdateForward final : public DefenderHost {
public:
    explicit UpdateForward(UpdateHost& h) : h_(h) {}
    void sound(int id, int pool, int rec, int mode) override { h_.sound(id, pool, rec, mode); }
    void erase(int x, int y, int w, int h) override { h_.collide_host().erase(x, y, w, h); }

private:
    UpdateHost& h_;
};

}  // namespace

std::int16_t defender_on_damage(CollideCtx& x, int pool, int rec, std::int16_t a) {
    CollideForward fwd(x.h);
    DefenderCtx c{x.w, defender_table(x.w), fwd};
    c.now = x.g.now;
    c.demons_gate = x.g.demons_gate;
    return defender_on_damage(c, pool, rec, a);
}

void launch_defenders(UpdateCtx& u) {
    World* w = u.host.frame_world(u.flight.pools);
    if (!w) return;
    UpdateForward fwd(u.host);
    DefenderCtx c{*w, defender_table(*w), fwd};
    c.now = u.flight.g.now;
    c.demons_gate = u.flight.g.demons_gate;
    c.defender_launches = u.f.defender_launches;
    launch_defenders(c);
}

void launch_warning(UpdateCtx& u) {
    World* w = u.host.frame_world(u.flight.pools);
    if (!w) return;
    UpdateForward fwd(u.host);
    DefenderCtx c{*w, defender_table(*w), fwd};
    c.now = u.flight.g.now;
    c.demons_gate = u.flight.g.demons_gate;
    c.defender_launches = u.f.defender_launches;
    launch_warning(c, u.f.launch_warned);
}

}  // namespace is::world
