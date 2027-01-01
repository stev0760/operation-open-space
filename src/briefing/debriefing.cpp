// State 2 and the GAME OVER lines (debriefing.h). The page's steps are docs/re/core.md "The
// debriefing"'s.
#include "briefing/debriefing.h"

#include <algorithm>

#include "briefing/debriefing_page.h"

#include "base/arith16.h"
#include "base/guard.h"
#include "world/record_checks.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/world.h"

namespace is::briefing {

namespace {

constexpr int kDebriefPageMost = 1999;  // the block DGROUP:0x6078 holds 2000 bytes [BYTES seg17:0x310a]
constexpr int kKindRace = world::kRaceWave, kKindDuel = world::kDuelWave;  // DGROUP:0x9320
constexpr int kLastHostileKind = 5;             // the event kinds 1 ... 5 are hostile, 6 ... 8 friendly
constexpr int kFaintMemory = 5;                 // a memory no stronger than this adds no owed_line

// Whether the ship died by the player's hand: the words +0x06 / +0x08 name (14, the player).
bool killed_by_player(const DebriefInputs& in, const DebriefShip& sh) {
    return sh.killer_pool == world::kPoolShips && sh.killer_rec == in.player;
}

// The directory line and the score [BYTES seg9:0x7035 seg9:0x7043 seg9:0x705b seg9:0x706b seg9:0x7086
// seg9:0x7097 seg9:0x709e], 3004 with (DGROUP:0x94e = 0, the score) [BYTES seg9:0x70a4-0x70bd], and
// the counts of a disk directory outside a race [BYTES seg9:0x70e7-0x71cd].
std::string directory_lines(const DebriefInputs& in, const PageText& t) {
    const bool disk = in.directory.size() > 1 && in.directory[1] == ':';  // DGROUP:0x38c9 = ':'
    std::string s = t.load(disk || (in.kind != kKindRace && in.kind != kKindDuel) ? kStrDirectory
                           : in.kind == kKindRace                                 ? kStrRaceTrack
                                                                                  : kStrDuel);
    s += t.load(kStrColon) + in.directory + kPageBreak;
    s += t.format(kStrScore, {FArg(in.race == 0 ? 1 : 0), FArg(static_cast<unsigned long>(in.score))});
    if (!disk || in.kind == kKindRace) return s;
    const int r = static_cast<std::int16_t>(in.icons - in.destroyed - in.captured);
    if (in.dir_state == 2) {
        s += t.format(kStrFinished, {FArg(in.directory), FArg(in.pilot), FArg(in.icons > 20 ? 1 : 0),
                                     FArg(in.icons < 50 ? 1 : 0), FArg(2242), FArg(2243)});
        s += t.format(kStrOfIts, {FArg(in.icons > 1 ? 1 : 0), FArg(in.icons), FArg(2515), FArg(in.captured), FArg(2506),
                                  FArg(in.destroyed), FArg(2506)});
    } else {
        s += t.format(kStrThusFar, {FArg(in.captured), FArg(2507), FArg(in.destroyed), FArg(2507), FArg(r == 1 ? 1 : 0),
                                    FArg(2509), FArg(2508), FArg(r), FArg(2515)});
    }
    return s + kPageBreak + kPageBreak;
}

// 3010, the play time [BYTES seg9:0x7db8-0x7e06].
std::string play_time(const DebriefInputs& in, const PageText& t) {
    const int s = in.seconds;
    return t.format(kStrPlayedFor, {FArg(in.kind == kKindDuel ? 1 : 0), FArg(870), FArg(1997), FArg(s >= 60 ? 1 : 0),
                                    FArg(s / 60), FArg(2510), FArg(s % 60), FArg(2511)});
}

// 3012 with (c, c, 2515, d, d, 2515, c = 0 and d = 0) [BYTES seg9:0x7fa3-0x7fdd].
std::string icons_taken(const DebriefInputs& in, const PageText& t) {
    return t.format(kStrCapturing, {FArg(in.cap), FArg(in.cap), FArg(2515), FArg(in.des), FArg(in.des), FArg(2515),
                                    FArg(in.cap == 0 && in.des == 0 ? 1 : 0)});
}

// 3013, "THE %s WILL SEEK REVENGE AGAINST YOU FOR KILLING THEIR TEAMMATE. " [BYTES seg9:0x8072-0x8096].
// The original reads the team's name into a buffer (seg13:0x218a(7)) and then passes the buffer's
// offset without its segment, so its %s takes the caller's SI as the segment [BYTES seg9:0x8086
// seg10:0xa435-0xa43e seg9:0x6ffd]. A read outside the buffer gives the empty text
// [DESIGN ADR 0016 decision 2]. No state that the game reaches gets here
// (enforcers_seek_revenge says why).
std::string revenge_line(const PageText& t) {
    base::guard_todo_site("the team's name of string 3013 is read through half a pointer: the empty text", "seg9:0x8086");
    return t.format(kStrRevenge, {FArg(std::string())});
}

// 3014 for each dead ship that is not of team 7, and who killed it [BYTES seg9:0x8099-0x81e2].
std::string dead_ships(const DebriefInputs& in, const PageText& t) {
    std::string s;
    for (std::size_t i = 0; i < in.ships.size(); ++i) {
        const DebriefShip& sh = in.ships[i];
        if (sh.alive || sh.team7) continue;  // [BYTES seg9:0x815f-0x816b]
        s += t.format(kStrKilled, {FArg(sh.same_team ? 1 : 0), FArg(sh.name), FArg(sh.same_team ? 1 : 0)});
        if (sh.killer_pool == world::kPoolShips && sh.killer_rec == static_cast<int>(i)) {
            // seg9:0x95ba(rand() % 3 + 2311): ENG_LANG.DLL has no strings 2311-2313, so only the ". "
            // shows [BYTES seg9:0x81c4 seg9:0x81cf seg9:0x81d5] [BYTES ENG_LANG.DLL STRING 145] ids
            // 2310, 2314.
            const int r = t.rand ? t.rand() : 0;
            s += t.load(static_cast<std::int16_t>(r) % 3 + 2311);
        } else {
            // [BYTES seg9:0x80da seg9:0x80fb seg9:0x8117-0x8142]
            s += t.load(kStrWasKilledBy) + (killed_by_player(in, sh) ? t.load(kStrYou) : sh.killer_name);
        }
        s += ". ";  // DGROUP:0x9ee
    }
    return s;
}

// Up to three ships the player dealt with most: per slot the largest positive sum of the eight signed
// bytes +0xf6 + 9·player + j, the first on ties, so that the filled slots are a prefix
// (core.md "The debriefing", The ranking) [BYTES seg9:0x81e5-0x82df]. The event kind 8 is not in the
// sum, so a ship that remembers the player for that alone gets no line [BYTES seg9:0x8218-0x821c].
std::vector<const DebriefShip*> dealt_with_most(const DebriefInputs& in) {
    std::array<int, 3> sel{-1, -1, -1};
    std::vector<const DebriefShip*> ships;
    for (std::size_t slot = 0; slot < sel.size(); ++slot) {
        int best = 0;
        for (int i = 0; i < static_cast<int>(in.ships.size()); ++i) {
            const DebriefShip& sh = in.ships[static_cast<std::size_t>(i)];
            if (i == in.player || sh.team7) continue;
            int sum = 0;
            for (std::int8_t b : sh.towards) sum += b;
            // The exclusion list [bp-0x42] holds -1 eight times and is never written, so it excludes
            // nothing [BYTES seg9:0x7fef seg9:0x8262].
            if (best >= sum || sel[0] == i || sel[1] == i || sh.relation == 3 || sh.relation == 0) continue;
            best = sum;
            sel[slot] = i;
        }
        if (sel[slot] >= 0) ships.push_back(&in.ships[static_cast<std::size_t>(sel[slot])]);
    }
    return ships;
}

// The verb of 3017 by the relation byte, the table at seg9:0x8366 [BYTES seg9:0x82ef-0x8374]; a byte
// outside 1 ... 8 keeps `before` [BYTES seg9:0x835c].
int relation_verb(const DebriefInputs& in, const DebriefShip& sh, int before) {
    switch (sh.relation) {
    case 1: return !sh.alive && killed_by_player(in, sh) ? 893 : 900;  // "KILLED ", "FOUGHT WITH "
    case 2: return 906;                                                // "STOLE ICON(S) FROM "
    case 3: return 903;                                                // "ATTACKED A FRIEND OF ", which the ranking leaves out
    case 4: return 904;                                                // "KILLED A FRIEND OF "
    case 5: return 902;                                                // "ORDERED AN ATTACK ON "
    case 6: return 905;                                                // "ATTACKED AN ENEMY OF "
    case 7: return 907;                                                // "CAME TO THE AID OF "
    case 8: return 901;                                                // "HELPED "
    default: return before;
    }
}

// seg9:0x8838(i) after ship i's 3017 line, when what it remembers of the player is stronger than 5:
// "THE EAGLE OWES YOU ONE. " or "THE EAGLE HOLDS A GRUDGE AGAINST YOU. ", nothing for a dead ship
// [BYTES seg9:0x840b-0x8424 seg9:0x8838-0x88b9].
std::string owed_line(const DebriefShip& sh, const PageText& t) {
    if (sh.strength <= kFaintMemory || !sh.alive) return {};
    const bool friendly = static_cast<std::int8_t>(sh.relation) > kLastHostileKind;
    return sh.name + t.load(friendly ? kStrOwesOne : kStrHoldsGrudge) + ". ";
}

// 3017 for each of them, each at once followed by its owed_line [BYTES seg9:0x82df-0x8442].
std::string relation_lines(const DebriefInputs& in, const PageText& t) {
    std::string s;
    int verb = 1;  // [bp-0x130], 1 after the ranking [BYTES seg9:0x824f]
    for (const DebriefShip* sh : dealt_with_most(in)) {
        verb = relation_verb(in, *sh, verb);
        s += t.format(kStrRelation, {FArg(verb), FArg(sh->same_team ? 1 : 0), FArg(sh->name),
                                     FArg(sh->same_team ? 0 : 1), FArg(sh->team_name)});
        s += owed_line(*sh, t);
    }
    return s;
}

// The meeting in Dodge City [BYTES seg9:0x87da-0x8826].
std::string dodge_city_line(const DebriefInputs& in, const PageText& t) {
    if (!in.dodge_city) return {};
    return std::string(kPageBreak) + kPageBreak + in.dodge_name + t.load(kStrDodgeCity);
}

}  // namespace

std::string DebriefPage::text() const {
    std::string page = wave + ships + teams;
    if (page.size() > kDebriefPageMost) page.resize(kDebriefPageMost);
    return page;
}

DebriefPage debrief_page(const DebriefInputs& in, const LangLookup& lang, int phase, const std::function<int()>& rand) {
    const PageText t{lang, phase, rand};
    DebriefPage page;
    page.wave = directory_lines(in, t);
    if (in.kind == kKindRace) {  // and the page ends there [BYTES seg9:0x71d3 seg9:0x71d8 seg9:0x7db5]
        page.wave += race_block(in, t);
        return page;
    }
    page.wave += play_time(in, t);
    if (in.kind == kKindDuel) {  // and here [BYTES seg9:0x7e13 seg9:0x7fa0]
        page.wave += duel_block(in, t);
        return page;
    }
    page.wave += icons_taken(in, t);
    if (in.revenge) page.ships += revenge_line(t);
    page.ships += dead_ships(in, t);
    page.ships += relation_lines(in, t);
    // Two breaks, then the team paragraph [BYTES seg9:0x8447 seg9:0x844f seg9:0x8455-0x87d9].
    page.teams = std::string(kPageBreak) + kPageBreak + relations_paragraph(in.relations, lang) + dodge_city_line(in, t);
    return page;
}

std::string debrief_text(const DebriefInputs& in, const LangLookup& lang, int phase,
                         const std::function<int()>& rand) {
    return debrief_page(in, lang, phase, rand).text();
}

// ---- the page's inputs from the World

namespace {

// How many of team t's three killer slots name the player in this wave: j < 3 with word DGROUP:0x4eec +
// 2(3t + j) = DGROUP:0x931c and word DGROUP:0x4fd0 + 2(3t + j) = DGROUP:0x91f8 [BYTES
// seg9:0x8044-0x806a seg9:0x8540-0x857b].
std::int16_t killer_slots_of_player(const world::World& w, int t) {
    const world::ContactWords& cw = world::contact_words(w);
    std::int16_t n = 0;
    for (int j = 0; j < 3; ++j) {
        const std::size_t i = static_cast<std::size_t>(3 * t + j);
        if (w.killers[i] == w.player_roster && cw.killer_waves[i] == w.wave) ++n;
    }
    return n;
}

}  // namespace

bool enforcers_seek_revenge(const world::World& w) {
    bool out = false;  // [bp-0xea] [BYTES seg9:0x800e-0x8037]
    for (int i = 0; i <= w.last_ship && world::ship_ok(i); ++i)
        out = out || (world::ship_team(w, i) == world::kTeamEnforcers &&
                      world::rec_ok(w.pools, world::kPoolShips, i) && w.pools.rec(world::kPoolShips, i).state != world::kStateOffWorld);
    return out && killer_slots_of_player(w, world::kTeamEnforcers) != 0;
}

namespace {

// What the page reads of ship i.
DebriefShip debrief_ship(const world::World& w, int i, const DebriefNames& names) {
    const world::ShipRecord& r = w.ships[static_cast<std::size_t>(i)];
    const int team = world::ship_team(w, i);
    DebriefShip sh;
    sh.alive = r.alive != 0;
    sh.team7 = team == world::kTeamEnforcers;
    sh.same_team = team == world::ship_team(w, w.player);  // [bp-0x1c] [BYTES seg9:0x7012-0x701c]
    sh.killer_pool = r.est_pool;
    sh.killer_rec = r.est_rec;
    if (world::ship_ok(w.player)) {
        const std::size_t p = static_cast<std::size_t>(w.player);
        sh.relation = r.memory_kind[p];
        sh.strength = r.revenge[p];
        for (std::size_t k = 0; k < sh.towards.size(); ++k) sh.towards[k] = r.events[9 * p + k];
    }
    if (names.object) {
        sh.name = names.object(0, world::kPoolShips, i, 1);  // [BYTES seg9:0x816d-0x817e seg9:0x8376-0x838a]
        // Mode 1, "THE", for a ship and mode 2, "A", for any other object [BYTES seg9:0x81a1-0x81b9]; only
        // a line of 3014 asks for it.
        if (!sh.alive && !sh.team7)
            sh.killer_name = names.object(1, r.est_pool, r.est_rec, r.est_pool == world::kPoolShips ? 1 : 2);
    }
    if (names.team) sh.team_name = names.team(team);  // [BYTES seg9:0x8392-0x83a9]
    return sh;
}

// The counters of the fights between the player and the ships he fought [BYTES seg9:0x7e29-0x7e41].
DebriefDuel debrief_duel(const world::World& w) {
    const world::ContactWords& cw = world::contact_words(w);
    DebriefDuel d;
    d.opponents = w.last_ship;
    d.hits = cw.hits_dealt;
    d.damage = to_i32(cw.damage_dealt);
    d.hits_taken = cw.hits_taken;
    d.damage_taken = to_i32(cw.damage_taken);
    if (world::ship_ok(w.player)) d.engine = w.ships[static_cast<std::size_t>(w.player)].engine_health;
    return d;
}

}  // namespace

DebriefInputs debrief_inputs(const world::World& w, const DebriefNames& names) {
    DebriefInputs in;
    in.kind = w.kind;                     // DGROUP:0x9320
    in.directory = w.handover.directory;  // DGROUP:0x38c8
    in.race = w.handover.race;            // DGROUP:0x94e
    in.score = w.score;                   // DGROUP:0x1e58
    in.icons = w.directory_icons;         // DGROUP:0x94a6
    if (w.record >= 0 && static_cast<std::size_t>(w.record) < w.records.size()) {
        const world::DirRecord& d = w.records[static_cast<std::size_t>(w.record)];
        in.destroyed = d.word(nav::kDirDestroyed);
        in.captured = d.word(nav::kDirCaptured);
        in.dir_state = d.byte(nav::kDirState);
    }
    in.pilot = names.pilot;  // DGROUP:0x380c
    in.seconds = w.seconds;  // DGROUP:0x934e
    in.player = w.player;
    if (world::ship_ok(w.player)) {
        const world::ShipRecord& p = w.ships[static_cast<std::size_t>(w.player)];
        in.cap = world::sub16(p.captured, w.captured_at_start);    // [BYTES seg9:0x701f-0x7027]
        in.des = world::sub16(p.destroyed, w.destroyed_at_start);  // [BYTES seg9:0x702a-0x7032]
    }
    for (int i = 0; i <= w.last_ship && world::ship_ok(i); ++i) in.ships.push_back(debrief_ship(w, i, names));
    in.revenge = enforcers_seek_revenge(w);
    in.dodge_city = w.duel_challenger != -1;  // [BYTES seg9:0x87da]
    // The ship that holds the challenger's roster record, by its name with its article
    // [BYTES seg9:0x87f1-0x880e].
    if (in.dodge_city && names.object)
        in.dodge_name =
            names.object(1, world::kPoolShips, world::ship_with_roster(w, w.duel_challenger, w.last_ship), 1);
    in.relations = debrief_relations(w, names.team);
    in.duel = debrief_duel(w);
    return in;
}

std::string relations_paragraph(const DebriefRelations& r, const LangLookup& lang) {
    using world::mul16;
    using world::sub16;
    const auto L = [&](int id) { return lang ? lang(id) : std::string(); };
    std::array<std::int16_t, 2> best_d{0, 0};  // [BYTES seg9:0x8455-0x8470]
    std::array<int, 2> best_t{-1, -1};
    std::array<std::int16_t, 2> vsel{0, 0};
    int count = 0;  // [bp-0x1e]
    for (std::size_t k = 0; k < 2; ++k) {          // [BYTES seg9:0x8619-0x8627]
        for (int t = 0; t < 8; ++t) {
            const std::size_t tu = static_cast<std::size_t>(t);
            if (t == r.tp || !r.present[tu] || (k != 0 && t == best_t[0])) continue;  // [BYTES seg9:0x85ca-0x85e6]
            const std::int16_t d = sub16(r.now[tu], r.start[tu]);                    // [BYTES seg9:0x85e8-0x8601]
            const std::int16_t v = r.v[tu];
            if (abs16(sub16(d, mul16(50, v))) > abs16(best_d[k]) || v != 0) {        // [BYTES seg9:0x857d-0x85be]
                vsel[k] = v;
                best_d[k] = d;
                best_t[k] = t;
                ++count;
            }
        }
    }
    if (count == 0) return L(kStrNoChange);  // [BYTES seg9:0x87d2]
    const auto name = [&](int t) { return t >= 0 && t < 8 ? r.names[static_cast<std::size_t>(t)] : std::string(); };
    const auto verb = [&](std::int16_t d, std::int16_t v) {  // [BYTES seg9:0x86d6-0x8727 seg9:0x8778-0x87c1]
        if (v != 0) return L(917) + (v == 2 ? L(918) : v > 2 ? L(919)
                                                             : std::string()) +
                           L(884);
        return L(798) + (d < 0 ? L(878) : L(799)) + L(248);
    };
    std::string page = L(2514) + name(best_t[0]);  // seg9:0x95ba(2514), seg13:0x218a
    const bool both = count > 1 && ((best_d[0] < 0 && best_d[1] < 0) || (best_d[0] > 0 && best_d[1] > 0) ||
                                    (vsel[0] != 0 && vsel[0] == vsel[1]));  // [BYTES seg9:0x865a-0x8689]
    if (both) page += " " + L(795) + L(2514) + name(best_t[1]);  // DGROUP:0xa56 " "
    page += verb(best_d[0], vsel[0]);
    if (!both && count > 1) page += " " + L(795) + L(2514) + name(best_t[1]) + verb(best_d[1], vsel[1]);  // DGROUP:0xa58
    page += ". ";
    return page;
}

void snapshot_relations(world::World& w) {
    const int tp = world::ship_team(w, w.player);
    for (int t = 0; t < 8; ++t) relations_snapshot(w).start_attitudes[static_cast<std::size_t>(t)] = world::team_word(w, t, tp);
}

DebriefRelations debrief_relations(const world::World& w, const std::function<std::string(int)>& team_name) {
    DebriefRelations r;
    r.tp = world::ship_team(w, w.player);
    for (int j = 0; j <= w.last_ship && j < world::kShipCount; ++j) {  // [BYTES seg9:0x8472-0x84bb]
        const int t = world::ship_team(w, j);
        if (t >= 0 && t < 8) r.present[static_cast<std::size_t>(t)] = true;
    }
    for (int t = 0; t < 8; ++t) {
        const std::size_t tu = static_cast<std::size_t>(t);
        r.now[tu] = world::team_word(w, t, r.tp);
        r.start[tu] = relations_snapshot(w).start_attitudes[tu];
        r.v[tu] = killer_slots_of_player(w, t);  // [BYTES seg9:0x8540-0x857b]
        if (team_name) r.names[tu] = team_name(t);
    }
    return r;
}

DebriefBox debrief_box(int W, int H, int wave, const LangLookup& lang) {
    DebriefBox b;
    // SetRect(DGROUP:0x6084, W/2 - 0x122, H/2 - 0xad, W/2 + 0x122, H/2 + 0xad) [BYTES
    // seg9:0x6e29-0x6e4f].
    b.L = half32(W) - 0x122;
    b.T = half32(H) - 0xad;
    b.R = half32(W) + 0x122;
    b.B = half32(H) + 0xad;
    b.cL = std::max(b.L - 6, 0);   // [BYTES seg9:0x6e5e]
    b.cR = std::min(b.R + 6, W);   // [BYTES seg9:0x6e72]
    b.frame = Bevel{2, b.L - 6, b.T - 15, b.R + 6, b.B + 6};       // [BYTES seg9:0x6e8d]
    b.title_bar = Bevel{-1, b.cL, b.T - 15, b.cR, b.T + 10};       // [BYTES seg9:0x6ead]
    std::string title;
    lang_format_into(title, kStrDebriefTitle, 1, {FArg(wave)}, lang);  // [BYTES seg9:0x6ec4]
    b.title = Label{b.cL + 5, b.T - 13, 22, 10, kTaLeft, title};       // [BYTES seg9:0x6eec]
    b.esc = Label{b.cR - 7, b.T - 6, 14, 0, kTaRight, lang ? lang(kStrEscContinue) : std::string()};  // [BYTES seg9:0x6f22]
    b.ox = b.L + 14;  // DGROUP:0x5000 [BYTES seg9:0x6f2e]
    b.oy = b.T + 18;  // DGROUP:0x5002 [BYTES seg9:0x6f37]
    b.clip_l = b.L;   // CreateRectRgn(L, T + 18, R, B) [BYTES seg9:0x6f60]
    b.clip_t = b.T + 18;
    b.clip_r = b.R;
    b.clip_b = b.B;
    return b;
}

std::vector<GameOverLine> game_over_lines(int W, int H, int wave, int captured, int destroyed,
                                          std::uint32_t score, bool player_game,
                                          const LangLookup& lang) {
    std::vector<GameOverLine> v;
    if (!player_game) return v;  // [BYTES seg9:0x6a20 seg9:0x6a25]
    auto text = [&](int id, const std::vector<FArg>& a) {
        std::string s;
        lang_format_into(s, id, 1, a, lang);
        return s;
    };
    const int cx = half32(W), cy = half32(H);
    // [BYTES seg9:0x6a32 seg9:0x6a5c] 325 "GAME OVER", centred, 0x020080ff.
    v.push_back({6, 0x020080ffu, cx, cy - 0xaf, lang ? lang(325) : std::string()});
    // [BYTES seg9:0x6a72 seg9:0x6aa0] 2532 "LAST WAVE: %d" with DGROUP:0x91f8.
    v.push_back({0, 0x00008000u, cx - 0xf0, cy - 0x73, text(2532, {FArg(wave)})});
    // [BYTES seg9:0x6ab2 seg9:0x6ae0] 2533 "ICONS:".
    v.push_back({0, 0x00008000u, cx - 0xf0, cy - 0x55, text(2533, {})});
    // [BYTES seg9:0x6afc seg9:0x6b2a] 2534 "CAPTURED: %d" with the player's word +0xd2.
    v.push_back({2, 0x00008000u, cx + 0x7c, cy - 0x55, text(2534, {FArg(captured)})});
    // [BYTES seg9:0x6b46 seg9:0x6b74] 2535 "DESTROYED: %d" with the player's word +0xd0.
    v.push_back({2, 0x00008000u, cx + 0x7c, cy - 0x37, text(2535, {FArg(destroyed)})});
    // [BYTES seg9:0x6b8b seg9:0x6bb6] 2536 "SCORE: %l" with DGROUP:0x1e58, red.
    v.push_back({6, 0x000000ffu, cx, cy + 0x41, text(2536, {FArg(static_cast<unsigned long>(score))})});
    return v;
}

void Debriefing::start(const Setup& s, std::string text) {
    setup_ = s;
    text_ = std::move(text);
    loaded_ = false;  // DGROUP:0x6078 = 0: the briefing's last phase freed it (s1-end.md 4a.2)
}

void draw_debrief_box(Canvas& c, const DebriefBox& b) {
    // [BYTES seg9:0x6e7b-0x6e8d]
    draw_bevel(c, b.frame.width, b.frame.l, b.frame.t, b.frame.r, b.frame.b);
    // [BYTES seg9:0x6e95-0x6ead]
    draw_bevel(c, b.title_bar.width, b.title_bar.l, b.title_bar.t, b.title_bar.r, b.title_bar.b);
    draw_label(c, b.title);  // [BYTES seg9:0x6eb5-0x6eec]
    draw_label(c, b.esc);    // [BYTES seg9:0x6ef2-0x6f22]
}

void Debriefing::frame(shell::GameState& s, int arg) {
    // 1. Not in the demo, not while now = DGROUP:0x1e70 [BYTES seg9:0x6e00 seg9:0x6e10].
    if (!setup_.player_game || s.now() == s.deadlines().debrief_next) return;
    const int phase = s.briefing_phase();
    const bool just_made = arg != 0 || !loaded_;
    if (just_made) {  // [BYTES seg9:0x6e15-0x6e21]
        box_ = debrief_box(setup_.W, setup_.H, setup_.wave,
                           [this](int id) { return h_.lang(id); });
        draw_debrief_box(c_, box_);
        // The box's inside is not filled: it is seg9:0x6cc4's black [BYTES seg9:0x6d7a].
        c_.clip(true, box_.clip_l, box_.clip_t, box_.clip_r, box_.clip_b);  // [BYTES seg9:0x6f73]
        typer_.set_origin(box_.ox, box_.oy, box_.R);  // DGROUP:0x6088 = R, the wrap edge
        if (!loaded_) {
            // seg17:0x30b0(11, 3500) in state 2: wrap on, kind 2, the 2000-byte block, the hold,
            // then seg17:0x2c5a(1, 0) with the CRT flash [BYTES seg9:0x6f80 seg9:0x6f87
            // seg17:0x30c3 seg17:0x30ca seg17:0x30d0 seg17:0x318e seg17:0x32c4 seg17:0x32cd].
            typer_.set_page(text_, true, 3500);
            loaded_ = true;
            typer_.step(s.now(), 1, 0, phase);
        } else {
            typer_.step(s.now(), 1, 1, phase);  // seg17:0x2c5a(1, 1) [BYTES seg9:0x6f95]
        }
    } else {
        c_.clip(true, box_.clip_l, box_.clip_t, box_.clip_r, box_.clip_b);  // [BYTES seg9:0x6fac]
    }
    // 8. The step and DGROUP:0x1e74 [BYTES seg9:0x6fb1-0x6fe1]. The original skips the step without a
    // page block (DGROUP:0x6078) and then compares a local it never set; the port's page is a string,
    // and every frame that gets here has it.
    const int r = typer_.step(s.now(), 0, 0, phase);
    if (world::computer_flies(h_.play_mode()) && r == 1) s.deadlines().debrief_nav = s.now() + 3000;
    c_.clip(false, 0, 0, 0, 0);
}

}  // namespace is::briefing
