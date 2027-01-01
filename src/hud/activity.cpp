// The activity text and the object names (activity.h).
#include "hud/activity.h"

#include "base/arith16.h"
#include "base/ascii.h"
#include "base/guard.h"
#include "base/text.h"
#include "briefing/lang_format.h"
#include "hud/messages.h"
#include "hud/target.h"
#include "world/command_line.h"
#include "world/effects.h"
#include "world/hazard_blocks.h"
#include "world/pilot.h"
#include "world/race_time.h"
#include "world/relations.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/world.h"

namespace is::hud {

using world::ship_b;
using world::ship_d;
using world::ship_sb;
using world::ship_w;

namespace {

using FArgs = std::vector<briefing::FArg>;

// The object record (pool, rec); a record the port does not hold is a zeroed one, so every
// field of it reads 0 and `state` 0 is in play [DESIGN ADR 0016 decision 2].
const world::ObjectRecord& object_or_zero(const world::World& w, int pool, int rec) {
    if (pool < 0 || pool >= world::kPoolCount || rec < 0 || rec >= w.pools.records(pool)) {
        base::guard_todo_site("seg3: a pool record outside the port's pools reads 0", "seg3:0x1d0a");
        static const world::ObjectRecord zero{};
        return zero;
    }
    return w.pools.rec(pool, rec);
}
int obj_state(const world::World& w, int pool, int rec) { return object_or_zero(w, pool, rec).state; }

// The pool-8 side table word DGROUP:0x3d50 + 0x34·rec + off (world.h Pool8Entry); past the table
// 0 [DESIGN ADR 0016 decision 2].
int pool8_word(const world::World& w, int rec, int off) {
    if (rec < 0 || rec >= world::kPool8Max) {
        base::guard_todo_site("seg3: a pool-8 side-table entry past the table reads 0", "seg3:0x181d");
        return 0;
    }
    return w.pool8[static_cast<std::size_t>(rec)].at(off);
}

// The design word +0x1e (DGROUP:0x96f0 + 0xad·n), the tank (rating.h DesignRating::tank); a
// design the port does not hold reads 0 [DESIGN ADR 0016 decision 2].
int design_tank(const world::World& w, int n) {
    if (n >= 0 && n < world::kShipCount) return w.design_ratings[static_cast<std::size_t>(n)].tank;
    base::guard_todo_site("seg3: a design word +0x1e outside the designs reads 0", "seg3:0x2f0f");
    return 0;
}

// A ship's design n (ship word +0x4e); a ship the port does not hold gives -1, which names no
// design [DESIGN ADR 0016 decision 2].
int design_of(const world::World& w, int ship) {
    if (ship < 0 || ship >= world::kShipCount) {
        base::guard_todo_site("seg3: a ship record outside the eight records names no design", "seg3:0x1588");
        return -1;
    }
    return w.ships[static_cast<std::size_t>(ship)].design_index;
}

}  // namespace

int name_gender(std::string& buf) {
    // [BYTES seg3:0x1af4-0x1b7f]. An empty name reads the byte before the buffer in the
    // original; the port reads it as NUL, which names no gender, so 6 [DESIGN ADR 0016 decision 2].
    int g = -1;
    if (buf.empty())
        base::guard_todo_site("seg3:0x1ae6 on an empty name: the byte before the buffer reads NUL", "seg3:0x1af4");
    if (!buf.empty()) {
        const char c = buf.back();
        if (c == 'M') g = 0;
        else if (c == 'F') g = 2;
        else if (c == 'N') g = 6;
        else if (c == 'P') g = 4;
    }
    if (g == -1) return 6;  // seg3:0x1b7a
    if (buf.size() >= 2) buf.resize(buf.size() - 2);  // seg3:0x1b73: buf[len - 2] = 0
    return g;
}

std::string ship_pilot_name(const world::World& w, ActivityHost& h, int i) {
    if (i < 0 || i >= world::kShipCount) return {};
    std::string officer;
    if (w.ships[static_cast<std::size_t>(i)].roster_index < 0) h.load(788, officer, 0x28);
    const world::ShipPilotName n = world::ship_pilot_name(w, w.ships[static_cast<std::size_t>(i)], i, officer);
    if (n.missing_record)  // [DESIGN ADR 0016 decision 2]
        base::guard_todo_site("seg17:0x8e60 for a roster record the port does not hold: no name", "seg17:0x8e7c");
    if (n.zero_divisor) h.todo("seg17:0x8e60's divisor c + 3 = 0 gives 0", "seg17:0x8ee3");
    return n.text;
}

std::string object_name(const world::World& w, ActivityHost& h, int caps, int pool, int rec, int mode,
                        std::string buf) {
    int g = -1;      // [bp-0x38] [BYTES seg3:0x1550]
    int plural = 0;  // [bp-0x3c], the dword store that also zeroes the vowel flag [bp-0x3a]
    int v = 0;       // [BYTES seg3:0x1555-0x1558]
    const auto load = [&](int id) { h.load(id, buf, 0x28); };
    const auto one_five_to_two = [&] {  // seg3:0x171d-0x172b
        if (mode == 1 || mode == 5) mode = 2;
    };
    if (mode == 7) {  // seg3:0x155c-0x156c: the plural
        plural = 10000;
        mode = 5;
        g = 4;
    }
    if (mode == 5 && h.w967a() != 0) mode = 1;  // seg3:0x1571-0x157d
    if (pool == world::kPoolShips) {            // the literal 14 [BYTES seg3:0x1582]
        // lstrcpy(buf, design +0x70 of ship rec's design) [BYTES seg3:0x1588-0x159c]; a design the
        // port does not hold names nothing [DESIGN ADR 0016 decision 2] (logged by design_of).
        const int n = design_of(w, rec);
        buf = n >= 0 && n < world::kShipCount ? w.design_names[static_cast<std::size_t>(n)] : std::string();
        if (mode == 5) mode = 1;                                  // seg3:0x15a1-0x15a7
        g = (h.design_flags44(n) & 0x20) != 0 ? 0 : 2;            // seg3:0x15b7-0x15c6
    } else if (pool == 0) {                                       // seg3:0x15ce
        if (mode == 2) mode = 5;                                  // seg3:0x15d5-0x15db
        load(0x98);                                               // 152 "Icon ^N"
        if (!buf.empty()) {
            const char c = buf.back();                            // seg3:0x1600-0x163b
            if (c == 'M') g = 0;
            else if (c == 'F') g = 2;
            else if (c == 'N') g = 6;
        }
        // seg3:0x164c: buf[len - 2] = 0; for a shorter text the store lands before the buffer and is
        // lost [DESIGN ADR 0016 decision 2].
        if (buf.size() >= 2) buf.resize(buf.size() - 2);
        else base::guard_todo_site("seg3:0x1542's icon name shorter than two characters: the cut is lost", "seg3:0x164c");
        buf += std::to_string(static_cast<std::int16_t>(rec));  // seg6:0xf1a [BYTES seg3:0x1659]
        if (caps != 0) {  // seg3:0x166f-0x169e: " (", the file name, ")"
            buf += " (";
            if (rec >= 0 && rec < world::kIconRecords) buf += w.icons[static_cast<std::size_t>(rec)].name;
            buf += ')';
        }
    } else if (pool == 1) {
        load(0x37c);  // 892 [BYTES seg3:0x16ab]
    } else if (pool == 7) {
        load(0x15b);  // 347 "Ambulance^N" [BYTES seg3:0x16c6]
    } else if (pool == 2) {
        one_five_to_two();  // seg3:0x16d1-0x16dd
        load(0x9a);         // 154 "Defender^N"
    } else if (pool == 9 || (pool == 3 && target_kind(pool, rec) == 0)) {
        load((pool == 9 ? 0xaa : 0x99) + plural);  // 170 / 153 (+10000) [BYTES seg3:0x16f5 seg3:0x1772]
        if (plural == 0) {                         // seg3:0x1707-0x171a
            g = name_gender(buf);
            one_five_to_two();
        }
    } else if (target_kind(pool, rec) != 0) {
        load(0x249);              // 585 "Exit Gate^N" [BYTES seg3:0x1733-0x1750]
        if (mode == 5) mode = 1;  // seg3:0x1755-0x175d
    } else if (pool == 4) {
        // By DGROUP:0x9214, then the tank's wobble angle, word +0x26 [BYTES seg3:0x177f-0x1815].
        const int wobble = object_or_zero(w, 4, rec).angle;
        switch (w.meal) {
        case 0: load(0x9b); break;
        case 1: load(0xeb); break;
        case 2: load(0xec); break;
        case 3: load(wobble == 0 ? 0xed : 0xee); break;
        case 4: load(wobble == 0 ? 0xf1 : 0xf2); break;
        default: break;
        }
        g = name_gender(buf);  // seg3:0x17a6-0x17b1
    } else if (pool == 8) {
        if (pool8_word(w, rec, world::HazardEntryLayout::kKind) == 2) {
            // The hazard class's name word DGROUP:0x4da2 + 0x14·(DGROUP:0x3d80 + 0x34·rec), +plural
            // [BYTES seg3:0x181d-0x183f]: World::classes name_id (+0x12) of the class row.
            const int k = pool8_word(w, rec, world::HazardEntryLayout::kClass);
            const int id = world::hazard_class_row(w.classes, k).name_id;
            load(id + plural);
            if (plural == 0) one_five_to_two();  // seg3:0x1844-0x184c
        } else {
            if (plural == 0) one_five_to_two();  // seg3:0x1855-0x1867
            const int kind = pool8_word(w, rec, world::HazardEntryLayout::kKind);
            if (kind == 3) load(0x16a + plural);       // 362 "Gate Block" [BYTES seg3:0x1870-0x187e]
            else if (kind == 1) load(0x16b + plural);  // 363 "Hazard Block" [BYTES seg3:0x1889-0x1899]
        }
    } else if (pool == 5) {
        one_five_to_two();  // seg3:0x18a4-0x18b0
        const int mass = object_or_zero(w, 5, rec).mass;
        if (mass == 0x78) load(0x1ec);       // 492 "Fireball^N" [BYTES seg3:0x18c3-0x18ce]
        else if (mass == 0xc8) load(0x1ed);  // 493 "Snowball^N" [BYTES seg3:0x18e2-0x18f0]
    } else if (pool == 6 && h.missile_weapon(rec) > 0 && h.weapon_name(h.missile_weapon(rec)) != -1) {
        load(h.weapon_name(h.missile_weapon(rec)) + 10000);  // [BYTES seg3:0x18fc-0x1925]
        one_five_to_two();                                    // seg3:0x192a -> 0x171d
    } else if (pool == 0xb) {
        load(0x39e);  // 926 "Resource Pack^N" [BYTES seg3:0x1937]
    } else {
        load(0xa9);  // 169 "Object #" and the pool [BYTES seg3:0x193d-0x1968]
        buf += std::to_string(static_cast<std::int16_t>(pool));
    }
    // ---- the article [BYTES seg3:0x196d-0x1add]
    if (!buf.empty()) {
        const char c = buf[0];
        if (c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U' || c == 'a' || c == 'e' || c == 'i' ||
            c == 'o' || c == 'u')
            v = 1;  // seg3:0x1970-0x199f
    }
    if (g == -1) g = name_gender(buf);  // seg3:0x19a4-0x19b5
    std::string article;                // [bp-0x34]
    const int base = mode == 1 ? 0xa8c : mode == 2 ? 0xaa0
                                     : mode == 6   ? 0xac8
                                     : mode == 3   ? 0xab4
                                                   : 0;
    if (base != 0) h.load(base + v + g, article, 0x28);  // 2700 / 2720 / 2760 / 2740 + v + g
    if (caps != 0) {  // seg3:0x1a1d-0x1a75: one trailing space cut, a ... z upper-cased
        if (!buf.empty() && buf.back() == ' ') buf.pop_back();
        for (char& ch : buf)
            ch = ascii_upper(ch);
    }
    if (mode != 0 && !article.empty()) buf = article + buf;  // seg3:0x1a77-0x1adb
    return buf;
}

void store_lines(ActivityState& st, int mode, std::string l1, std::string l2) {
    if (!l2.empty() && l2[0] == '.') {  // seg3:0x31de-0x3229: the dot moves to line 1
        l1 += '.';
        l2.erase(0, 1);
    }
    if (l2.empty()) {  // seg3:0x322e-0x3265 (an empty line 1 reads the byte before it [DESIGN])
        const char last = l1.empty() ? '\0' : l1.back();
        if (last != '.' && last != '!') l1 += '.';
    }
    switch (mode) {  // seg3:0x3313-0x3322
    case 0:
    case 1:  // seg3:0x32e4-0x330c
        st.command_line = world::held_command_line(mode == 1 ? l1 + " " + l2 : l1);
        break;
    case 2:  // seg3:0x3270-0x32a7
        st.message_text = l1 + " " + l2;
        split_lines(st.message_text, st.message_line1, st.message_line2);
        break;
    case 3:  // seg3:0x32ac-0x32e2
        st.watch_line1 = case_rule(l1, 1);
        st.watch_line2 = case_rule(l2, 1);
        break;
    default: break;
    }
}

namespace {

// The activity text of one ship while it is put together: the call's arguments, the words read
// once, and the lines' parts.
struct ActivityDraft {
    world::World& w;
    ActivityHost& h;
    const int viewer;
    const int ship_index;  // 0 ... 7
    const int mode;        // where the text goes (store_lines)
    world::ShipRecord& ship = w.ships[static_cast<std::size_t>(ship_index)];
    const int player = w.player;
    const bool player_game = w.player_game != 0;  // DGROUP:0x95bc
    const world::PlayMode play_mode = w.play_mode;  // DGROUP:0x9134
    const std::uint32_t now = h.now();            // DGROUP:0x1e50
    const int goal_pool = ship_w(ship, world::pw::kGoalPool);  // [bp-4]
    const int goal_rec = ship_w(ship, world::pw::kGoalRec);    // [bp-6]
    // The goal's name, [bp-0x34]: uninitialised in the original; empty [DESIGN ADR 0016 decision 1]
    std::string name = {};
    std::string prefix = {};  // [bp-0x5c]: "You Are " or "I'm "
    std::string verb = {};    // [bp-0x98]: what the ship does, line 1 after the prefix
    // Line 2, [bp-0x110]: uninitialised in the original; empty [DESIGN ADR 0016 decision 1]
    std::string reason = {};
    int reason_id = -1;  // [bp-0xc]: the string of line 2; -1 leaves `reason` as it is
    const int order = ship_w(ship, world::pw::kOrder);
    const int reaction = ship_b(ship, world::pw::kReaction);

