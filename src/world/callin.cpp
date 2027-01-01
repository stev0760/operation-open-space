// Mid-wave arrivals (callin.h): seg13:0xadbe and seg13:0xae68, ported from the listing
// [BYTES seg13:0xadbe-0xae67 seg13:0xae68-0xb6ef] with the original's 16-bit widths (ADR 0013
// decision 7) and its rand() order.
#include "world/callin.h"


#include "shell/rng.h"
#include "world/flight.h"
#include "world/pilot.h"
#include "world/player_sheet.h"
#include "world/roster.h"
#include "world/ship_entry.h"
#include "world/world.h"

namespace is::world {

namespace {

// The ship pool literal of seg13:0xae68: every pool push is `push 0xe` and every object read goes
// through the pool-14 pointer DGROUP:0x1e30 (pitfalls.md: a literal 14 is not DGROUP:0x9324)
// [BYTES seg13:0xb095 seg13:0xb170 seg13:0xb1a4 seg13:0xb5ca].
constexpr int kPool14 = 14;

bool ship_in_pool14(const World& w, int i) {
    return i >= 0 && i < kShipCount && w.pools.records(kPool14) > i;
}
void set_dword(Dword& d, std::uint32_t v) { d.set(v); }
// The team word of ship k's design (DGROUP:0x970a + 0xad·(ship k +0x4e)).
std::int16_t team_of(const World& w, CallInHost& h, int k) {
    return h.team(w.ships[static_cast<std::size_t>(k)].design_index);
}

// rand() % DGROUP:0x9318 (`cdq; idiv word [0x9318]`, the remainder) [BYTES seg13:0xb0e5-0xb0ef].
// A zero gate count would fault the original's idiv; the port takes gate 0 [DESIGN ADR 0016].
std::int16_t gate_draw(World& w, CallInHost& h) {
    const int r = h.rng().rand();
    if (w.gates == 0) {
        static LogOnce once;
        guard_todo(once, "seg13:0xae68's rand() % DGROUP:0x9318 with no gate", "seg13:0xb0eb");
        return 0;
    }
    return imod16(static_cast<std::int16_t>(r), w.gates);
}

// seg13:0xb0f2-0xb156 (and seg13:0xb34f-0xb3ac, seg13:0xb557-0xb5b1): the object at gate g's
// first post, pool-8 record 2g, moved right by W[g]/2 + post `size` - object `size`/2, W[g] the
// gate's word DGROUP:0x6682 + 0x1c·g; `size` (+0x22) is in pixels and added to world units as the
// original does (ships.md step 3) [BYTES seg13:0xb0fa-0xb156].
void place_at_gate(World& w, ObjectRecord& o, std::int16_t g) {
    const int post = 2 * g;
    if (post < 0 || w.pools.records(kPoolGatePosts) <= post || g >= kMaxGates) {
        static LogOnce once;
        guard_todo(once, "seg13:0xae68's gate post outside the pool-8 records", "seg13:0xb0f2");
        return;
    }
    const ObjectRecord& p = w.pools.rec(kPoolGatePosts, post);
    o.y = p.y;
    o.x = callin_gate_x(p.x, p.size, o.size, w.gate[static_cast<std::size_t>(g)].width);
}

// The goal and order words of an entered ship [BYTES seg13:0xb1a0-0xb1e3 seg13:0xb5fd-0xb640]:
// +0x52 = the activity, +0x54 = 14, +0x56 = the requester, +0x32 = 14, +0x34 = the requester,
// dword +0x94 = now, byte +0xed = 1, +0x58 = `by`, dword +0x98 = now + 5000 (the off-world path;
// the new ship's +0x98 is written at the end), +0x38 = 3, byte +0xcd = the requester's low byte.
void entered_fields(ShipRecord& s, std::int16_t activity, int requester, std::int16_t by,
                    std::uint32_t now, bool order_until) {
    s.order = activity;
    s.order_pool = kPool14;
    s.order_rec = static_cast<std::int16_t>(requester);
    s.goal_pool = kPool14;
    s.goal_rec = static_cast<std::int16_t>(requester);
    set_dword(s.replan_at, now);
    s.one_shot = 1;
    s.order_by = by;
    if (order_until) s.order_until.set(now + 5000u);
    s.goal_act = 3;
    s.called_for = s8(lo8(requester));
}

}  // namespace

Point16 CallInHost::screen_to_world(std::int16_t sx, std::int16_t sy) {
    todo("seg8:0x2bbe, Demon's Gate's screen point to the world (M6)", "seg8:0x2bbe");
    return Point16{sx, sy};
}

std::int16_t& CallInHost::called_in() { return words_.called_in; }
void CallInHost::set_callin_frame(std::uint32_t frame) { words_.callin_frame = frame; }

CallInRequest callin_request(const World& w, CallInHost& h, int ship, int kind,
                             const std::int16_t* team_table, std::int16_t current_crime) {
    CallInRequest q;
    q.refused = true;
    // [BYTES seg13:0xae7c-0xae95]: a race or duel lets only kind 0x15 with byte DGROUP:0xa163 = 8.
    if ((w.kind == kRaceWave || w.kind == kDuelWave) && (kind != kCallInInterceptor || (current_crime & 0xff) != 8)) return q;
    // [BYTES seg13:0xae9c-0xaeac]: 2·Detail + 1 >= DGROUP:0x964c, or kind 0x15.
    if (add16(add16(w.detail, w.detail), 1) < h.called_in() && kind != kCallInInterceptor) return q;
    // [BYTES seg13:0xaeae-0xaeb8]
    if (add16(w.detail, 3) < w.last_ship) return q;
    // [BYTES seg13:0xaeba-0xaec5]
    if (w.handover.demons_gate != 0 && kind != kCallInDemon) return q;
    if (!ship_in_pool14(w, ship)) {
        static LogOnce once;
        guard_todo(once, "seg13:0xae68's requester outside the ship records", "seg13:0xaefb");
        return q;
    }
    const ShipRecord& S = w.ships[static_cast<std::size_t>(ship)];
    // A live ship j < DGROUP:0x9316 of team t already serving the requester (+0xcd = ship)
    // [BYTES seg13:0xaf71-0xafa8 seg13:0xb008-0xb03f].
    const auto served = [&](std::int16_t t) {
        for (int j = 0; j < w.last_ship && j < kShipCount; ++j) {
            const ShipRecord& J = w.ships[static_cast<std::size_t>(j)];
            if (J.alive == 0) continue;
            if (h.team(J.design_index) != t) continue;
            if (J.called_for == ship) return true;
        }
        return false;
    };
    switch (kind) {
    case kCallInInterceptor:  // [BYTES seg13:0xaecd-0xaed2]
        q = {false, 1, 7, 0x16};
        return q;
    case kCallInTerminator:  // [BYTES seg13:0xaee3-0xaee8]
        q = {false, 0, 7, 0x17};
        return q;
    case kCallInHelp: {  // [BYTES seg13:0xaefb-0xafe4]
        if (S.called_for >= 0) return q;
        q.cls = -1;
        q.team = 4;
        q.activity = 1;
        const std::int16_t P = h.team(S.design_index);
        if (P == 2) {
            // word DGROUP:0x3828 = DGROUP:0x3824 + 2·(8·0 + 2), relation[0][2] (`jle`, signed)
            const std::int16_t r02 = team_table ? team_table[2] : std::int16_t{0};
            if (r02 > 50) q.team = 0;
        }
        if (P == 3) q.team = 3;
        if (P == 6) return q;
        // word DGROUP:0x3824 + 2·((T << 3) + P) < 0 refuses [BYTES seg13:0xaf5b-0xaf6c]
        const int ix = (q.team << 3) + P;
        std::int16_t rel = 0;
        if (team_table && ix >= 0 && ix < 64) {
            rel = team_table[ix];
        } else if (team_table) {
            static LogOnce once;
            guard_todo(once, "seg13:0xae68's team table index outside DGROUP:0x3824's 64 words", "seg13:0xaf67");
        }
        if (rel < 0) return q;
        if (served(q.team)) return q;
        // [BYTES seg13:0xafab-0xafe4]
        if (S.goal_act == 1 && q.team == 4) {
            const std::uint8_t b = static_cast<std::uint8_t>(S.reaction);
            if (b == 3 || b == 0xd || b == 8 || b == 0xa) return q;
        }
        q.refused = false;
        return q;
    }
    case kCallInPirates:  // [BYTES seg13:0xafed-0xb03f]
        if (S.called_for >= 0) return q;
        q.cls = -1;
        q.team = 3;
        q.activity = 4;
        if (served(3)) return q;
        q.refused = false;
        return q;
    case kCallInPatrol:  // [BYTES seg13:0xb048-0xb04d]
        q = {false, 2, 7, 0x14};
        return q;
    case kCallInDemon: {  // [BYTES seg13:0xb05d-0xb070]: [bp-0xa] is not written (no scan reads it)
        q.refused = false;
        q.cls = 0;
        q.team = ship_in_pool14(w, w.player) ? team_of(w, h, w.player) : std::int16_t{0};
        q.activity = 4;
        return q;
    }
    default: {
        // No caller passes another kind; the original reads [bp-0xa], [bp-0xe] and [bp-0xc]
        // unwritten [DESIGN ADR 0016].
        static LogOnce once;
        guard_todo(once, "seg13:0xae68 with an unknown kind: its request words are unwritten", "seg13:0xb075");
        q = {false, 0, 0, 0};
        return q;
    }
    }
}

namespace {

// The working words of seg13:0xae68 that its steps share.
struct CallInWork {
    CallInRequest q;         // the request's class, team and activity
    std::uint32_t now = 0;   // DGROUP:0x1e50
    int k = 0;               // [bp-6], the ship the scan of the wave stands at
};

// How the scan of the ships in the wave ends.
enum class WaveScan { kAnswered,
                      kRefused,
                      kNewShip };

// A waiting officer (team 7) enters through a gate; false when none waits [BYTES
// seg13:0xb075-0xb1ea].
bool send_waiting_officer(World& w, CallInHost& h, const CallInWork& s, int ship, int kind) {
    if (kind == kCallInDemon) {
        // Kind 0x13 for a player of team 7: the scan reads the class [bp-0xa], which kind 0x13
        // leaves unwritten; the port takes 0 [DESIGN ADR 0016] [BYTES seg13:0xb05d-0xb070
        // seg13:0xb0b9].
        static LogOnce once;
        guard_todo(once, "seg13:0xae68 kind 0x13 for team 7 reads the unwritten class [bp-0xa]", "seg13:0xb0b9");
    }
    for (int k = 0; k <= w.last_ship && k < kShipCount; ++k) {
        if (!ship_in_pool14(w, k)) break;
        ObjectRecord& o = w.pools.rec(kPool14, k);
        if (o.state == 0) continue;
        ShipRecord& K = w.ships[static_cast<std::size_t>(k)];
        if (team_of(w, h, k) != s.q.team) continue;
        const std::int16_t c = ship_sb(K, pw::kClass);
        if (c != s.q.cls && s.q.cls != -1) continue;
        if (ship_sb(K, pw::kClass) < 2) h.play(0x70);  // SIRENS [BYTES seg13:0xb0c4-0xb0d7]
        h.purchases(k);                      // seg16:0x3784(k, 1) [BYTES seg13:0xb0d8-0xb0e2]
        place_at_gate(w, o, gate_draw(w, h));
        o.state = 0;                          // [BYTES seg13:0xb160]
        h.sound(0x27, kPool14, k, 1);         // HYPER [BYTES seg13:0xb16c-0xb179]
        h.entered(k);                         // seg12:0x2556(14, k), seg7:0x13b2(2, 14, k)
        entered_fields(K, s.q.activity, ship, static_cast<std::int16_t>(k), s.now, true);
        return true;  // [BYTES seg13:0xb1e7]
    }
    return false;
}

// A ship already in the wave takes the request [BYTES seg13:0xb1ed-0xb3f6].
WaveScan answer_from_wave(World& w, CallInHost& h, CallInWork& s, int ship, int kind) {
    bool stale = false;  // [bp-0x12]
    int& k = s.k;        // [bp-6]
    for (; k <= w.last_ship; ++k) {
        if (!ship_in_pool14(w, k)) {
            static LogOnce once;
            guard_todo(once, "seg13:0xae68's scan past the ship records", "seg13:0xb1ff");
            k = w.last_ship + 1;
            break;
        }
        ObjectRecord& o = w.pools.rec(kPool14, k);
        ShipRecord& K = w.ships[static_cast<std::size_t>(k)];
        if (kind == kCallInHelp) {
            // An off-world, live ship of the requester's own team [BYTES seg13:0xb2f9-0xb3ef].
            if (K.alive == 0 || o.state == 0) continue;
            if (team_of(w, h, k) != team_of(w, h, ship)) continue;
            place_at_gate(w, o, gate_draw(w, h));
            o.state = 0;
            h.sound(0x27, kPool14, k, 1);
            h.entered(k);
            entered_fields(K, s.q.activity, ship, static_cast<std::int16_t>(k), s.now, true);
            return WaveScan::kAnswered;
        }
        if (kind == kCallInDemon) continue;  // [BYTES seg13:0xb2fd]
        if (o.state != 0) continue;           // [BYTES seg13:0xb221-0xb226]
        if (team_of(w, h, k) != s.q.team) continue;
        const std::int16_t c = ship_sb(K, pw::kClass);
        if (c != s.q.cls && s.q.cls != -1) continue;
        if (K.alive == 0) {  // a dead match [BYTES seg13:0xb251-0xb256]
            stale = true;
            continue;
        }
        const std::uint8_t called_for = static_cast<std::uint8_t>(K.called_for);
        if (called_for != 0xff && K.called_for != ship) {  // it serves another requester [BYTES seg13:0xb258-0xb267]
            stale = true;
            continue;
        }
        if (kind == kCallInInterceptor || kind == kCallInTerminator) {
            // Already this requester's with an activity above 0x14 (`jg`) refuses [BYTES seg13:0xb275-0xb289].
            if (K.called_for == ship && K.order > 0x14) return WaveScan::kRefused;
            h.message(K.order_rec, kPool14, k, 0x3f);  // seg3:0x6ec(+0x56, 14, k, 0x3f) [BYTES seg13:0xb28d-0xb2a2]
        }
        // [BYTES seg13:0xb2a5-0xb2da]: no +0x32 / +0x34 / +0x98.
        K.order = s.q.activity;
        K.order_pool = kPool14;
        K.order_rec = static_cast<std::int16_t>(ship);
        K.one_shot = 1;
        K.order_by = static_cast<std::int16_t>(k);
        set_dword(K.replan_at, s.now);
        K.goal_act = 3;
        K.called_for = s8(lo8(ship));
        if (kind == kCallInPirates) h.ship_reaction(k, kPool14, ship, 0xd);  // [BYTES seg13:0xb2de-0xb2f3]
        return WaveScan::kAnswered;
    }
    if (stale) return WaveScan::kRefused;  // [BYTES seg13:0xb3f2-0xb3f6] (correction 52)
    return WaveScan::kNewShip;
}

// Demon's Gate (M6): two more rand(), the distance rand() % (W / 5) + W / 5 and the heading
// rand() % 16, from the player's screen point (object +0x00/+0x02) through seg8:0x2bbe; the point
// goes to ship `n`, [bp-6], the old DGROUP:0x9316 + 1 [BYTES seg13:0xb4c8-0xb555].
void place_near_player(World& w, CallInHost& h, int n) {
    const int r1 = h.rng().rand();
    const std::int16_t w5 = idiv16(w.W, 5);
    std::int16_t dist = 0;
    if (w5 != 0) {
        dist = add16(imod16(static_cast<std::int16_t>(r1), w5), w5);
    } else {
        static LogOnce once;
        guard_todo(once, "seg13:0xae68's Demon's Gate distance with DGROUP:0x90ea / 5 = 0", "seg13:0xb4df");
    }
    const int dir = imod16(static_cast<std::int16_t>(h.rng().rand()), 16);
    if (ship_in_pool14(w, w.player)) {
        const ObjectRecord& P = w.pools.rec(kPool14, w.player);
        // imul word, then `cwd; and dx, 0xf; add ax, dx; sar ax, 4` on the low word
        // [BYTES seg13:0xb502-0xb52e].
        const std::int16_t sx = add16(idiv16(mul16(heading_dx(dir), dist), 16), P.scr_x);
        const std::int16_t sy = add16(idiv16(mul16(heading_dy(dir), dist), 16), P.scr_y);
        const Point16 p = h.screen_to_world(sx, sy);
        if (ship_in_pool14(w, n)) {
            ObjectRecord& B = w.pools.rec(kPool14, n);
            B.x = p.x;
            B.y = p.y;
        } else {
            static LogOnce once;
            guard_todo(once, "seg13:0xae68's Demon's Gate store to ship [bp-6] past the records", "seg13:0xb545");
        }
    }
    h.todo("seg13:0xae68's Demon's Gate arrival (M6)", "seg13:0xb4bf");
}

// One new ship's arrival: its object's start, a gate, the sound and the order words
// [BYTES seg13:0xb46c-0xb47d seg13:0xb4b2-0xb6d8]. `n` is the ship, whose own number goes to its +0x58: the original
// takes it from [bp-6], the old DGROUP:0x9316 + 1.
void arrive_at_gate(World& w, CallInHost& h, const CallInWork& s, int ship, int kind, int n) {
    ObjectRecord& N = w.pools.rec(kPool14, n);
    ShipRecord& NS = w.ships[static_cast<std::size_t>(n)];
    N.src_y = N.gap;  // +0x12 = +0x24 [BYTES seg13:0xb46c-0xb47d]
    N.vanish_state = 0;
    N.owner_pool = -1;  // +0x32
    N.held_pool = -1;
    const std::int16_t g = gate_draw(w, h);  // [BYTES seg13:0xb4b2-0xb4bc]
    if (w.handover.demons_gate != 0) {
        place_near_player(w, h, n);
    } else {
        place_at_gate(w, N, g);  // [BYTES seg13:0xb557-0xb5b1]
    }
    N.state = 0;                    // [BYTES seg13:0xb5be]
    h.sound(0x27, kPool14, n, 1);   // [BYTES seg13:0xb5c4-0xb5d3]
    h.entered(n);                   // [BYTES seg13:0xb5d6-0xb5f1]
    entered_fields(NS, s.q.activity, ship, static_cast<std::int16_t>(n), s.now, false);
    // The new ship's design word +0x42 (DGROUP:0x9714, captures icons) = 0 [BYTES seg13:0xb634-0xb63a].
    if (NS.design_index >= 0 && NS.design_index < kShipCount)
        w.design_ratings[static_cast<std::size_t>(NS.design_index)].captures = 0;
    h.called_in() = add16(h.called_in(), 1);  // DGROUP:0x964c [BYTES seg13:0xb644]
    if (kind == kCallInPirates || kind == kCallInHelp) {
        // [BYTES seg13:0xb64e-0xb6bb]: +0xed = 0, the message, word +0x62 + 2·requester = -300 / 300.
        NS.one_shot = 0;
        h.message(ship, kPool14, n, kind == kCallInPirates ? 0x67 : 0x68);
        if (ship >= 0 && ship < 8)
            NS.attitude[static_cast<std::size_t>(ship)] = kind == kCallInPirates ? std::int16_t{-300} : std::int16_t{300};
        if (kind == kCallInPirates) h.ship_reaction(n, kPool14, ship, 0xd);
    }
    NS.order_until.set(s.now + 5000u);  // [BYTES seg13:0xb6c1-0xb6d8]
}

// A new ship joins the wave at a gate [BYTES seg13:0xb3fa-0xb6e4].
//
// The original brings in the wave's last ship, one alone. When the roster routine has added two (a second Terminator,
// roster_build.cpp build_called_in_ships), the port brings in each in slot order, with a gate draw of its own and its own
// slot in +0x58 [DESIGN ADR 0016]. Where it has added none, the original sets the ship at a gate that was the last one
// before the call, and the call counts as answered [BYTES seg14:0xb66-0xb80 seg13:0xb46c-0xb644]. The port refuses a call
// for which no ship record is free, before anything of it is heard, drawn or counted; that takes an INI `Detail` above 3
// [DESIGN ADR 0019 decision 2].
std::int16_t enter_new_ship(World& w, CallInHost& h, const CallInWork& s, int ship, int kind, int msg) {
    const int first_new = s.k;  // [bp-6] = the old DGROUP:0x9316 + 1
    if (first_new >= kShipCount) {
        static LogOnce once;
        guard_todo(once, "a call-in with no ship record free is refused", "seg14:0xb66");
        return 0;
    }
    h.designs_begin();                 // seg14:0x3eda
    if (kind == kCallInInterceptor) {  // [BYTES seg13:0xb3ff-0xb425]
        if (ship == w.player)
            h.play(0x70);
        else
            h.sound(0x70, kPool14, ship, 1);
    }
    if (msg != -1) h.message(ship, 7, 0, msg);  // seg3:0x6ec(ship, 7, 0, msg) [BYTES seg13:0xb428-0xb43d]
    h.info_paint_now();                         // [BYTES seg13:0xb440-0xb44b]
    h.build_roster(kind == kCallInHelp ? s.q.team : kind);  // seg14:0x0 [BYTES seg13:0xb44e-0xb461]
    h.designs_end();                                        // seg14:0x4074
    const int last = w.last_ship;                           // DGROUP:0x9316 after seg14:0x0
    if (last < first_new || !ship_in_pool14(w, last)) {
        static LogOnce once;
        guard_todo(once, "a call-in that has built no ship is refused", "seg13:0xb46c");
        return 0;
    }
    w.budget_spent = add16(w.budget_spent, 10);  // [BYTES seg13:0xb462]
    for (int n = first_new; n <= last; ++n) arrive_at_gate(w, h, s, ship, kind, n);
    h.set_callin_frame(h.frames());  // DGROUP:0x8e2c = DGROUP:0x1e68 [BYTES seg13:0xb6dc-0xb6e0]
    return 2;
}

}  // namespace

std::int16_t call_in_request(World& w, CallInHost& h, int ship, int kind, int msg,
                             const std::int16_t* team_table, std::int16_t current_crime) {
    CallInWork s;
    s.q = callin_request(w, h, ship, kind, team_table, current_crime);
    if (s.q.refused) return 0;  // [BYTES seg13:0xae97]
    s.now = h.now();  // DGROUP:0x1e50
    if (s.q.team == 7 && send_waiting_officer(w, h, s, ship, kind)) return 1;  // [BYTES seg13:0xb1e7]
    switch (answer_from_wave(w, h, s, ship, kind)) {
    case WaveScan::kAnswered: return 1;
    case WaveScan::kRefused: return 0;
    case WaveScan::kNewShip: break;
    }
    return enter_new_ship(w, h, s, ship, kind, msg);
}

std::int16_t call_in(World& w, CallInHost& h, int ship, int kind, int msg, std::uint32_t* music_due,
                     const std::int16_t* team_table, std::int16_t current_crime) {
    const std::int16_t r = call_in_request(w, h, ship, kind, msg, team_table, current_crime);
    if (r == 0) return 0;  // [BYTES seg13:0xadd9-0xaddb]
    // [BYTES seg13:0xaddf-0xae41]: the switch subtracts on AL, so it sorts the low byte below 0x16.
    std::int16_t t = 2;
    std::int16_t ax = static_cast<std::int16_t>(kind);
    const auto k16 = static_cast<std::uint16_t>(kind);
    if (k16 == 0x16 || k16 > 0x16) {
        t = 2;
    } else if (kind == kCallInPirates || kind == kCallInDemon || kind == kCallInTerminator) {
        t = 7;
    } else if (kind == kCallInHelp) {
        ax = w.player;  // [BYTES seg13:0xade9]
        if (ship == w.player) {
            t = 8;
        } else if (ship_in_pool14(w, w.player)) {
            const ShipRecord& P = w.ships[static_cast<std::size_t>(w.player)];
            if (P.goal_pool != 0xe) {
                t = -1;
            } else {
                ax = static_cast<std::int16_t>(ship);  // [BYTES seg13:0xae03]
                t = (P.goal_rec == ship && P.goal_act == 1) ? std::int16_t{7} : std::int16_t{-1};
            }
        } else {
            t = -1;
        }
    }
    if (t == -1) return ax;  // [BYTES seg13:0xae43-0xae47]
    h.music(t, 0);           // seg10:0x7480(t, 0) [BYTES seg13:0xae49-0xae4e]
    const std::uint32_t due = h.now() + 12000u;  // [BYTES seg13:0xae53-0xae5d]
    if (music_due) *music_due = due;
    return static_cast<std::int16_t>(due & 0xffffu);
}

// ---- the program's call-in

namespace {

class LinkedCallInHost final : public CallInHost {
public:
    explicit LinkedCallInHost(World& w) : w_(w) {}
    shell::Rng& rng() override { return world_rng(w_); }
    std::int16_t team(int design) override {
        if (callin_links(w_).team) return callin_links(w_).team(design);
        // DGROUP:0x970a + 0xad·n, World::design_ratings[n].team (rating.h) [DESIGN: the port holds
        // designs 0 ... 7].
        if (design >= 0 && design < kShipCount) return w_.design_ratings[static_cast<std::size_t>(design)].team;
        return 0;
    }
    void play(int id) override {
        if (callin_links(w_).play) return callin_links(w_).play(id);
        todo("seg10:0x744c for the call-in", "seg10:0x744c");
    }
    void sound(int id, int pool, int rec, int mode) override {
        if (callin_links(w_).sound) return callin_links(w_).sound(id, pool, rec, mode);
        todo("seg10:0x754a for the call-in", "seg10:0x754a");
    }
    void music(int track, int flag) override {
        if (callin_links(w_).music) return callin_links(w_).music(track, flag);
        todo("seg10:0x7480 for the call-in", "seg10:0x7480");
    }
    void message(int recipient, int pool, int rec, int code) override {
        if (callin_links(w_).message) return callin_links(w_).message(recipient, pool, rec, code);
        todo("seg3:0x6ec for the call-in", "seg3:0x6ec");
    }
    void purchases(int ship) override {
        purchase_pass(w_, ship, 1);  // seg16:0x3784(k, 1) (roster.h)
    }
    void entered(int ship) override {
        if (sprite_links(w_).ship_entered) return sprite_links(w_).ship_entered(ship);
        todo("seg12:0x2556 and seg7:0x13b2 for the call-in without the drawing side", "seg7:0x13b2");
    }
    void build_roster(int mode) override {
        const CallInLinks& links = callin_links(w_);
        if (!links.build_roster) return todo("seg14:0x0(mode) for the call-in unbound", "seg14:0x0");
        links.build_roster(mode);
        // seg14:0x0 stores DGROUP:0x9316 [BYTES seg14:0xa23], and what comes after it in the frame reads
        // the new value: the ship loop's bound at every pass, the pool counts [BYTES seg13:0xcfc seg13:0x3a-0x48].
        if (links.last_ship)
            if (std::int16_t* const of_frame = links.last_ship()) *of_frame = w_.last_ship;
    }
    void info_paint_now() override {
        if (callin_links(w_).info_paint_now) return callin_links(w_).info_paint_now();
        todo("seg11:0x238e(DGROUP:0xa7c, 0) for the call-in", "seg11:0x238e");
    }
    void ship_reaction(int ship, int pool, int rec, int kind) override {
        if (callin_links(w_).ship_reaction) return callin_links(w_).ship_reaction(ship, pool, rec, kind);
        todo("seg4:0x8346 for the call-in", "seg4:0x8346");
    }
    Point16 screen_to_world(std::int16_t sx, std::int16_t sy) override {
        if (callin_links(w_).screen_to_world) return callin_links(w_).screen_to_world(sx, sy);
        return CallInHost::screen_to_world(sx, sy);
    }
    std::uint32_t now() override { return callin_links(w_).now ? callin_links(w_).now() : 0u; }
    std::uint32_t frames() override { return callin_links(w_).frames ? callin_links(w_).frames() : 0u; }
    std::int16_t& called_in() override {
        if (callin_links(w_).called_in)
            if (std::int16_t* p = callin_links(w_).called_in()) return *p;
        return CallInHost::called_in();
    }
    void set_callin_frame(std::uint32_t frame) override {
        if (callin_links(w_).callin_frame)
            if (std::uint32_t* p = callin_links(w_).callin_frame()) {
                *p = frame;
                return;
            }
        CallInHost::set_callin_frame(frame);
    }
    void todo(const std::string& what, const char* address) override {
        if (callin_links(w_).todo) callin_links(w_).todo(what, address);
    }

private:
    World& w_;
};

}  // namespace

std::unique_ptr<CallInHost> make_callin_host(World& w) { return std::make_unique<LinkedCallInHost>(w); }

std::int16_t call_in_program(World& w, int ship, int kind, int msg) {
    CallInLinks& l = callin_links(w);
    std::int16_t* table = l.team_table ? l.team_table() : nullptr;
    const std::int16_t current_crime = l.current_crime ? l.current_crime() : std::int16_t{0};
    std::uint32_t* due = l.music_due ? l.music_due() : nullptr;
    return call_in(w, linked_callin_host(w), ship, kind, msg, due, table, current_crime);
}

}  // namespace is::world
