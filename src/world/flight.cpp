// The flight model and the ship mover (flight.h). Each routine follows the original's
// instructions in address order; the comments cite the addresses the steps come from.
#include "world/flight.h"

#include "base/arith16.h"
#include "world/input.h"
#include "world/world.h"

namespace is::world {

const std::array<std::uint8_t, 91> kSineTable = {
    0, 2, 4, 6, 9, 11, 13, 15, 18, 20, 22, 24, 27, 29, 31, 33, 35, 38, 40,
    42, 44, 46, 49, 51, 53, 55, 57, 59, 61, 63, 65, 67, 69, 71, 73, 74, 76, 78,
    80, 82, 83, 85, 87, 88, 90, 92, 93, 95, 96, 98, 99, 101, 102, 103, 105, 106, 107,
    108, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 119, 120, 121, 122, 122, 123, 123, 124,
    124, 125, 125, 125, 126, 126, 127, 127, 127, 127, 127, 127, 128, 128, 128};

namespace {

std::int16_t table(int i) {
    if (i < 0 || i > 90) return 0;  // outside DGROUP:0xf00 ... 0xf5a [OPEN]
    return kSineTable[static_cast<std::size_t>(i)];
}

// (a + 360) % 360 with a 16-bit add and `idiv` [BYTES seg6:0x71bf-0x71ca].
std::int16_t fold360(std::int16_t a) { return imod16(add16(a, 360), 360); }

// A dword compare `hi ja / jb, lo ja` as the original writes it: d > now, unsigned 32-bit.
bool after(const Dword& d, std::uint32_t now) { return d.get() > now; }

// A pool record by its index words; an index outside the pools reads a zeroed scratch record,
// where the original reads past its block (the goal words of a computer ship are the pilot's,
// so the flight model cannot vouch for them) [DESIGN ADR 0016 decision 2].
const ObjectRecord& goal_object(const Pools& p, int pool, int rec) {
    if (pool < 0 || pool >= kPoolCount || rec < 0 || rec >= p.records(pool)) {
        static LogOnce once;
        guard_todo(once, "a goal object outside its pool reads a zeroed record", "seg11:0x6343");
        static const ObjectRecord none{};
        return none;
    }
    return p.rec(pool, rec);
}

}  // namespace

// [BYTES seg6:0x71cc-0x7203]
std::int16_t sin128(std::int16_t a) {
    const std::int16_t r = fold360(a);
    if (r < 90) return table(r);                        // DGROUP:0xf00 + r
    if (r < 180) return table(180 - r);                 // byte 0xfb4 - r
    if (r < 270) return sub16(0, table(r - 180));       // -byte 0xe4c + r
    return sub16(0, table(360 - r));                    // -byte 0x1068 - r
}

// [BYTES seg6:0x7226-0x725d]
std::int16_t cos128(std::int16_t a) {
    const std::int16_t r = fold360(a);
    if (r < 90) return table(90 - r);                   // byte 0xf5a - r
    if (r < 180) return sub16(0, table(r - 90));        // -byte 0xea6 + r
    if (r < 270) return sub16(0, table(270 - r));       // -byte 0x100e - r
    return table(r - 270);                              // byte 0xdf2 + r
}

// [BYTES seg8:0x35df-0x367b]
std::int16_t magnitude(std::int32_t a, std::int32_t b) {
    const std::int32_t ab = abs32(b);  // [bp-0xa]
    const std::int32_t aa = abs32(a);  // [bp-6]
    std::int32_t g = 0;
    if (aa < ab)
        g = static_cast<std::int32_t>(static_cast<std::uint32_t>(sar32(aa, 1)) +
                                      static_cast<std::uint32_t>(ab));
    else
        g = static_cast<std::int32_t>(static_cast<std::uint32_t>(sar32(ab, 1)) +
                                      static_cast<std::uint32_t>(aa));
    if (g == 0) return 1;  // [BYTES seg8:0x367b]
    // seg5:0x314 is the RTL's 32-bit multiply: the low 32 bits [BYTES seg8:0x3646 seg8:0x3657].
    const std::uint32_t sq = static_cast<std::uint32_t>(b) * static_cast<std::uint32_t>(b) +
                             static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(a);
    const std::int32_t q = static_cast<std::int32_t>(sq) / g;  // idiv ecx
    const std::int32_t r = sar32(static_cast<std::int32_t>(static_cast<std::uint32_t>(q) +
                                                           static_cast<std::uint32_t>(g)),
                                 1);
    return lo16(r);
}

// [BYTES seg8:0x19bf-0x1b46]
std::int16_t direction16(std::int16_t num, std::int16_t den) {
    const std::int32_t n = num;
    const std::int32_t d = den == 0 ? 1 : den;
    const std::int32_t r = static_cast<std::int32_t>(static_cast<std::uint32_t>(n) * 100u) / d;
    const bool pos = n > 0;
    std::int16_t out = 0;
    if (r > 500 || r < -500) out = pos ? 8 : 0;
    if (r < 501 && r > 154) out = pos ? 7 : 15;
    if (r < 155 && r > 65) out = pos ? 6 : 14;
    if (r < 66 && r > 19) out = pos ? 5 : 13;
    if (r < 20 && r > -20) out = den > 0 ? 4 : 12;  // [bp-0xe]: den sign-extended
    if (r < -19 && r > -65) out = pos ? 11 : 3;
    if (r < -64 && r > -154) out = pos ? 10 : 2;
    if (r < -153 && r > -501) out = pos ? 9 : 1;
    return out;
}

// seg8:0x1b54 [BYTES seg8:0x1b62-0x1cb3]
void integrate(FlightCtx& c, std::int16_t steps, std::int16_t pool_rec) {
    const int pool = pool_of(pool_rec);
    const int rec = rec_of(pool_rec);
    ObjectRecord& o = c.pools.rec(pool, rec);
    // The literal pool 14, not DGROUP:0x9324 [BYTES seg8:0x1b72].
    if (pool == 0x0e && o.fixed != 0 && c.g.demons_gate != 0 && c.g.amb_state == 10) return;
    if (o.owner_pool != -1 && pool != 10) c.host.follow_owner(pool, rec);  // seg8:0x1e32
    std::int16_t saved = 0;
    const bool pool5 = pool == c.g.pool5;  // DGROUP:0x9328 [BYTES seg8:0x1bb2-0x1bc0]
    if (pool5) {
        saved = c.g.velocity_divisor;
        c.g.velocity_divisor = 10;
    }
    if (steps == 1) {
        o.x = add16(o.x, o.vx);
        o.y = add16(o.y, o.vy);
    } else {
        o.x = add16(o.x, mul16(o.vx, steps));
        o.y = add16(o.y, mul16(o.vy, steps));
    }
    if (c.g.inner_demon != 0) return;  // seg8:0x1c23 skips the wrap and the restore
    if (o.x > kWorldUnits) o.x = 0;
    if (o.x < 0) o.x = kWorldUnits;
    if (o.y > kWorldUnits) o.y = 0;
    if (o.y < 0) o.y = kWorldUnits;
    if (pool5) c.g.velocity_divisor = saved;  // [BYTES seg8:0x1ca5-0x1cb0]
}

// seg8:0x1d54 [BYTES seg8:0x1d72-0x1e27]
void limit_speed(Pools& pools, std::int16_t limit, std::int16_t pool_rec) {
    ObjectRecord& o = pools.rec(pool_of(pool_rec), rec_of(pool_rec));
    std::int16_t sx = 0, sy = 0, s = 0;
    if (o.vx > 0) {
        s = o.vx;
        sx = 1;
    } else {
        s = sub16(0, o.vx);
        sx = -1;
    }
    if (o.vy > 0) {
        s = add16(s, o.vy);
        sy = 1;
    } else {
        s = sub16(s, o.vy);
        sy = -1;
    }
    if (s < limit) return;
    if (o.vx != 0) o.vx = sub16(o.vx, sx);
    if (o.vy != 0) o.vy = sub16(o.vy, sy);
}

// seg13:0x6716 [BYTES seg13:0x6720-0x6753]
void ship_touched(FlightCtx& c, int ship) {
    if (ship == c.g.player && c.g.autopilot == 0 && c.g.shake_vx == 0) {
        c.host.player_sprite();
        return;
    }
    c.ships[static_cast<std::size_t>(ship)].refresh_at.set(c.g.now - 1u);
}

// seg11:0xb09c [BYTES seg11:0xb0db-0xb100]
void flame(FlightCtx& c, int on, int ship) {
    ObjectRecord& o = c.ship_obj(ship);
    const ShipRecord& s = c.ships[static_cast<std::size_t>(ship)];
    o.flame = on != 0 ? static_cast<std::uint8_t>(idiv16(s.thrust, 20)) : 0;
    c.host.flame_tail(on, ship);
}

// seg4:0x0 [BYTES seg4:0xb-0x68]
void spin(FlightCtx& c, int ship) {
    ObjectRecord& o = c.pools.rec(kPoolShips, ship);  // DGROUP:0x1e30, pool 14 directly
    if (o.angle != 0 && c.g.shake_vx == 0) c.host.player_sprite();
    ShipRecord& s = c.ships[static_cast<std::size_t>(ship)];
    if (s.spin == 0) return;
    o.frame = add16(o.frame, s.spin);
    if (o.frame > 15) o.frame = 0;
    if (o.frame < 0) o.frame = 15;
    c.host.player_sprite();
}

// seg11:0x592a [BYTES seg11:0x5938-0x5aa7]. It runs only on the cadence's add frames (move_ships,
// seg13:0x616-0x688), and the accumulator +0x16 runs whether a key is held or not, so with the
// player's turn word 21 a key held 10 ... 12 frames (a 0.3 s press at 36 frames per second)
// turns 3 or 4 steps by +0x16 at key-down: the oracle turned 4 for Left and 3 for Right in one
// run [BYTES seg13:0x61b seg13:0x654 seg13:0x688] [ORACLE wave-0001] (tests/test_world_flight.cpp).
void turn_input(FlightCtx& c) {
    WaveGlobals& g = c.g;
    if (g.arrow_keys_turn == 0) return;
    if (g.wave_kind == kRaceWave && c.race.started == 0) return;
    if (computer_flies(c.play_mode)) return;
    ShipRecord& s = c.ships[static_cast<std::size_t>(g.player)];
    if (s.no_turn != 0) return;
    if (!(s.lockout.get() < g.now)) return;  // jb seg11:0x5971: lock-out before now
    ObjectRecord& o = c.ship_obj(g.player);
    // VK_RIGHT, then VK_LEFT: both can run (seg11:0x5971, seg11:0x5a0f).
    if (c.keys.test(kVkRight, kMaskDown) || g.joy_right != 0) {
        if (c.keys.test(kVkMenu, kMaskDown)) {  // GetAsyncKeyState(VK_MENU) & 0x8000
            s.spin = add16(s.spin, 1);
            if (s.spin > 1) s.spin = 1;
        } else {
            o.angle = 0;
            s.spin = 0;
            o.frame = add16(o.frame, 1);
            if (o.frame > 15) o.frame = 0;
        }
        if (g.shake_vy == 0) c.host.player_sprite();  // seg11:0x5a04
        g.turned = 1;                                // DGROUP:0x9138
    }
    if (c.keys.test(kVkLeft, kMaskDown) || g.joy_left != 0) {
        if (c.keys.test(kVkMenu, kMaskDown)) {
            s.spin = sub16(s.spin, 1);
            if (s.spin < -1) s.spin = -1;
        } else {
            o.angle = 0;
            s.spin = 0;
            o.frame = sub16(o.frame, 1);
            if (o.frame < 0) o.frame = 15;
        }
        if (g.shake_vy == 0) c.host.player_sprite();  // seg11:0x5aa2
        g.turned = 1;
    }
}

// The go flag [BYTES seg11:0x5b30-0x5c1c]
bool go_flag(const ShipRecord& s, const WaveGlobals& g, std::int16_t mode, bool action_player) {
    bool go = s.thruster_health != 0;
    if (s.thruster_health < 50) {
        const bool kind67 = g.wave_kind == kRaceWave || g.wave_kind == kDuelWave;
        if ((!kind67 || s.fuel > 50) && g.cycle < 4) go = false;
    }
    if (s.fuel < 50) {
        go = false;
        std::int16_t f = idiv16(s.fuel, 12);
        if (f < 2) f = 2;
        if (!(f < idiv16(g.cycle, 2)) || mode == 1) go = true;
        if (!action_player && s.goal_pool == 4 && s.goal_act == 2) go = true;
    }
    if (after(s.lockout, g.now)) {
        go = false;
    } else if (g.wave_kind == kRaceWave) {
        // +0x84 + 400 > now (32-bit add with carry) [BYTES seg11:0x5c03-0x5c1a]
        const std::uint32_t t = s.lockout.get() + 400u;
        if (t > g.now) go = false;
    }
    return go;
}

// [BYTES seg11:0x6630-0x66a9]
std::int16_t thrust_force(const ShipRecord& s, std::int16_t thrusters_powerup) {
    std::int16_t t = s.thrust;
    if (s.roster_index != -1) {
        // (lo16((b + 10) * 10) * T) / 100, the product 32-bit, seg5:0x110 [BYTES seg11:0x6652-0x665c]
        const std::int16_t f = mul16(add16(thrusters_powerup, 10), 10);
        const std::int32_t p = static_cast<std::int32_t>(f) * static_cast<std::int32_t>(t);
        t = lo16(div32(p, 100));
    }
    if (s.thruster_health == 0 || s.fuel == 0) {
        t = idiv16(t, 3);
    } else if (s.thruster_health < 35) {
        t = sub16(t, sar16(mul16(sub16(40, s.thruster_health), t), 6));
    }
    if (t < 1) t = 1;
    return t;
}

// [BYTES seg11:0x66b3-0x6713]
Dv thrust_dv(std::int16_t heading, std::int16_t t, std::int16_t k, std::int16_t drag,
             std::int16_t mass, std::int16_t vx, std::int16_t vy) {
    Dv d;
    const std::int16_t ax = sub16(mul16(mul16(heading_dx(heading), t), k), mul16(drag, vx));
    d.dx = mass == 0 ? 0 : idiv16(ax, mass);  // m = 0 traps in the original [OPEN]
    const std::int16_t ay = sub16(mul16(mul16(heading_dy(heading), t), k), mul16(drag, vy));
    d.dy = mass == 0 ? 0 : idiv16(ay, mass);
    return d;
}

// [BYTES seg11:0x6120-0x6282]
Dv drift_dv(std::int16_t heading, std::int16_t drag, std::int16_t mass, std::int16_t vx,
            std::int16_t vy, bool autopilot) {
    const std::int32_t sp = magnitude(vx, vy);           // seg8:0x35d0, cdq
    const std::int16_t dir = direction16(vy, vx);        // seg8:0x19b0(num = vy, den = vx)
    const std::int16_t a = add16(mul16(sub16(0, sub16(heading, dir)), 23), 360);
    const std::int32_t d32 = drag;
    std::int16_t along = 0, across = 0;
    {
        const std::int32_t den = static_cast<std::int32_t>(static_cast<std::uint32_t>(
                                                               static_cast<std::int32_t>(mass))
                                                           << 9);
        const std::uint32_t num = static_cast<std::uint32_t>(static_cast<std::int32_t>(cos128(a))) *
                                  static_cast<std::uint32_t>(d32) * static_cast<std::uint32_t>(sp);
        along = den == 0 ? 0 : lo16(div32(static_cast<std::int32_t>(num), den));
    }
    {
        const std::int32_t den = static_cast<std::int32_t>(mass) * 178;  // imul word: 32-bit
        const std::uint32_t num = static_cast<std::uint32_t>(static_cast<std::int32_t>(sin128(a))) *
                                  static_cast<std::uint32_t>(d32) * static_cast<std::uint32_t>(sp);
        across = den == 0 ? 0 : lo16(div32(static_cast<std::int32_t>(num), den));
    }
    if (autopilot) {  // [BYTES seg11:0x621c-0x6234]
        along = idiv16(shl16(along, 2), 3);
        across = idiv16(shl16(across, 2), 3);
    }
    const int h4 = imod16(add16(heading, 4), 16);
    Dv d;
    d.dx = idiv16(add16(mul16(heading_dx(heading), along), mul16(heading_dx(h4), across)), -20);
    d.dy = idiv16(add16(mul16(heading_dy(heading), along), mul16(heading_dy(h4), across)), -20);
    return d;
}

namespace {

constexpr int kSoundScreech = 0x28;            // [BYTES seg11:0x6832]
constexpr std::int32_t kSkidForce = 2950;      // no screech up to it, 0xb86 [BYTES seg11:0x67d8]
constexpr std::int16_t kSkidOdds = 1000;       // the roll's span [BYTES seg11:0x6805]
constexpr std::int16_t kSkidSure = 3100;       // and its floor, 0xc1c [BYTES seg11:0x680d]
constexpr std::uint32_t kSkidQuietMs = 1500;   // [BYTES seg11:0x6840]

// seg11:0x6730-0x6846, a thrust across the ship's way in a race can make it screech. `dv` is what the thrust has added to
// the velocity (vx, vy), and `mult` its multiplier. The part of it across the old way, times the ship's mass and a third of
// that for an OverThruster's burst, has to be above kSkidForce, and the ship faster than five times that part: then the
// roll is drawn, and heard or not nothing screeches for 1500 ms.
void skid(FlightCtx& c, int ship, Dv dv, std::int16_t mult, std::int16_t vx, std::int16_t vy) {
    if (c.g.wave_kind != kRaceWave || c.race.skid_due >= c.g.now || c.race.phase != kRaceRuns) return;  // [BYTES seg11:0x6730-0x674b]
    const std::int32_t speed = magnitude(vx, vy);  // seg8:0x35d0
    const std::int32_t cross = sub32(mul32(dv.dy, vx), mul32(dv.dx, vy));
    const std::int32_t across = div32_or_zero(cross, speed);  // `idiv ecx` [BYTES seg11:0x676a-0x6789]
    std::int32_t force = mul32(across, c.ship_obj(ship).mass);
    if (mult > 2) force = div32(force, 3);
    force = abs32(force);
    if (!(force > kSkidForce)) return;
    if (!(abs32(mul32(across, 5)) < speed)) return;  // [BYTES seg11:0x67dd-0x67fe]
    const std::int16_t roll = add16(imod16(shell::rand_word(c.rng), kSkidOdds), kSkidSure);
    if (roll < force) c.host.sound(kSoundScreech, kPoolShips, ship, 1);
    c.race.skid_due = c.g.now + kSkidQuietMs;
}

}  // namespace

// seg11:0x63b4 [BYTES seg11:0x63c3-0x6865]
void thrust(FlightCtx& c, std::int16_t mode, int ship) {
    WaveGlobals& g = c.g;
    if (g.amb_state >= 1 && g.amb_state <= 6 && ship == g.served_ship && g.inner_demon == 0) return;
    ShipRecord& s = c.ships[static_cast<std::size_t>(ship)];
    ObjectRecord& o = c.ship_obj(ship);
    // Flame on, at most once per 250 ms [BYTES seg11:0x63e2-0x6440].
    if (!(s.flame_until.get() >= g.now)) {
        s.flame_until.set(g.now + 250u);
        if (s.thrusting == 0) {
            s.thrusting = 1;
            flame(c, 1, ship);
            o.angle = 0;
            s.spin = 0;
            ship_touched(c, ship);
        }
    }
    // The OverThruster [BYTES seg11:0x6446-0x65e2].
    const std::uint16_t ctrl = computer_flies(c.play_mode) ? 0 : c.keys.async(kVkControl);
    if (ship == g.player && g.joy_overthrust != 0) g.overthrust_requested = 1;
    if (s.overthrust_cool < 4) {
        const bool ctrl_hit = (ctrl & 0x8000) != 0 && ship == g.player;
        if ((ctrl_hit || g.overthrust_requested != 0) && s.fuel >= 30) {
            if (o.on_screen != 0) {
                c.host.sound(0x29, g.ship_pool, ship, 1);
                for (BurstEntry& e : g.burst) {  // 10 x 4 entries, stride 0x16 [BYTES seg11:0x64dd-0x64ef]
                    e.age = 0;  // DGROUP:0x5b34
                    e.ex = -100;  // dword DGROUP:0x5b2c = 0xff9cff9c
                    e.ey = -100;
                }
                g.burst_pool = g.ship_pool;
                g.burst_rec = static_cast<std::int16_t>(ship);
                g.burst_count = 0;
                if (computer_flies(c.play_mode) && c.play_mode != PlayMode::kVirusedAction && ship == g.player && s.est_app == 5 &&
                    s.est_pool == 8) {
                    c.host.command_mode_line();  // seg11:0x6544-0x65a2
                }
                if (s.overthrust_cool != 0 && !c.action_player(ship))
                    s.overthrust_cool = 0x1c;
                else
                    s.overthrust_cool = 8;
            }
            s.thrust_mult = 5;
            s.fuel = sub16(s.fuel, 25);
        }
    }
    std::int16_t t = 0, k = 0;
    if (mode != 1) {
        const std::int16_t h = o.frame;
        const std::int16_t m = o.mass;
        k = s.thrust_mult;
        if (k > 1 && s.est_app == 5) k = add16(k, 2);
        t = thrust_force(s, s.roster_index != -1 ? c.host.thrusters_powerup(s.roster_index) : 0);
        const std::int16_t vx = o.vx, vy = o.vy;  // [bp - 0x1a], [bp - 0x18] [BYTES seg11:0x66c9-0x66ce]
        const Dv d = thrust_dv(h, t, k, s.drag, m, vx, vy);
        o.vx = add16(vx, d.dx);
        o.vy = add16(vy, d.dy);
        skid(c, ship, d, k, vx, vy);
    }
    // Mode 1 reaches the store with T ([bp - 0x14]) and k ([bp - 0x10]) never written in that
    // call, so the original's +0x2f is stale stack; the port uses 0 (world.md "Flame length")
    // [BYTES seg11:0x65e7 seg11:0x684a] [DESIGN no ADR yet].
    o.flame = static_cast<std::uint8_t>(idiv16(mul16(t, k), 20));  // [BYTES seg11:0x684a-0x6865]
}

// seg11:0x6874 [BYTES seg11:0x6883-0x6a9a]
void brake(FlightCtx& c, int ship) {
    WaveGlobals& g = c.g;
    ObjectRecord& o = c.ship_obj(ship);
    if (o.vx == 0 && o.vy == 0) return;
    o.angle = 0;
    ShipRecord& s = c.ships[static_cast<std::size_t>(ship)];
    if (!(s.flame_until.get() >= g.now)) {
        s.flame_until.set(g.now + 250u);
        if (s.thrusting != 0) {
            s.thrusting = 0;
            flame(c, 0, ship);
        }
    }
    const std::int16_t m = o.mass;
    // B = m/30 + T0/8 + D + 30, 16-bit [BYTES seg11:0x6909-0x693b]
    const std::int16_t b =
        add16(add16(add16(idiv16(m, 30), idiv16(s.thrust, 8)), s.drag), 30);
    std::int16_t dvx = 0, dvy = 0;
    if (m != 0) {
        dvx = sub16(0, lo16(div32(static_cast<std::int32_t>(b) * o.vx, m)));
        dvy = sub16(0, lo16(div32(static_cast<std::int32_t>(b) * o.vy, m)));
    }
    if (abs16(o.vx) < abs16(dvx)) dvx = sub16(0, o.vx);
    if (abs16(o.vy) < abs16(dvy)) dvy = sub16(0, o.vy);
    if (dvx == 0 && dvy == 0) {
        if (o.vx > 0) dvx = -1;
        else if (o.vx < 0) dvx = 1;
        if (o.vy > 0) dvy = -1;
        else if (o.vy < 0) dvy = 1;
    }
    o.vx = add16(o.vx, dvx);
    o.vy = add16(o.vy, dvy);
}

// seg11:0x5ab6 [BYTES seg11:0x5ac5-0x63a8]
void thrust_step(FlightCtx& c, std::int16_t mode, int ship) {
    WaveGlobals& g = c.g;
    if (g.wave_kind == kRaceWave && c.race.started == 0) return;
    const bool action = c.action_player(ship);
    bool auto_flag = false;  // [bp-0x1c]
    if (!action && g.amb_state == 0 && ship == g.served_ship) auto_flag = true;
    if (g.autopilot != 0 && ship == g.player) auto_flag = true;
    if (ship == g.served_ship && g.amb_state >= 3 && g.amb_state <= 6 && g.inner_demon == 0) return;
    ShipRecord& s = c.ships[static_cast<std::size_t>(ship)];
    ObjectRecord& o = c.ship_obj(ship);
    const bool go = go_flag(s, g, mode, action);
    // Multiplier decay [BYTES seg11:0x5c26-0x5c33]
    s.thrust_mult = sub16(s.thrust_mult, 1);
    if (s.thrust_mult < 1) s.thrust_mult = 1;
    if (mode == 2) {
        g.overthrust_requested = 1;
        mode = 1;
    } else {
        g.overthrust_requested = 0;
    }
    bool no_thrust = false;  // [bp-0x1a]
    bool flag = true;        // [bp-0x1e]
    if (s.no_cap != 0 && s.thruster_health > 75) flag = false;  // byte +0x61 [BYTES seg11:0x5c5d-0x5c6b]
    if (s.goal_pool == 12) flag = true;
    if (g.wave_kind == kRaceWave) flag = o.race_status != 0;
    if (action || !flag) {
        if (g.wave_kind != kRaceWave && s.drag != 0)
            s.laps = idiv16(mul16(s.thrust, 19), s.drag);  // +0xda [BYTES seg11:0x5cc1-0x5cd0]
    } else {
        computer_cap(c, ship, mode, no_thrust);  // [BYTES seg11:0x5cd7-0x5f11]
    }
    if (auto_flag) {  // [BYTES seg11:0x5f1d-0x5f75]
        std::int16_t v = idiv16(s.laps, 2);
        if (v > 40) v = 40;
        s.laps = v;
        no_thrust = true;
        if (abs16(o.vx) > 30 || abs16(o.vy) > 30) mode = 1;
    }
    // Brake or thrust [BYTES seg11:0x5f7a-0x600b]
    const bool down = c.keys.test(kVkDown, kMaskDownOrPressed);
    if ((down && player_flies(c.play_mode) && ship == g.player && go) || (mode == 5 && go)) {
        brake(c, ship);
        escort_slowdown(c, ship);  // jmp seg11:0x62ed [BYTES seg11:0x5faf]
        return;
    }
    const bool up = c.keys.test(kVkUp, kMaskDownOrPressed) || g.joy_thrust != 0;
    if (up && player_flies(c.play_mode) && mode == 4 && go && !no_thrust) {
        thrust(c, mode, ship);
        escort_slowdown(c, ship);  // jmp seg11:0x62ed [BYTES seg11:0x5fe6]
        return;
    }
    if (((s.thrusting != 0 && mode == 3) || mode == 1) && go && !no_thrust) {
        thrust(c, mode, ship);
        escort_slowdown(c, ship);  // seg11:0x600b jumps to seg11:0x5fde [BYTES seg11:0x5fe6]
        return;
    }
    // Drift and drag [BYTES seg11:0x600d-0x62e9]
    if (s.tumbling != 0 && g.inner_demon == 0) {
        escort_slowdown(c, ship);  // je seg11:0x62ed [BYTES seg11:0x601e]
        return;
    }
    if (s.thrusting != 0) {
        s.thrusting = 0;
        flame(c, 0, ship);
        ship_touched(c, ship);
    }
    const std::int16_t d = s.drag;
    const std::int16_t m = o.mass;
    Dv dv;
    if (g.inner_demon != 0) {
        const std::int16_t m4 = shl16(m, 2);
        if (m4 != 0) {
            dv.dx = sub16(0, idiv16(mul16(d, o.vx), m4));
            dv.dy = sub16(0, idiv16(mul16(o.vy, d), m4));
        }
    } else if (g.braking != 0 && c.action_player(ship)) {
        if (m != 0) {
            const std::int16_t c0 = sub16(sub16(sub16(idiv16(m, -60), idiv16(s.thrusting, 8)), d), 30);
            dv.dx = idiv16(mul16(c0, o.vx), m);
            dv.dy = idiv16(mul16(c0, o.vy), m);
        }
    } else if (g.detail > 2) {
        dv = drift_dv(o.frame, d, m, o.vx, o.vy, no_thrust);
    } else {
        const std::int16_t m8 = shl16(m, 3);
        if (m8 != 0) {
            dv.dx = sub16(0, idiv16(mul16(o.vx, d), m8));
            dv.dy = sub16(0, idiv16(mul16(o.vy, d), m8));
        }
    }
    o.vx = add16(o.vx, dv.dx);
    o.vy = add16(o.vy, dv.dy);
    escort_slowdown(c, ship);  // falls through to seg11:0x62ed [BYTES seg11:0x62e9]
}

// seg11:0x5cd7-0x5f11 [BYTES seg11:0x5cd7-0x5f11]
void computer_cap(FlightCtx& c, int ship, std::int16_t& mode, bool& no_thrust) {
    WaveGlobals& g = c.g;
    ShipRecord& s = c.ships[static_cast<std::size_t>(ship)];
    ObjectRecord& o = c.ship_obj(ship);  // DGROUP:0x1df8 + 4·DGROUP:0x9324 [BYTES seg11:0x5d34]
    // +0xda = 120 for team 5 (SPEED DEMONS), else 90 [BYTES seg11:0x5cdc-0x5cf6]
    s.laps = c.host.design_kind(s.design_index) == 5 ? 120 : 90;
    if (g.detail > 1) {
        // The special places' rings [BYTES seg11:0x5d03-0x5de9] (s3-tick-verify.md Omission):
        // the first k whose ring the ship is near scales the cap once, then the loop ends.
        const std::int16_t n = c.host.special_places();
        for (std::int16_t k = 0; k < n; ++k) {
            const RingPlace pl = c.host.special_place(k);
            std::int16_t dx = 0, dy = 0;
            // seg8:0x285a(own position, place's DGROUP:0x4f36 dword): the place pushed last
            // [BYTES seg11:0x5d9f-0x5db1]
            const std::int16_t d = distance_cells(pl.x, pl.y, o.x, o.y, dx, dy);
            const std::int16_t r = sar16(pl.radius, 3);  // [BYTES seg11:0x5db9-0x5dbd]
            if (!(add16(r, 100) > d)) continue;           // `jle` next [BYTES seg11:0x5dc5-0x5dc8]
            if (sub16(r, 40) < d && add16(r, 40) > d)     // [BYTES seg11:0x5dcc-0x5dda]
                s.laps = idiv16(mul16(s.laps, 7), 3);     // [BYTES seg11:0x5de4 seg11:0x5d15-0x5d1b]
            else
                s.laps = idiv16(add16(s.laps, s.laps), 3);  // [BYTES seg11:0x5d0f-0x5d1b]
            break;
        }
    }
    // seg11:0x5d1f: the Action-mode player leaves here; thrust_step never sends it [BYTES seg11:0x5d1f-0x5d2c]
    if (c.action_player(ship)) return;
    // |vx| + |vy| against the cap [BYTES seg11:0x5d30-0x5d68]
    const std::int16_t sum = add16(abs16(o.vx), abs16(o.vy));
    if (!(sum > s.laps)) return;
    if (g.crowding < 30) {                                       // [BYTES seg11:0x5d6c-0x5d78]
        s.laps = quarter16(mul16(s.laps, 5));
    } else if (g.crowding > 70 && g.crowding < 100) {             // [BYTES seg11:0x5dec-0x5e0c]
        s.laps = idiv16(shl16(s.laps, 2), 5);
    } else if (!(g.crowding < 100)) {                            // [BYTES seg11:0x5e0e-0x5e28]
        s.laps = quarter16(mul16(s.laps, 3));
    }
    s.laps = quarter16(mul16(s.laps, 3));                         // [BYTES seg11:0x5e2c-0x5e3f]
    if (g.size == 2) {
        s.laps = idiv16(shl16(s.laps, 2), 5);                   // [BYTES seg11:0x5e43-0x5e53]
    } else if (g.size == 0) {
        s.laps = quarter16(mul16(s.laps, 5));                     // [BYTES seg11:0x5e55-0x5e6f]
    }
    if (s.turn > 30)                                            // [BYTES seg11:0x5e73-0x5e8e]
        s.laps = idiv16(mul16(s.laps, 35), add16(s.turn, 10));
    // sp = seg8:0x35d0(vx, vy), cdecl with sign-extended dwords [BYTES seg11:0x5e92-0x5ebd]
    const std::int16_t sp = magnitude(o.vx, o.vy);
    if (s.laps >= sp) return;  // `jge` [BYTES seg11:0x5ec5-0x5ec9]
    // seg8:0x19b0(den = vx, num = vy) [BYTES seg11:0x5ed8-0x5ee2]
    const std::int16_t h = direction16(o.vy, o.vx);
    if (o.frame == h) {
        // (3·sp) / 2 toward zero, a 16-bit product: above it only for sp >= 10923, where the
        // product wraps (s3-tick-verify.md claim 42) [BYTES seg11:0x5efb-0x5f0f]
        const std::int16_t p = mul16(sp, 3);
        const std::int16_t half = sar16(sub16(p, p < 0 ? -1 : 0), 1);
        if (s.laps > half) {
            no_thrust = true;  // [bp-0x1a] = 1
            return;
        }
    }
    mode = 5;  // [bp+6] = 5: the brake [BYTES seg11:0x5f11]
}

// seg11:0x62ed [BYTES seg11:0x62ed-0x63a4]
void escort_slowdown(FlightCtx& c, int ship) {
    if (c.action_player(ship)) return;  // [BYTES seg11:0x62ed-0x62fa]
    const ShipRecord& s = c.ships[static_cast<std::size_t>(ship)];
    if (s.est_app != 2 || s.goal_act != 3) return;  // [BYTES seg11:0x6301-0x630d]
    if (s.order != 0 && s.order != 2) return;  // [BYTES seg11:0x6312-0x631e]
    ObjectRecord& o = c.ship_obj(ship);
    const ObjectRecord& t = goal_object(c.pools, s.goal_pool, s.goal_rec);
    std::int16_t dx = 0, dy = 0;
    // seg8:0x285a(goal position, own position): own pushed last [BYTES seg11:0x6349-0x6364]
    const std::int16_t d = distance_cells(o.x, o.y, t.x, t.y, dx, dy);
    if (!(d < 400)) return;  // `jge` [BYTES seg11:0x6369-0x636c]
    o.vx = quarter16(mul16(o.vx, 3));  // [BYTES seg11:0x6379-0x6387]
    o.vy = quarter16(mul16(o.vy, 3));  // [BYTES seg11:0x6396-0x63a4]
}

namespace {

// The words of a ship as they stand when move_ships comes to it; the steps after a change still
// read these.
struct ShipEntryWords {
    std::int16_t size = 0;         // [bp-0x1a]
    std::int16_t gap = 0;          // [bp-0x1c]
    std::int16_t shield_step = 0;  // [bp-0x22]
    std::int16_t shielded = 0;     // [bp-0xa]
};

// The move [BYTES seg13:0x7c-0xaf seg13:0xd3e-0xd5c].
void move_one_ship(FlightCtx& c, int i) {
    WaveGlobals& g = c.g;
    if (i == g.player && (g.dg_913a == 2 || g.dg_913c == 2)) {
        c.host.seg13_3b88();
    } else if (i == g.served_ship && g.amb_state >= 1 && g.amb_state <= 6) {
        c.host.served_ship_move(i);
    } else {
        integrate(c, 1, pool_rec(g.ship_pool, i));
    }
}

// A ship that is not alive, or the served ship while `served_alive` is 0 in ambulance state 2, turns
// on every second pass; at the end of its lock-out a ship that is not alive is destroyed
// [BYTES seg13:0xb0-0x18c].
void turn_lost_ship(FlightCtx& c, int i, ObjectRecord& o, ShipRecord& s) {
    WaveGlobals& g = c.g;
    o.angle = 1;
    if (s.turn_acc < 1) {
        o.frame = turn_step(s, o, o.frame);
        ship_touched(c, i);
        s.turn_acc = 1;
    } else {
        s.turn_acc = sub16(s.turn_acc, 1);
    }
    if (s.alive == 0 && lockout_passed(s, g.now)) {  // [BYTES seg13:0x146-0x181]
        s.tumbling = 0;
        o.angle = 0;
        c.host.destroy(g.ship_pool, i);
    }
}

// A tumbling ship turns on every pass until its lock-out ends [BYTES seg13:0x18c-0x221].
void tumble_ship(FlightCtx& c, int i, ObjectRecord& o, ShipRecord& s) {
    WaveGlobals& g = c.g;
    o.frame = turn_step(s, o, o.frame);
    ship_touched(c, i);
    if (lockout_passed(s, g.now)) {
        s.tumbling = 0;
        o.angle = 0;
    } else if (g.wave_kind == kRaceWave) {
        if (c.action_player(i))
            c.host.race_player_flags();
        else
            c.host.race_pilot(i, 0);
    }
}

// The body thrust's frames, and the shield's animation step [BYTES seg13:0x25a-0x3db].
void animate_body(FlightCtx& c, int i, ObjectRecord& o, ShipRecord& s, const ShipEntryWords& entry) {
    WaveGlobals& g = c.g;
    if (s.has_flame == 0 && s.thrusting != 0 && o.vanish_state == 0 &&
        (o.on_screen != 0 || c.host.target_shown(i))) {
        std::int16_t& cnt = g.body_anim[static_cast<std::size_t>(i)];
        cnt = add16(cnt, 1);
        if (cnt > 1) {
            cnt = 0;
            s.anim_frame = static_cast<std::uint8_t>(s.anim_frame + static_cast<std::uint8_t>(s.anim_step));
            const auto frame = static_cast<std::int8_t>(s.anim_frame);
            const auto last = static_cast<std::int8_t>(s.anim_last);
            if (s.anim_wrap != 0) {
                if (!(last >= frame)) s.anim_frame = 0;
            } else if (s.anim_step == 1 && !(last >= frame)) {
                s.anim_frame = static_cast<std::uint8_t>(s.anim_frame - 1);
                s.anim_step = -1;
            } else if (frame < 0) {
                s.anim_frame = static_cast<std::uint8_t>(s.anim_frame + 1);
                s.anim_step = 1;
            }
            o.src_y = add16(mul16(static_cast<std::int8_t>(s.anim_frame), add16(entry.gap, entry.size)), entry.gap);
            ship_touched(c, i);
        }
    } else if (s.has_flame == 0 && s.anim_frame != 0 && o.on_screen != 0) {
        o.src_y = entry.gap;
        s.anim_frame = 0;
        s.anim_step = 1;
        ship_touched(c, i);
    } else if (s.has_shield != 0 && o.on_screen != 0 && entry.shield_step > 0 && entry.shield_step < 7) {
        // The shield's animation step, ship word +0x10 (`shield_step`, read at the iteration top,
        // [bp-0x22]): +1 while +0xea != 0 (sign-extended), else -1, from the shield toggle's 1
        // (up) or 6 (down) to 7 or 0 (s3-fuel-verify.md claim 14) [BYTES seg13:0xd28 seg13:0x384
        // seg13:0x3a0-0x3df]. The branch structure that reaches seg13:0x37f (only past the
        // wings animation of seg13:0x2a3-0x33e) is the analyst's reading [OPEN].
        if (entry.shielded != 0)
            s.shield_step = add16(s.shield_step, 1);
        else
            s.shield_step = sub16(s.shield_step, 1);  // [bp-0x22] keeps the old step for the sprite
        flame(c, s.thrusting, i);
        ship_touched(c, i);
    }
}

// [BYTES seg13:0x3e3-0x4ae]: the cloak's and the shield's damage drop on the 0x134e cycle
// (s3-fuel-verify.md claim 15, CORRECTED): the block runs when c % (10 - max(5, 2d)) = 0
// with the ship on screen, or c % (18 - 4d) = 0, or in a kind-6 wave; a cloaked ship
// with system 3 < 50 rolls rand() % (2·+0x2c + 1) = 0 for seg11:0x4c72, else a shielded
// one for seg11:0x4b00; a non-zero return of either for the player gives seg3:0x332e
// (0x04090417: "Uncloaking Due To System Damage.") [BYTES seg13:0x3e3-0x430
// seg13:0x439-0x4a9] [MANUAL Special Ship Systems].
void drop_systems_and_think(FlightCtx& c, int i, const ObjectRecord& o, const ShipRecord& s) {
    WaveGlobals& g = c.g;
    const std::int16_t d2 = shl16(g.detail, 1);
    const std::int16_t div1 = sub16(10, d2 < 5 ? 5 : d2);
    const std::int16_t div2 = sub16(18, shl16(g.detail, 2));
    bool run = false;
    // `Detail` 5 makes div1 0, an INT 0 at seg13:0x3fa in the original (only a
    // hand-edited INSPACE.INI holds it); the port skips that division and goes on to the
    // second test, as for a remainder other than 0 [DESIGN ADR 0016 decision 4]
    // [BYTES seg13:0x3e3-0x3fa].
    if (div1 == 0) {
        static LogOnce once;
        guard_todo(once, "Detail 5 divides by 0 in the ships' think cadence; the first test is skipped",
                   "seg13:0x3fa");
    }
    const bool rem1 = div1 == 0 || imod16(g.think_cycle, div1) != 0;
    if (!rem1 && o.on_screen != 0) {
        run = true;
    } else {
        const bool rem2 = div2 == 0 || imod16(g.think_cycle, div2) != 0;
        run = !rem2 || g.wave_kind == kRaceWave;
    }
    if (run) {
        std::int16_t r = 0;
        bool called = false;
        if (s.cloaked != 0) {
            if (s.special_health < 50 && imod16(static_cast<std::int16_t>(c.rng.rand()),
                                                add16(shl16(s.special_health, 1), 1)) == 0) {
                r = c.host.cloak_toggle(i);
                called = true;
            }
        } else if (s.shielded != 0 && s.special_health < 50 &&
                   imod16(static_cast<std::int16_t>(c.rng.rand()),
                          add16(shl16(s.special_health, 1), 1)) == 0) {
            r = c.host.shield_toggle(i);
            called = true;
        }
        if (called && r != 0 && i == g.player) c.host.strategy_notice(0x04090417u);
        // [BYTES seg13:0x4ae-0x4d8]
        if (c.action_player(i)) {
            if (g.wave_kind == kRaceWave) c.host.race_player_flags();
        } else {
            c.host.think(i);
        }
    }
}

// The turn cadence [BYTES seg13:0x616-0x688].
void turn_ship(FlightCtx& c, int i, const ObjectRecord& o, ShipRecord& s) {
    WaveGlobals& g = c.g;
    if (s.turn_acc < 10) {
        const std::int16_t add =
            (o.on_screen != 0 || g.wave_kind == kRaceWave) ? s.turn : mul16(s.turn, 3);
        s.turn_acc = add16(s.turn_acc, add);
        if (c.action_player(i))
            turn_input(c);
        else
            c.host.steer(i);
    } else {
        s.turn_acc = sub16(s.turn_acc, 10);
    }
}

// The sprite of a ship other than the pinned player [BYTES seg13:0xa57-0xb55].
void draw_ship(FlightCtx& c, int i, ObjectRecord& o, const ShipRecord& s, const ShipEntryWords& entry) {
    WaveGlobals& g = c.g;
    if (o.on_screen != 0 && !(i == g.player && g.autopilot == 0) &&
        !(g.amb_state >= 3 && g.amb_state <= 6 && i == g.served_ship)) {
        const int slot = i + kShipImageSlotBase;  // [bp-0x14] = i + 0x28
        if (entry.shield_step == 0 || entry.shield_step == 7)
            o.src_x = add16(mul16(add16(o.size, o.gap), o.frame), o.gap);
        else
            o.src_x = add16(shl16(o.size, 4), mul16(o.gap, 0x11));
        if (entry.shield_step > 3)
            o.src_y = add16(shl16(o.gap, 1), o.size);
        else if (s.has_shield != 0)
            o.src_y = o.gap;
        c.host.draw_sprite(pool_rec(g.ship_pool, i), 1, slot, 0);
    }
}

}  // namespace

// seg13:0x0 [BYTES seg13:0x0-0xd67]
void move_ships(FlightCtx& c) {
    WaveGlobals& g = c.g;
    c.host.watch_refresh();
    g.cycle = add16(g.cycle, 1);  // [BYTES seg13:0x18-0x23]
    if (g.cycle > 8) g.cycle = 0;
    g.think_cycle = add16(g.think_cycle, 1);
    if (g.think_cycle > 100) g.think_cycle = 0;
    const std::int16_t n = add16(g.last_ship, 1);  // [BYTES seg13:0x3a-0x48]
    c.pools.set_in_use(g.ship_pool, n);
    c.pools.set_allocated(g.ship_pool, n);
    bool due9000 = false;  // [bp-0xe]
    if (!(g.weapon_choice_due >= g.now)) {
        due9000 = true;
        g.weapon_choice_due = g.now + 9000u;
    }
    for (int i = 0; i <= g.last_ship; ++i) {
        if (i >= c.pools.records(g.ship_pool)) break;  // [DESIGN] storage bound
        ObjectRecord& o = c.ship_obj(i);
        ShipRecord& s = c.ships[static_cast<std::size_t>(i)];
        ShipEntryWords entry;
        entry.size = o.size;
        entry.gap = o.gap;
        entry.shield_step = s.shield_step;
        entry.shielded = static_cast<std::int8_t>(s.shielded);
        if (o.state != 0) continue;  // [BYTES seg13:0xd37]
        const std::int16_t from_y = o.y;
        move_one_ship(c, i);
        // [BYTES seg13:0xb0-0x18c]
        bool special = s.alive == 0;
        if (!special && i == g.served_ship && g.served_alive == 0 && g.amb_state == 2) special = true;
        if (special) {
            if (s.tumbling == 0) return;  // seg13:0xe1: the remaining ships are skipped
            turn_lost_ship(c, i, o, s);
        } else if (s.tumbling != 0) {
            tumble_ship(c, i, o, s);
        } else {
            // [BYTES seg13:0x224-0x255]
            if (c.action_player(i)) {
                spin(c, i);
                if ((g.cycle & 1) == 0) thrust_step(c, 4, i);
            } else if ((g.cycle & 1) == 0) {
                thrust_step(c, 3, i);
            }
            animate_body(c, i, o, s, entry);
            drop_systems_and_think(c, i, o, s);
            // [BYTES seg13:0x4dd-0x533]
            if (due9000 && s.goal_act == 1 && !c.action_player(i)) c.host.weapon_choice(i);
            if (g.wave_kind == kRaceWave && g.game_frames % 9u == 0 && i == g.player) c.host.race_display_tick();
            if (g.wave_kind == kRaceWave && c.race.started != 1)
                c.host.race_line_up(i, from_y);  // seg13:0x545-0x614
            else
                turn_ship(c, i, o, s);
        }
        // [BYTES seg13:0x68d-0x6e2]: smoke from a damaged ship on screen (M4)
        if (o.on_screen != 0 && s.engine_health < 50) {
            const std::int16_t r = imod16(static_cast<std::int16_t>(c.rng.rand()), add16(s.engine_health, 30));
            if (r < 2 && !(i == g.served_ship && g.amb_state == 4)) c.host.puff(g.ship_pool, i, 1);
        }
        if (g.detail > 1) c.host.tether_throw(i);  // seg13:0x6e5-0xa57
        draw_ship(c, i, o, s, entry);
        // seg13:0xb5a-0xcf9: the hit test, the touch branches and the weapon tail (update.cpp
        // UpdateHost::ship_collide); the object word +0x1a = 0 skips all of it (verified claim 10)
        // [BYTES seg13:0xb69 seg13:0xb6e].
        if (o.on_screen != 0) c.host.ship_collide(i);
    }
}

// seg13:0x100c [BYTES seg13:0x1017-0x1069]
std::int16_t turn_step(const ShipRecord& s, const ObjectRecord& o, std::int16_t h) {
    if (s.no_turn != 0) return h;                // [BYTES seg13:0x101c]
    if (s.shield_step > 0 && s.shield_step < 7) return h;  // [BYTES seg13:0x102d-0x1039]
    h = add16(h, o.angle);                       // object +0x26 [BYTES seg13:0x104a-0x104e]
    if (h >= 16) return 0;                       // [BYTES seg13:0x1051-0x1057]
    if (h <= 0) return 15;                       // [BYTES seg13:0x105e]
    return h;
}

// [BYTES seg14:0x1c8c-0x1caa seg14:0x1e35-0x1e8f seg14:0x1f41-0x1f4d]
FlightDesign flight_design(std::uint8_t shp_thruster, std::uint8_t shp_armor,
                           std::int8_t body_strength, std::int8_t body_drag, std::int8_t body_turn_base,
                           std::uint8_t body_flags, std::uint8_t shp_flags) {
    FlightDesign d;
    d.thrust = static_cast<std::int16_t>(5 * static_cast<std::int8_t>(shp_thruster));  // imul byte
    d.drag = body_drag;
    d.turn_base = body_turn_base;
    const std::int16_t m1 = static_cast<std::int16_t>(10 * body_strength);  // imul byte: ax
    // al = cbw(armor) / 4 (8-bit idiv), cbw, + 100 in 32 bits
    const std::int32_t q = static_cast<std::int8_t>(static_cast<std::int8_t>(shp_armor) / 4);
    d.mass = lo16(div32(static_cast<std::int32_t>(static_cast<std::uint32_t>(m1) *
                                                  static_cast<std::uint32_t>(q + 100)),
                        100));
    // 0 for Body Thrust, 1 otherwise [BYTES seg14:0x1f41 seg14:0x1f4d seg14:0x1f55 seg14:0x1f5a]
    // (work/analysis/m5/s2-claims-verify.md).
    d.has_flame = (body_flags & 0x01) != 0 ? 0 : 1;
    d.cloak = (shp_flags & 0x08) != 0 ? 1 : 0;   // SHP Cloak [BYTES seg14:0x1fd6]
    d.shield = (body_flags & 0x02) != 0 ? 1 : 0;  // BOD Shield [BYTES seg14:0x1f9f]
    d.shot_row = (shp_flags & 0x01) != 0 ? 0 : 1;  // design +0x44 AND 1 [BYTES seg14:0x1ed6-0x1eef seg14:0x21d4]
    return d;
}

// [BYTES seg14:0x21a0-0x22f2 seg14:0x20bc]
void apply_flight_design(ShipRecord& s, ObjectRecord& o, const FlightDesign& d,
                         bool player_game_player, std::uint32_t now, std::int16_t thrusters_powerup) {
    s.alive = 1;
    s.thrust = d.thrust;
    s.drag = d.drag;
    s.est_act = 0;
    s.thrust_mult = 1;
    s.lockout.set(now);
    s.shot_row = d.shot_row;  // [BYTES seg14:0x21d0-0x21d6]
    s.has_flame = d.has_flame;
    s.has_cloak = d.cloak;  // [BYTES seg14:0x21ea seg14:0x21ee]
    s.has_shield = d.shield;  // [BYTES seg14:0x21f2 seg14:0x21f6]
    s.anim_step = 1;
    s.anim_frame = 0;
    s.order = 0;
    s.order_pool = 0;
    std::int32_t t = d.thrust;  // T'
    if (s.roster_index != -1) {
        const std::int16_t f = mul16(add16(thrusters_powerup, 10), 10);
        t = div32(static_cast<std::int32_t>(f) * d.thrust, 100);
    }
    s.turn = t == 0 ? 0 : lo16(div32(1200 * static_cast<std::int32_t>(d.turn_base), t));
    if (player_game_player) s.turn = idiv16(mul16(s.turn, 3), 4);  // [BYTES seg14:0x22e4-0x22f2]
    o.mass = d.mass;
}

}  // namespace is::world