    void load(int id, std::string& buf) const { h.load(id, buf, 0x28); }
    // seg10:0xa332(buf, id, 1, ...): overwrite.
    std::string format(int id, const FArgs& args) const {
        const auto lang = [&host = h](int string_id) { return host.lang(string_id); };
        return briefing::lang_format(h.lang(id), args, lang);
    }
    // %D's (pool, rec, code): seg3:0x1542(code in {0, 2, 4, 7}, pool, rec, buf, code) [BYTES
    // seg10:0xa754 seg10:0xa787 seg10:0xa7ba], as three arguments of the port's formatter.
    std::vector<briefing::FArg> object_args(int pool, int rec, int code) const {
        const int up = code == 0 || code == 2 || code == 4 || code == 7 ? 1 : 0;
        return {briefing::FArg(object_name(w, h, up, pool, rec, code)), briefing::FArg(0), briefing::FArg(0)};
    }
};

std::vector<briefing::FArg> join_args(std::vector<briefing::FArg> x, const std::vector<briefing::FArg>& y) {
    x.insert(x.end(), y.begin(), y.end());
    return x;
}

// The goal's name and the line's prefix [BYTES seg3:0x1d19-0x1dd5].
void name_goal(ActivityDraft& t) {
    if (t.goal_pool == 14 && t.goal_rec == t.viewer && (t.ship_index != t.player || world::player_flies(t.play_mode) || !t.player_game))
        t.load(0x1c8, t.name);  // 456 "You."
    else
        t.name = object_name(t.w, t.h, 1, t.goal_pool, t.goal_rec, 5, t.name);
    // 1082 "You Are " / 1083 "I'm "
    t.load(t.ship_index == t.player && t.player_game && t.h.help_window() == 0 ? 0x43a : 0x43b, t.prefix);
    if (t.goal_pool == 3) t.name = object_name(t.w, t.h, 1, 3, t.goal_rec, 0, t.name);  // seg3:0x1da9-0x1dc2: no article
}

// The ship the ambulance serves: it waits or is serviced [BYTES seg3:0x1dda-0x1e99].
void ambulance_text(ActivityDraft& t) {
    int rid = 0;
    const bool amb_in_play = obj_state(t.w, 7, 0) == 0;  // far DGROUP:0x1e14 record 0 +0x18
    if (t.w.amb_state < 6 && (t.w.visit_due != 0 || amb_in_play)) {
        if (t.ship.held_by_ambulance == 0) {
            const std::int16_t sum =
                world::add16(world::add16(t.ship.engine_health, t.ship.gun_health), t.ship.thruster_health);
            if (sum < 100) {
                t.load(0x1e8, t.verb);                  // 488 "Waiting For Help"
                rid = t.viewer == 100 ? 0x460 : 0x1e9;  // 1120 / 489
            } else {
                t.load(0x46c, t.verb);  // 1132
                rid = 0x46d;            // 1133
            }
        } else {
            t.load(0x442, t.verb);  // 1090 "Getting Serviced"
            rid = 0x443;            // 1091
        }
    } else {
        t.load(0x46e, t.verb);  // 1134 "Waiting For The Ambulance"
        rid = 0x46f;            // 1135
    }
    t.load(rid, t.reason);  // seg3:0x1e95
}

// The demo's give-up of an attack that lasts too long: the duel's next ship, or a lower
// attitude and a new plan [BYTES seg3:0x219f-0x222b seg3:0x222e-0x2257].
void give_up_attack(ActivityDraft& t) {
    bool retargeted = false;
    if (t.w.kind == world::kDuelWave) {  // seg3:0x21a4-0x21fa: the duel's next ship
        for (int k = 0; k <= t.w.last_ship; ++k) {
            if (k == t.ship_index || ship_w(t.ship, world::pw::kOrderRec) == k) continue;
            if (obj_state(t.w, world::kPoolShips, k) != 0) continue;  // far DGROUP:0x1e30
            world::set_ship_w(t.ship, world::pw::kOrderRec, static_cast<std::int16_t>(k));
            world::set_ship_d(t.ship, world::pw::kGoalSince, t.now);
            retargeted = true;
            break;
        }
    } else if (t.goal_pool == 14) {  // seg3:0x222e-0x2257
        if (t.goal_rec >= 0 && t.goal_rec < world::kShipCount) {
            const int off = world::pw::kAttitude0 + 2 * t.goal_rec;
            world::set_ship_w(t.ship, off, static_cast<std::int16_t>(ship_w(t.ship, off) / 2));  // cwd; idiv 2
            world::set_ship_b(t.ship, world::pw::kGrudge0 + t.goal_rec, 0xff);
        } else {  // the word and byte past the record's arrays [DESIGN ADR 0016 decision 2]
            t.h.todo("seg3:0x1d0a's give-up for a goal record outside 0 ... 7", "seg3:0x2248");
        }
    }
    if (!retargeted) {  // seg3:0x21fe-0x2226
        world::set_ship_d(t.ship, world::pw::kReplanAt, 0);
        world::set_ship_w(t.ship, world::pw::kOrder, -1);
        if (t.ship_index != t.player || !t.player_game) t.h.think(t.ship_index);  // seg4:0x78(s)
    }
}

// ---- The duel commentary: what the watched ship says in the watch window while it fights the
// player on its own account, strings 1710 ... 1747 [BYTES seg3:0x22d7-0x269b] (docs/re/teams.md). A
// Pirate that robs the player, a ship that takes its revenge and an accepted challenge reach it
// outside duel waves. The strings' first '.' ends line 1 (store_lines).

// The means of the opponents' engine and fight bytes (+0x13e + the viewer), over the ships in play
// whose order is against the viewer.
struct DuelMeans {
    std::int16_t engine = 0;  // [bp-0x112]
    std::int16_t fight = 0;   // [bp-0x114]
};

DuelMeans duel_means(const ActivityDraft& t) {  // [BYTES seg3:0x22d7-0x2382]
    std::int16_t engine = 0, fight = 0, count = 0;
    for (int k = 0; k <= t.w.last_ship && k < world::kShipCount; ++k) {
        if (k == t.viewer || obj_state(t.w, world::kPoolShips, k) != 0) continue;
        const world::ShipRecord& K = t.w.ships[static_cast<std::size_t>(k)];
        if (ship_w(K, world::pw::kOrderPool) != 14 || ship_w(K, world::pw::kOrderRec) != t.viewer) continue;
        const int weight = k == t.ship_index ? 2 : 1;  // the watched ship counts twice
        for (int i = 0; i < weight; ++i) {
            engine = add16(engine, K.engine_health);
            fight = add16(fight, ship_sb(K, world::pw::kFight0 + t.viewer));
            count = add16(count, 1);
        }
        // Another opponent that is dead replaces the sum so far; the ships after it add to it again.
        if (k != t.ship_index && K.alive == 0) engine = -100;
    }
    if (count == 0) count = 1;
    return {idiv16(engine, count), idiv16(fight, count)};
}

// The watched ship's attitude to its enemies, byte +0x5e, below 2: the fiercer of two lines.
bool fierce(const ActivityDraft& t) { return ship_sb(t.ship, world::pw::kClass) < 2; }

// The viewer is dead [BYTES seg3:0x23e1-0x2485].
int duel_won_line(const ActivityDraft& t) {
    const world::PodRecord& pack = world::effect_state(t.w).pods[0];  // DGROUP:0x8560
    if (t.viewer == pack.rec && pack.resources <= 0) return 1745;     // "What? No Icons?"
    if (ship_sb(t.ship, world::pw::kClass) == 3) return 1744;
    if (world::ship_team(t.w, t.ship_index) == world::kTeamPirates) return 1743;
    if (t.ship.engine_health > 65) return 1746;
    if (ship_sb(t.ship, world::pw::kClass) == 0) return 1747;
    if (ship_sb(t.ship, world::pw::kAllies) < 2) return 1740;
    if ((t.w.duel_challenger & 0xff) != 0xff) return 1741;            // byte DGROUP:0x93b6
    return (t.w.wave & 1) != 0 ? 1739 : 1742;
}

// Both live [BYTES seg3:0x2488-0x269b]: by the engines and by the damage the player dealt and took
// in the fights of the wave, the low words of DGROUP:0x8e00 and DGROUP:0x8e04.
int duel_fight_line(const ActivityDraft& t, const DuelMeans& mean) {
    const world::ContactWords& tally = world::contact_words(t.w);
    const std::int16_t dealt = to_i16(tally.damage_dealt);
    const std::int16_t taken = to_i16(tally.damage_taken);
    const std::int16_t engine = t.w.ships[static_cast<std::size_t>(t.viewer)].engine_health;
    const std::int16_t dealt3 = mul16(dealt, 3);
    if (quarter16(mul16(engine, 3)) < mean.engine) {  // the opponents stand better
        if (taken > dealt) {
            if (mean.fight > 2 && taken > 80) return fierce(t) ? 1710 : 1711;
            if (dealt > 120 && mean.fight < -2 && t.w.frames > 900u) return 1712;
            return fierce(t) ? 1713 : 1714;
        }
        if (idiv16(dealt3, 5) < taken) {
            if (mean.fight > 1) return fierce(t) ? 1715 : 1716;
            if (mean.fight < -2) return 1717;
            return fierce(t) ? 1719 : 1718;
        }
        if (engine < mean.engine) return 1720;
        if (mean.fight > 2) return fierce(t) ? 1715 : 1716;
        return 1721;
    }
    if (quarter16(dealt3) < taken && half16(engine) < mean.engine) {
        if (mean.fight > 1) return fierce(t) ? 1722 : 1716;
        if (mean.fight < -2) return 1717;
        return fierce(t) ? 1723 : 1724;
    }
    if (idiv16(dealt, 3) > taken) {
        if (fierce(t)) return 1725;
        // The original tests the fierce side once more here, for 1726, which no ship can say [BYTES
        // seg3:0x262d-0x2639].
        return mean.fight < -2 && mean.engine < 35 ? 1727 : 1728;
    }
    if (mean.fight > 1) return fierce(t) ? 1730 : 1731;
    if (mean.fight < -2 && mean.engine < 30) return fierce(t) ? 1729 : 1727;
    return 1732;
}

// The string of line 2 [BYTES seg3:0x2386-0x23dd].
int duel_line(const ActivityDraft& t) {
    const DuelMeans mean = duel_means(t);
    const world::ContactWords& tally = world::contact_words(t.w);
    if (tally.hits_taken < 3 && tally.hits_dealt < 3) return 1735;  // DGROUP:0x9682, DGROUP:0x9680
    if (mean.engine < 0) return ship_sb(t.ship, world::pw::kAllies) < 2 ? 1736 : 1738;
    if (t.ship.alive == 0) return 1737;
    // The player that watches itself is viewer 100: ship record 100 lies past the eight, reads 0 and
    // so counts as dead [DESIGN ADR 0016 decision 2] [BYTES seg13:0x51a4-0x51c4 seg3:0x23d3].
    if (t.viewer < 0 || t.viewer >= world::kShipCount) {
        base::guard_todo_site("the duel commentary's opponent outside the eight ship records reads 0", "seg3:0x23d3");
        return duel_won_line(t);
    }
    if (t.w.ships[static_cast<std::size_t>(t.viewer)].alive == 0) return duel_won_line(t);
    return duel_fight_line(t, mean);
}

// Why the ship attacks, by its order, its reaction and the goal's pool.
void attack_reason(ActivityDraft& t) {
    if (t.reaction == 0x0d) {  // seg3:0x225e-0x2280
        t.reason_id = t.goal_rec == t.viewer ? 0x1f0 : 0x1f1;  // 496 / 497
    } else if ((t.order > 1 && t.order < 5 && (t.ship_index != t.player || !t.player_game)) || t.w.kind == world::kDuelWave) {
        if (ship_w(t.ship, world::pw::kOrderBy) != t.ship_index) {
            // 459 "As Requested By %D." with (14, +0x58, the offset of [bp-0x34]) and a
            // leftover 5: the code is a stack address, so the name has no article and
            // no capitals [BYTES seg3:0x26fe-0x271f]; the port passes code -1.
            t.reason = t.format(0x1cb, t.object_args(14, ship_w(t.ship, world::pw::kOrderBy), -1));
        } else if (t.mode != 3 || ship_w(t.ship, world::pw::kOrderPool) != 14 ||
                   ship_w(t.ship, world::pw::kOrderRec) != t.player) {
            const bool at_a = t.goal_pool == 14 && t.goal_rec == t.viewer;
            if (t.reaction == 0x14) t.reason_id = at_a ? 0x6c5 : 0x6ab;       // 1733 / 1707
            else if (t.reaction == 0x15) t.reason_id = at_a ? 0x6c6 : 0x6ac;  // 1734 / 1708
            else t.reason_id = 0x1ca;  // 458
        } else {
            t.reason_id = duel_line(t);
        }
    } else if (t.order == 1) {  // order 1: "To Help %s."
        const int k = ship_w(t.ship, world::pw::kOrderRec);
        if (k == t.viewer)
            t.load(0x1c8, t.name);
        else
            t.name = object_name(t.w, t.h, 0, 14, k, 5, t.name);
        t.reason_id = 0x28dc;  // 10460
    } else if (t.reaction == 1) {
        t.reason_id = 0x6a6;  // 1702
    } else if (t.reaction == 2) {
        int k = -1;  // the helper whose goal is the same and who attacks it
        for (int j = 0; j <= t.w.last_ship; ++j) {
            if (obj_state(t.w, world::kPoolShips, j) != 0 || j == t.ship_index || j < 0 || j >= world::kShipCount)
                continue;
            const world::ShipRecord& J = t.w.ships[static_cast<std::size_t>(j)];
            if (ship_w(J, world::pw::kGoalPool) == t.goal_pool && ship_w(J, world::pw::kGoalRec) == t.goal_rec &&
                ship_w(J, world::pw::kGoalAct) == 1) {
                k = j;
                break;
            }
        }
        if (k == -1)
            t.reason_id = 0x6a7;  // 1703
        else                      // 1077 [BYTES seg3:0x27fe-0x2841]
            t.reason = t.format(0x435, join_args(t.object_args(14, k, 5),
                                                 {briefing::FArg(t.goal_pool == 14 ? 1 : 0),
                                                  briefing::FArg(t.goal_rec == t.viewer ? 1 : 0),
                                                  briefing::FArg(0x1cf), briefing::FArg(0x1c8),
                                                  briefing::FArg(t.goal_pool != 14 ? 1 : 0)}));
    } else if (t.goal_pool == 2) {
        t.reason_id = 0x1cd;  // 461
    } else if (t.order == 0x17) {
        t.reason_id = 0x1ef;  // 495
    } else if (t.reaction == 10) {
        t.reason_id = 0x6a8;  // 1704
    } else if (t.reaction == 0x0f) {
        t.reason_id = 0x6a9;  // 1705
    } else if (t.reaction == 0x10) {
        t.reason_id = 0x6aa;  // 1706
    } else if (t.goal_pool != 14) {
        const int team = world::ship_team(t.w, t.ship_index);
        if (t.goal_pool == 0) {
            const int slot = t.ship.weapon_slot;
            const int wpn = slot >= 0 && slot < 10 ? t.ship.weapon[static_cast<std::size_t>(slot)] : 0;
            if (object_or_zero(t.w, 0, t.goal_rec).capturable == 2) {
                t.reason_id = 0x456;  // 1110
            } else if (static_cast<std::int8_t>(object_or_zero(t.w, 0, t.goal_rec).flame) < 0 && wpn == 5) {
                t.reason_id = 0x6ad;  // 1709
            } else {
                // 1111 ".I Hate " + the file name up to its '.' + "!" [BYTES
                // seg3:0x2876-0x28ea]
                t.load(0x457, t.reason);
                std::string nm = t.goal_rec >= 0 && t.goal_rec < world::kIconRecords
                                     ? t.w.icons[static_cast<std::size_t>(t.goal_rec)].name
                                     : std::string();
                const auto dot = nm.find('.');
                if (dot != std::string::npos) nm.resize(dot);
                t.reason += nm + "!";
            }
        } else if (t.goal_pool == 8 && pool8_word(t.w, t.goal_rec, world::HazardEntryLayout::kKind) == 2) {
            // 1115 / 1117
            t.reason_id = pool8_word(t.w, t.goal_rec, world::HazardEntryLayout::kWeapon) == 0x10 ? 0x45b : 0x45d;
        } else if (t.goal_pool == 8) {
            t.reason_id = team != 6 ? 0x45c : 0x1f6;  // 1116 / 502
        } else if (t.goal_pool == 9) {
            t.reason_id = 0x458;  // 1112
        } else {
            t.reason_id = team != 6 ? 0x1f7 : 0x1f6;  // 503 / 502
        }
    } else {
        const int f = t.goal_rec >= 0 && t.goal_rec < world::kShipCount
                          ? ship_sb(t.ship, world::pw::kMemoryKind0 + t.goal_rec)
                          : 0;
        if (f != 0 && f < 6) {
            t.reason_id = 0x461 + f;  // 1122 ... 1126
        } else {                      // 462 "Because I'm Mad At %?." [BYTES seg3:0x2905-0x291c]
            t.reason = t.format(0x1ce, {briefing::FArg(t.goal_rec == t.viewer ? 1 : 0), briefing::FArg(0x1cf),
                                        briefing::FArg(0x1c8)});
        }
    }
}

// Goal activity 1, the attack [BYTES seg3:0x20f9-0x2a6e].
void attack_text(ActivityDraft& t) {
    t.verb = t.format(0x1c9, {briefing::FArg(t.name)});  // 457 "Attacking %s"
    const std::uint32_t goal_since = ship_d(t.ship, world::pw::kGoalSince);
    bool done = false;
    if (!t.player_game && goal_since + 14000u < t.now && t.now < goal_since + 19000u) {  // seg3:0x2111-0x2152
        t.reason_id = 0x467;  // 1127
        done = true;
    }
    if (!done && !t.player_game && goal_since + 19000u < t.now &&  // seg3:0x215a-0x219a
        (t.order == 0 || (!(ship_d(t.ship, world::pw::kOrderUntil) >= t.now) && t.order != 4 && t.order != 1))) {
        t.reason_id = 0x468;  // 1128, and the give-up [BYTES seg3:0x219f-0x222b]
        done = true;
        give_up_attack(t);
    }
    if (!done) attack_reason(t);
}

// Goal activity 2, a capture, an arrest or the way out of the wave [BYTES seg3:0x2a9e-0x2d4a].
void capture_or_leave_text(ActivityDraft& t) {
    const int kind = target_kind(t.goal_pool, t.goal_rec);
    if (kind == 0) {
        if (object_or_zero(t.w, t.goal_pool, t.goal_rec).capturable == 0 && (t.ship_index != t.player || world::is_virused(t.play_mode))) {
            t.load(0x6a4, t.verb);  // 1700
            t.reason_id = 0x6a5;    // 1701
        } else {
            t.name = object_name(t.w, t.h, 1, t.goal_pool, t.goal_rec, 2, t.name);
            t.verb = t.format(0x1de, {briefing::FArg(t.name)});  // 478 "Capturing %s"
            const int team = world::ship_team(t.w, t.ship_index);
            if (t.order == 9 || t.order == 0x0c) {
                t.reason_id = ship_w(t.ship, world::pw::kOrderBy) == t.viewer ? 0x1df : 0x1e0;  // 479 / 480
            } else if (t.order == 0x0e) {
                t.reason = t.format(0x202, t.object_args(14, ship_w(t.ship, world::pw::kOrderRec), 5));  // 514 "Stealing From %D"
            } else if (t.goal_pool == 0xb) {
                t.reason_id = team == 3 ? 0x1fe : team == 7 ? 0x444
                                                            : 0x1ff;  // 510 / 1092 / 511
            } else if (t.goal_pool == 6 && team == 7) {
                t.reason_id = 0x200;  // 512
            } else if (t.goal_pool == 4 && t.ship.fuel < 300) {
                t.reason_id = 0x46b;  // 1131
            } else if (t.goal_pool == 0) {
                t.reason_id = 0x1e1;  // 481
            } else if (t.goal_pool == 4 &&
                       t.ship.fuel < world::add16(design_tank(t.w, design_of(t.w, t.ship_index)), -15)) {
                t.reason_id = 0x46a;  // 1130
            } else if (t.goal_pool == 4) {
                t.reason_id = 0x469;  // 1129
            } else {
                // No string: line 2 is the uninitialised [bp-0x110], empty [DESIGN ADR 0016 decision 1].
                t.h.todo("seg3:0x1d0a capture line 2 for a goal pool without a string", "seg3:0x2f3e");
            }
        }
    } else if (t.order != 0x16) {
        t.load(0x1dc, t.verb);  // 476 "Leaving The Wave"
        bool held = false;
        for (int k = 0; k <= t.w.last_ship && k < world::kShipCount; ++k) {
            const world::ShipRecord& K = t.w.ships[static_cast<std::size_t>(k)];
            if (world::ship_team(t.w, k) == 7 && ship_sb(K, world::pw::kClass) == 1 &&
                ship_w(K, world::pw::kOrderRec) == t.ship_index) {
                held = true;
                break;
            }
        }
        t.reason_id = held ? 0x45e : t.viewer == 100 ? (!t.player_game ? 0x45f : 0x461)
                                                     : 0x1dd;  // 1118 / 1119 / 1121 / 477
    } else {
        // The arrest: 507 "Arresting You For " or 508 "Arresting %D For ", then the crime
        if (ship_w(t.ship, world::pw::kOrderRec) == t.viewer)
            t.load(0x1fb, t.verb);
        else
            t.verb = t.format(0x1fc, t.object_args(14, ship_w(t.ship, world::pw::kOrderRec), 5));
        t.reason_id = static_cast<std::int8_t>(world::contact_words(t.w).current_crime) + 0x44a;  // 1098 + crime
    }
}

// Goal activity 3, the approach [BYTES seg3:0x2bd3-0x2f4d].
void approach_text(ActivityDraft& t) {
    if (t.goal_pool != 14 || (t.play_mode == world::PlayMode::kCommand && t.player_game && t.ship_index == t.player && t.order != 5)) {
        if (t.order == 7 || (t.ship_index == t.player && t.goal_pool == 8 && t.goal_rec == 0)) {
            t.load(0x1d6, t.verb);  // 470 "Just Wandering."
            if (t.goal_pool == 0) {
                t.reason_id = 0x28e7;  // 10471
            } else if (ship_w(t.ship, world::pw::kGoalApp) == 5) {
                t.reason_id = 0x28e8;  // 10472
            } else if (t.ship.engine_health < 0x32) {
                // LoadString's return value becomes the line-2 id: 501 is 21 characters,
                // so e = 21, and the output loads string 21 (absent) over the 501 text
                // [BYTES seg3:0x2cb3-0x2cc7].
                t.h.load(0x1f5, t.reason, 0x28);
                t.reason_id = static_cast<int>(t.reason.size());
            } else {
                t.reason_id = 0x28e9;  // 10473
            }
        } else {
            t.verb = t.format(0x1da, {briefing::FArg(t.name)});  // 474 "Approaching %s"
            t.reason_id = 0x1db;  // 475
        }
    } else if (t.order == 7) {
        t.load(0x1d4, t.verb);  // 468
        t.reason_id = 0x1d5;    // 469
    } else {
        t.verb = t.format(0x1d0, {briefing::FArg(t.name)});  // 464 "Sticking Near %s"
        const bool not_strategy_self = world::player_flies(t.play_mode) || t.ship_index != t.player || !t.player_game;
        if (t.goal_rec == t.viewer && not_strategy_self) t.load(0x1c8, t.name);  // 456
        else if (not_strategy_self) t.load(0x1cf, t.name);  // 463 "Him."
        if (t.order == 5) {
            if (!t.player_game || t.ship_index != t.player) {
                t.reason_id = ship_w(t.ship, world::pw::kOrderBy) == t.ship_index ? 0x28e2 : 0x28e1;  // 10466 / 10465
            } else if (world::computer_flies(t.play_mode)) {
                t.verb = t.format(0x594, {briefing::FArg(t.name)});  // 1428 "Defending %s"
            } else {
                t.load(0x127, t.verb);  // 295, unformatted (seg3:0x1e99 into [bp-0x98])
            }
        } else if (t.order == 0x14) {
            t.reason_id = 0x1f2;  // 498
        } else if (t.order != 0x16) {
            const int rel = world::relation(t.w, t.ship_index, t.goal_rec);
            const int lim = world::add16(world::mul16(ship_sb(t.ship, world::pw::kAllies), 0x28), 0x32);
            if (lim < rel)
                t.reason_id = 499;
            else if ((t.goal_rec >= 0 && t.goal_rec < world::kShipCount
                          ? ship_sb(t.ship, world::pw::kGrudge0 + t.goal_rec)
                          : 0) < 1)
                t.reason_id = 0x2904;  // 10500
            else
                t.reason_id = 0x28e3;  // 10467
        } else {
            if (ship_w(t.ship, world::pw::kOrderRec) == t.viewer)
                t.load(0x1fb, t.verb);  // 507
            else
                t.verb = t.format(0x1fc, t.object_args(14, ship_w(t.ship, world::pw::kOrderRec), 5));  // 508
            t.reason_id = static_cast<std::int8_t>(world::contact_words(t.w).current_crime) + 0x44a;
        }
    }
}

// How far ship i is from the player in a race: a sentence of its own, or the time between them at the last flag that both
// have passed. The gap changes at flags alone, so the text stands still between two [BYTES seg3:0x1f6d-0x2086].
std::string gap_text(const ActivityDraft& t, std::int32_t gap) {
    switch (gap) {
    case world::kGapNone: return t.h.lang(1079);       // "Off And Running."
    case world::kGapPassedYou: return t.h.lang(1080);  // "I Passed You."
    case world::kGapYouPassed: return t.h.lang(1081);  // "You Passed Me."
    default: break;
    }
    const std::string time = world::race_time(world::RaceTimeForm::kSecondsWord, static_cast<std::uint32_t>(abs32(gap)),
                                              t.h.lang(world::kStrSeconds));
    if (gap < 0) return t.h.lang(1083) + time + t.h.lang(1084);  // "I'm ... Ahead Of You"
    return t.h.lang(1083) + t.h.lang(1085) + time;               // "I'm Trailing You By ..."
}

// What a ship does in a race [BYTES seg3:0x1ede-0x20ba]. Line 2 is always empty.
void race_text(ActivityDraft& t) {
    const world::RaceState& race = t.w.race;
    t.reason.clear();
    if (race.started == 0) {
        t.load(1086, t.verb);  // "Awaiting The Start Gun."
    } else if (race.phase != world::kRaceRuns) {
        t.load(1088, t.verb);  // "Leaving The Course."
    } else if (object_or_zero(t.w, world::kPoolShips, t.ship_index).race_status != world::kRacing) {
        t.load(1087, t.verb);  // "Practicing Until Other Racers Finish."
    } else if (t.ship_index == t.player) {
        // The flag he flies to, counted from 0 [BYTES seg3:0x1f4b].
        t.verb = t.h.lang(1089) + std::to_string(static_cast<std::int8_t>(t.ship.checkpoint));
    } else {
        t.prefix.clear();
        t.verb = gap_text(t, race.gap[static_cast<std::size_t>(t.ship_index)]);
    }
}

// The two lines from their parts, to where the mode says [BYTES seg3:0x2a71-0x3048].
void finish_text(ActivityDraft& t, ActivityState& st) {
    if (t.ship_index == t.player && t.player_game && t.h.help_window() == 0) {
        t.reason.clear();  // DGROUP:0x13cd
    } else if (t.reason_id < 0x2711) {
        if (t.reason_id != -1) t.h.load(t.reason_id, t.reason, 0x28);  // a missing string leaves it as it was
    } else {
        t.reason = t.format(t.reason_id - 10000, {briefing::FArg(t.name)});
    }
    std::string line1 = t.prefix + t.verb;
    if (line1.size() > 0x3c || t.reason.size() > 0x3c) ++st.bad_index;  // DGROUP:0x9498
    store_lines(st, t.mode, line1, t.reason);
}

}  // namespace

void activity_text(world::World& w, ActivityHost& h, ActivityState& st, int a, int s, int mode) {
    if (s < 0 || s >= world::kShipCount) {  // a ship the port does not hold [DESIGN ADR 0016 decision 2]
        h.todo("seg3:0x1d0a for a ship index outside the records", "seg3:0x1d19");
        return;
    }
    ActivityDraft t{w, h, a, s, mode};

    // 1. The name and the prefix [BYTES seg3:0x1d19-0x1dd5].
    name_goal(t);

    // 2. The ambulance's ship [BYTES seg3:0x1dda-0x1e99].
    if (s == w.served_ship && w.amb_state >= 0 && w.amb_state < 9) {
        ambulance_text(t);
    } else if (w.kind == world::kRaceWave && world::ship_team(w, s) != world::kTeamEnforcers) {
        race_text(t);  // 3. [BYTES seg3:0x1ec2-0x20ba]
    } else {
        // 4. By the goal's activity +0x38 [BYTES seg3:0x20b5-0x20d9].
        const int act = ship_w(t.ship, world::pw::kGoalAct);
        if (act == 1) {
            attack_text(t);
        } else if (act == 2) {
            capture_or_leave_text(t);
        } else if (act == 3) {
            approach_text(t);
        } else if (act == 4) {
            // ---- flee [BYTES seg3:0x2f50-0x2f9a]
            if (t.goal_pool == 14 && t.goal_rec == a) {
                t.load(0x1e2, t.verb);  // 482
                t.reason_id = 0x1e3;    // 483
            } else {
                t.verb = t.format(0x1e4, t.object_args(t.goal_pool, t.goal_rec, 5));  // 484 "Fleeing From %D"
                t.reason_id = 0x1e5;                                                  // 485
            }
        } else if (act == 5) {
            t.load(0x1ea, t.verb);  // 490 [BYTES seg3:0x2f9d]
            t.reason_id = 0x1eb;    // 491
        } else {
            t.load(0x1e6, t.verb);  // 486 [BYTES seg3:0x20dd-0x20f1]
            t.reason_id = 0x1e7;    // 487
        }
    }

    // 5. The output [BYTES seg3:0x2a71-0x3048].
    finish_text(t, st);
}

void defender_text(const world::World& w, ActivityHost& h, ActivityState& st, int a, const DefenderWords& d,
                   int mode) {
    const auto lang = [&h](int id) { return h.lang(id); };
    std::string T, O;  // [bp-0x34], [bp-0x5c]
    if (d.target_pool == 14 && d.target_rec == a)
        h.load(0x1c8, T, 0x28);  // 456 [BYTES seg3:0x307a-0x30aa]
    else
        T = object_name(w, h, 0, d.target_pool, d.target_rec, 5);
    if (d.owner_pool == 14 && d.owner_rec == a)
        h.load(0x1c8, O, 0x28);  // [BYTES seg3:0x30af-0x30e1]
    else
        O = object_name(w, h, 0, d.owner_pool, d.owner_rec, 5);
    using briefing::FArg;
    if (d.state == 10) {  // 3041 (T, O) [BYTES seg3:0x315f-0x3172]
        st.defender_message = briefing::lang_format(h.lang(0xbe1), {FArg(T), FArg(O)}, lang);
    } else if (d.state == 15) {
        if (target_kind(d.target_pool, d.target_rec) != 0)
            st.defender_message = briefing::lang_format(h.lang(0xbdf), {FArg(O)}, lang);  // 3039 [BYTES seg3:0x3116-0x3124]
        else  // 3040 (T, target pool = 2, 2539, 2217, O) [BYTES seg3:0x312e-0x3155]
            st.defender_message = briefing::lang_format(
                h.lang(0xbe0), {FArg(T), FArg(d.target_pool == 2 ? 1 : 0), FArg(0x9eb), FArg(0x8a9), FArg(O)}, lang);
    } else {
        st.defender_message = briefing::lang_format(h.lang(0x8aa), {FArg(O)}, lang);  // 2218 [BYTES seg3:0x30f8-0x3102]
    }
    std::string l1, l2;  // [bp-0x98], [bp-0xd4]
    split_lines(st.defender_message, l1, l2);                         // seg3:0x318b
    if (l1.size() > 0x28 || l2.size() > 0x28) ++st.bad_index;  // seg3:0x3191-0x31b1
    store_lines(st, mode, l1, l2);
}

}  // namespace is::hud
