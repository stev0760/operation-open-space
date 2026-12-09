// VIRUSES: seg12:0x532c and seg10:0x58ce (viruses.h). M5 stage 5 part B, track VIRUSES. Each step
// cites the original's addresses; the arithmetic is 16-bit where the original's is (ADR 0013
// decision 7).
#include "world/viruses.h"

#include "world/collide.h"
#include "world/flight.h"
#include "world/missile.h"
#include "world/rescale.h"
#include "world/update.h"

namespace is::world {

namespace {

std::int8_t charge_of(const ObjectRecord& o) { return static_cast<std::int8_t>(o.b50); }

// The logging defaults: once per site (world.h guard_todo).
void log_once(bool& once, const char* what, const char* address) { guard_todo(once, what, address); }

// `cmp dword [0x1c2e], now`: high words first (`ja` skips, `jb` takes), then the low words (`jae`
// skips): the clock lies strictly before now, unsigned (verified claim 11) [BYTES
// seg12:0x54dc-0x54ef seg12:0x560b-0x561e].
bool recharge_due(const VirusState& s, std::uint32_t now) { return s.recharge_due < now; }

// The strike search of an on-screen virus with a charge above 20 [BYTES seg12:0x55ff-0x5604
// seg12:0x5343-0x5414] (verified claims 19-23).
void strike_search(UpdateCtx& c, World& w, VirusHost& h, int i) {
    Pools& pools = w.pools;
    // p = 0 ... DGROUP:0x9324, signed (`cmp [bp-8], ax; jg` exits) [BYTES seg12:0x5404-0x540d].
    for (int p = 0; p <= c.flight.g.ship_pool; ++p) {
        if (p >= kPoolCount) {
            // A pool word past the 21 of DGROUP:0x1df8 reads the next table in the original; the
            // port stops and logs once [DESIGN ADR 0016 decision 2].
            static bool once = false;
            log_once(once, "the virus strike search past the 21 pools stops", "seg12:0x540f");
            break;
        }
        // r < word DGROUP:0x9406 + 2p (`cmp [bx+0x9406], ax; jg` goes on), r from 0 for every
        // pool [BYTES seg12:0x540f seg12:0x5346-0x5354]. A count past the storage reads past the
        // block in the original; the port stops at the storage, as the other movers do, and logs
        // once [DESIGN ADR 0016 decision 2].
        if (pools.in_use(p) > pools.records(p)) {
            static bool once = false;
            log_once(once, "the virus strike search stops at a pool's storage (in-use count past it)", "seg12:0x5346");
        }
        for (int r = 0; r < pools.in_use(p) && r < pools.records(p); ++r) {
            const ObjectRecord& T = pools.rec(p, r);
            if (T.state != 0) continue;              // [BYTES seg12:0x5366-0x536b]
            if (p == kPool9) continue;               // [BYTES seg12:0x536d-0x5371]
            if (T.mass == 0) continue;               // [BYTES seg12:0x5373-0x5378]
            if (p == kPoolIcons && T.b53 == 2) continue;  // an icon already virused [BYTES seg12:0x537a-0x538b]
            // seg8:0x285a(T, V): the pushes &[bp-0xa], &[bp-0xc], V.y, V.x, T.y, T.x (Pascal,
            // `retf 0x10`), the distance in cells; dx and dy are not read [BYTES
            // seg12:0x538d-0x53c2].
            const ObjectRecord& V = pools.rec(kPool9, i);
            std::int16_t dx = 0, dy = 0;
            const std::int16_t d = distance_cells(T.x, T.y, V.x, V.y, dx, dy);
            if (!(d < kVirusStrikeRange)) continue;  // `cmp ax, 0xc8; jl` [BYTES seg12:0x53c5-0x53ca]
            if (p != kPoolMissiles && p != kPoolIcons) {
                // rand() % 100 (`cdq; idiv cx`, 16-bit), against the virus's own charge re-read
                // (`mov al, [bx+si+0x50]; cbw`): `jle` leaves the pool without a strike [BYTES
                // seg12:0x53d9-0x53ef] (verified claims 21, 22).
                const std::int16_t r100 = imod16(static_cast<std::int16_t>(c.flight.rng.rand()), 100);
                if (!(static_cast<std::int16_t>(charge_of(pools.rec(kPool9, i))) > r100)) break;
            }
            h.strike(c, w, i, p, r);  // seg11:0xa234(9, i, p, r) [BYTES seg12:0x53f1-0x5401]
            break;                    // to `inc [bp-8]` [BYTES seg12:0x5404]
        }
    }
}

}  // namespace

VirusState& virus_state() {
    static VirusState s;
    return s;
}

std::int16_t virus_key(int i) {
    // `mov al, [bp-4]; cbw; or ah, 9` [BYTES seg12:0x5424-0x5428 seg12:0x559a-0x559e]
    const std::int16_t ax = static_cast<std::int16_t>(static_cast<std::int8_t>(i & 0xff));
    return static_cast<std::int16_t>(static_cast<std::uint16_t>(ax) | 0x900u);
}

std::int16_t virus_spin_step(std::int8_t charge) {
    // AL = the charge, CX keeps it; `cmp al, 0xc; jge` (signed) else AL = 12; `cbw` (listed
    // `cwde`); `or cl, cl; jge` else `neg ax` [BYTES seg12:0x5540-0x5556].
    const std::int8_t al = charge >= kVirusSpinFloor ? charge : kVirusSpinFloor;
    std::int16_t step = static_cast<std::int16_t>(al);
    if (charge < 0) step = sub16(0, step);
    return step;
}

void virus_spin(ObjectRecord& v) {
    v.frame = idiv16(v.angle, kVirusCellAngle);            // [BYTES seg12:0x552a-0x5538]
    v.angle = add16(v.angle, virus_spin_step(charge_of(v)));  // [BYTES seg12:0x555d]
    if (v.angle > kVirusAngleMax) v.angle = 0;             // `jle` keeps [BYTES seg12:0x5565-0x556d]
    if (v.angle < 0) v.angle = kVirusAngleMax;             // `jge` keeps [BYTES seg12:0x557b-0x5582]
}

// ---- VirusHost's defaults

bool VirusHost::shown(int pool, int rec) {
    if (virus_links().shown) return virus_links().shown(pool, rec);
    static bool once = false;
    log_once(once, "the target-display test for a virus (unbound): 0", "seg13:0x59e8");
    return false;
}

LightningHost& VirusHost::lightning() { return linked_lightning_host(); }
BoltState& VirusHost::bolt() { return bolt_state(); }

StrikeOutcome VirusHost::strike(UpdateCtx& c, World& w, int i, int tpool, int trec) {
    LightningCtx lc{w, bolt(), lightning(), c.flight.rng, missile_state().words};
    lc.now = c.flight.g.now;     // DGROUP:0x1e50
    lc.out = c.host.blitter();   // the window DC DGROUP:0x13dc
    lc.dg_943a = &c.f.dg_943a;   // the strike sets DGROUP:0x943a / 0x943c before its dispatch
    lc.dg_943c = &c.f.dg_943c;   //   [BYTES seg11:0xa3f2 seg11:0xa3f9]
    return lightning_strike(lc, kPool9, i, tpool, trec);
}

VirusLinks& virus_links() {
    static VirusLinks l;
    return l;
}

VirusHost& linked_virus_host() {
    static VirusHost h;  // the defaults read virus_links() themselves
    return h;
}

// ---- seg12:0x532c

void move_viruses(UpdateCtx& c, World& w, VirusState& s, VirusHost& h) {
    MoverScope scope(c.host, c);
    Pools& pools = w.pools;
    UpdateHost& u = c.host;
    const std::uint32_t now = c.flight.g.now;  // dword DGROUP:0x1e50
    // i < DGROUP:0x9418, signed, re-read per turn (`mov ax, [0x9418]; cmp [bp-4], ax; jl`)
    // [BYTES seg12:0x533b seg12:0x54bb-0x54c4].
    // A pool-9 in-use count past the storage reads past the block in the original; the port stops
    // at the storage and logs once [DESIGN ADR 0016 decision 2].
    if (pools.in_use(kPool9) > pools.records(kPool9)) {
        static bool once = false;
        log_once(once, "the virus mover stops at pool 9's storage (in-use count past it)", "seg12:0x54bb");
    }
    for (int i = 0; i < pools.in_use(kPool9) && i < pools.records(kPool9); ++i) {
        if (pools.rec(kPool9, i).state != 0) continue;  // [BYTES seg12:0x54d5-0x54da]
        const std::int16_t key = virus_key(i);
        // 1. The recharge [BYTES seg12:0x54dc-0x54f8]: `cmp byte [bx+0x50], 0x64; jge`, `inc byte`.
        {
            ObjectRecord& V = pools.rec(kPool9, i);
            if (recharge_due(s, now) && charge_of(V) < kVirusChargeCap)
                V.b50 = static_cast<std::uint8_t>(V.b50 + 1u);
        }
        // 2. The spin, on screen or shown in a target display [BYTES seg12:0x5500-0x5582].
        if (pools.rec(kPool9, i).on_screen != 0 || h.shown(kPool9, i)) virus_spin(pools.rec(kPool9, i));
        // 3. The move [BYTES seg12:0x5588-0x5597]
        if (pools.rec(kPool9, i).on_screen == 0) {
            // Off screen: three steps on every third frame (`mov cx, 3; cdq; idiv cx; or dx, dx`)
            // [BYTES seg12:0x5417-0x5438].
            if (imod16(c.f.dg_9142, 3) == 0) {
                limit_speed(pools, kVirusSpeedLimit, key);  // seg8:0x1d54(key, 30)
                integrate(c.flight, 3, key);                // seg8:0x1b54(key, 3)
            }
        } else {
            limit_speed(pools, kVirusSpeedLimit, key);  // [BYTES seg12:0x559a-0x55a6]
            integrate(c.flight, 1, key);                // [BYTES seg12:0x55ab-0x55ae]
            ObjectRecord& V = pools.rec(kPool9, i);
            // `imul word [si+0x28]`, the low word [BYTES seg12:0x55bf-0x55dd]
            V.src_x = add16(mul16(add16(V.size, V.gap), V.frame), V.gap);
            V.src_y = V.gap;
            u.draw_sprite(key, 1, kSlotVirus, 0);  // seg8:0xb76(key, 1, DGROUP:0x3a14, 0) [BYTES seg12:0x55e1-0x55ec]
            // The strike search above a charge of 20 (`jg`) [BYTES seg12:0x55f1-0x55ff]
            if (charge_of(pools.rec(kPool9, i)) > kVirusStrikeCharge) strike_search(c, w, h, i);
        }
        // 4. The pair test, both words re-read [BYTES seg12:0x543d-0x54b8] (verified claim 24).
        {
            const ObjectRecord& V = pools.rec(kPool9, i);
            if (V.on_screen == 0 || V.w1c != 0) continue;
        }
        c.f.dg_943a = kPool9;                         // [BYTES seg12:0x5459]
        c.f.dg_943c = static_cast<std::int16_t>(i);   // [BYTES seg12:0x545f-0x5462]
        const std::uint16_t hit = u.collide(key);     // seg8:0x50aa(key) [BYTES seg12:0x5466-0x5476]
        if (hit == 0xffffu) continue;                 // `inc ax; je` [BYTES seg12:0x5479-0x547a]
        CollideCtx x = frame_collide_ctx(c, w);
        ObjectRecord& V = pools.rec(kPool9, i);
        // seg8:0x546c(hit, &+0x0c, &+0x0e, +0x20 + 2, +0x44), the rock mover's push order
        // (collide.h respond takes them from [bp+6] up) [BYTES seg12:0x547c-0x549e].
        const std::int16_t a = respond(x, V.mass, add16(V.extent, 2), &V.vy, &V.vx, hit);
        // seg8:0x5df2(9, i, hit >> 8, hit & 0xff, a), cdecl, both bytes zero-extended
        // (`sub ah, ah` before the first push holds for the second) [BYTES seg12:0x54a3-0x54b8].
        dispatch(x, kPool9, i, hit >> 8, hit & 0xff, a);
    }
    // After the loop, AX still DGROUP:0x9418 (`or ax, ax; je`) [BYTES seg12:0x5607-0x5629].
    if (pools.in_use(kPool9) != 0 && recharge_due(s, now)) s.recharge_due = now + kVirusRechargeMs;
}

void move_viruses(UpdateCtx& c, World& w) { move_viruses(c, w, virus_state(), linked_virus_host()); }

// ---- seg10:0x58ce

void build_virus_cells(Blitter& out, ImageSlotTable& images, std::int16_t enhance, int size_level, int arg,
                       std::int16_t dg_9130) {
    DcId& slot = images[static_cast<std::size_t>(kSlotVirus)];
    // DGROUP:0x3a14 != 0 with DGROUP:0x9130 = 0 returns [BYTES seg10:0x58db-0x58e7].
    if (slot != kDcNone && dg_9130 == 0) return;
    if (dg_9130 != 0) {
        // The seg18 mode's cells DGROUP:0x9656 (252 x 28 scaled by 4 - 3·Size, seg10:0x9962)
        // [BYTES seg10:0x58eb-0x58f7 seg10:0x5a23-0x5ae7] (M6).
        static bool once = false;
        log_once(once, "the seg18 mode's virus cells (DGROUP:0x9656), M6", "seg10:0x58ce");
        return;
    }
    // seg10:0x6c02(340, 3 when DGROUP:0x8fe8 != 0 else 0, -1) into a CreateCompatibleDC [BYTES
    // seg10:0x5909-0x5944]; the `les bx, [0x1e1c]` at seg10:0x58fb loads nothing it reads.
    const DcId src = out.load_graphic(kGraphicVirus, enhance != 0 ? 3 : 0, -1);
    // CreateCompatibleBitmap(DGROUP:0x13dc, 383, 47) in the DC DGROUP:0x3a14 [BYTES
    // seg10:0x5968-0x599e], PatBlt BLACKNESS [BYTES seg10:0x59ba-0x59da].
    slot = out.create_image(kVirusSheetW, kVirusSheetH);
    out.pat_blt(slot, 0, 0, kVirusSheetW, kVirusSheetH, kBlackness);
    // k = 0 ... 8: BitBlt(slot, (5 + 37)·k + 5, 5, 37, 37, src, 37k, 0, SRCCOPY) [BYTES
    // seg10:0x59df-0x5a21].
    for (int k = 0; k < kVirusCells; ++k)
        out.bit_blt(slot, (kVirusCellGap + kVirusCell) * k + kVirusCellGap, kVirusCellGap, kVirusCell, kVirusCell, src,
                    kVirusCell * k, 0, kSrcCopy);
    out.delete_image(src);  // SelectObject back, DeleteDC, DeleteObject [BYTES seg10:0x5aea-0x5b12]
    // seg10:0x6308(0x16, -1, -1, -1) when arg != 0 [BYTES seg10:0x5b17-0x5b26] (M4 s8 SIZE-SITES):
    // slot 0x16 never sets DGROUP:0x740.
    if (arg != 0) {
        std::int16_t dg_740 = 0;
        rescale_image(out, images, kSlotVirus, kDcNone, -1, size_level, dg_740);
    }
}

// ---- seg11:0x6b72-0x6c67

KeyUpExit key_up_exit(std::uint16_t key, std::int16_t dg_95bc, std::int16_t wave_kind, std::uint8_t dg_9eb5,
                      std::uint8_t dg_9eb4, std::uint8_t dg_38c9, std::int16_t dg_934e) {
    constexpr std::uint16_t kEsc = 0x1b, kR = 0x52;
    // ESC, or 'R' with DGROUP:0x95bc = 0 [BYTES seg11:0x6b7b-0x6b8e]
    if (!(key == kEsc || (key == kR && dg_95bc == 0))) return KeyUpExit::kNone;
    // The race's end: kind 6, byte DGROUP:0x9eb5 = 0, byte DGROUP:0x9eb4 != 0, byte DGROUP:0x38c9 !=
    // ':' (0x3a), and the key ESC [BYTES seg11:0x6b91-0x6bb3]
    if (wave_kind == 6 && dg_9eb5 == 0 && dg_9eb4 != 0 && dg_38c9 != 0x3a && key == kEsc) return KeyUpExit::kRaceEnd;
    // [BYTES seg11:0x6c33-0x6c3e]: DGROUP:0x95bc != 0 with ESC; 'R' reaches here only with
    // DGROUP:0x95bc = 0.
    if (dg_95bc != 0 && key == kEsc)
        return dg_934e > 2 ? KeyUpExit::kAbort : KeyUpExit::kHeld;  // `jle` [BYTES seg11:0x6c40-0x6c54]
    return KeyUpExit::kGameOver;  // [BYTES seg11:0x6c5b-0x6c67]
}

}  // namespace is::world
