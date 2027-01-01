// The debriefing's page from the World (src/briefing/debriefing.h debrief_inputs, debrief_page): the
// names, teams and event bytes of the ships, what the ships remember of the player after the wave end's
// directory step, and the lines 3013, 3014, 3017 and 881 / 882. Two pages are the original's own: the
// first wave of a restored game with ship words written into it, which ended in the debriefing by its
// timer.
#include "doctest.h"

#include <array>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "briefing/debriefing.h"
#include "hud/activity.h"
#include "world/hazard_blocks.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/world.h"

using namespace is;
using namespace is::briefing;
using world::World;

namespace {

// The ENG_LANG.DLL strings of the page and of its ships' names (work/assets/eng_lang.dll/strings.tsv).
std::string page_string(int id) {
    // clang-format off
    static const std::map<int, std::string> m = {
        {153, "Rock^N"}, {154, "Defender^N"}, {318, "DIRECTORY"}, {347, "Ambulance^N"}, {362, "Gate Block^N"}, {545, ": "},
        {629, " WOULD LIKE TO MEET YOU IN DODGE CITY."},
        {789, "RELATIONS WITH OTHER TEAMS HAVE NOT CHANGED."}, {870, "YOU PLAYED FOR"},
        {879, "WAS KILLED BY "}, {881, " OWES YOU ONE"}, {882, " HOLDS A GRUDGE AGAINST YOU"},
        {884, " VENGEANCE LATER"}, {885, "YOU "}, {893, "KILLED "}, {900, "FOUGHT WITH "}, {901, "HELPED "},
        {902, "ORDERED AN ATTACK ON "}, {903, "ATTACKED A FRIEND OF "}, {904, "KILLED A FRIEND OF "},
        {905, "ATTACKED AN ENEMY OF "}, {906, "STOLE ICON(S) FROM "}, {907, "CAME TO THE AID OF "},
        {917, " WILL SEEK"}, {1997, "YOU FOUGHT FOR"}, {2146, "DUEL"}, {2239, "RACE TRACK"},
        {2507, "ICON HAS BEEN"}, {2508, "THERE IS"}, {2509, "THERE ARE"}, {2510, "MINUTE"}, {2511, "SECOND"},
        {2514, " THE "}, {2515, "ICON"}, {2700, "THE "}, {2701, "THE "}, {2702, "THE "}, {2703, "THE "},
        {2720, "A "}, {2721, "AN "}, {2722, "A "}, {2723, "AN "}, {2726, "A "}, {2727, "AN "},
        {3004, "%<SCORE: %l%N%>%N"}, {3007, "THUS FAR, %# CAPTURED AND %# DESTROYED. %? %# REMAINING. "},
        {3010, "%? %<%#, %>%#"},
        {3012, ", %<CAPTURING %#%<DESTROYING %#%>%<BUT HAVE NO ICONS TO SHOW FOR IT%>. "},
        {3013, "THE %s WILL SEEK REVENGE AGAINST YOU FOR KILLING THEIR TEAMMATE. "},
        {3014, "%<YOUR TEAMMATE, %>%s%<,%> "}, {3017, "YOU %S%<YOUR TEAMMATE, %>%s%< FROM THE %s TEAM%>. "},
        {12507, "ICONS HAVE BEEN"}, {12510, "MINUTES"}, {12511, "SECONDS"}, {12515, "ICONS"},
    };
    // clang-format on
    const auto it = m.find(id);
    return it == m.end() ? std::string() : it->second;
}

struct NameHost final : hud::ActivityHost {
    bool load(int id, std::string& buf, int cap) override {
        const std::string s = page_string(id);
        if (s.empty()) return false;
        buf = s.substr(0, static_cast<std::size_t>(cap - 1));
        return true;
    }
};

std::string team_name(int t) {
    static const std::vector<std::string> kTeams = {"AVENGERS", "PREDATORS", "FUZZY ONES", "PIRATES",
                                                    "KNIGHTS", "SPEED DEMONS", "RENEGADES", "ENFORCERS"};
    return t >= 0 && t < 8 ? kTeams[static_cast<std::size_t>(t)] : std::string();
}

// Wave 3 of the recorded game: the player (record 0), a teammate, a ship of the FUZZY ONES and one of
// the PREDATORS, all alive, three icons left.
struct Wave3 {
    World w;
    NameHost host;
    Wave3() {
        w.player_game = 1;
        w.player = 0;
        w.player_roster = 0;
        w.last_ship = 3;
        w.wave = 3;
        w.score = 900;
        w.seconds = 3;
        w.directory_icons = 3;
        w.handover.directory = "E:\\GAMES\\";
        w.records.resize(1);
        w.roster.resize(4);
        w.roles.ships = world::kPoolShips;
        w.pools.resize(world::kPoolShips, world::kShipCount);
        const std::array<std::int16_t, 4> teams = {0, 0, 2, 1};
        const std::array<const char*, 4> ships = {"TRANSFORMER", "GOLDEN VIPER", "PLATYPUS", "EAGLE"};
        for (int i = 0; i < 4; ++i) {
            const auto u = static_cast<std::size_t>(i);
            w.ship(i).design_index = static_cast<std::int16_t>(i);
            w.ship(i).roster_index = static_cast<std::int16_t>(i);
            w.ship(i).alive = 1;
            w.ship_object(i).state = 0;
            w.design_ratings[u].team = teams[u];
            w.design_names[u] = ships[u];
        }
        w.pool8[1].at(world::HazardEntryLayout::kKind) = 3;  // the second post of gate 0
    }
    world::ShipRecord& ship(int i) { return w.ship(i); }
    // This wave's sum of the event kind `kind` toward the player, byte +0xf6 + 9·0 + kind.
    void event(int i, int kind, std::int8_t v) { w.ship(i).events[static_cast<std::size_t>(kind)] = v; }
    void kill(int i, int pool, int rec) {
        ship(i).alive = 0;
        ship(i).est_pool = static_cast<std::int16_t>(pool);
        ship(i).est_rec = static_cast<std::int16_t>(rec);
    }
    // The wave end's step that the page reads the result of (seg9:0x2828 -> seg14:0x421c).
    void remember() {
        for (int i = 0; i <= w.last_ship; ++i) world::relation_memory(w, i);
    }
    DebriefPage page(const std::function<int()>& rand = {}) {
        const DebriefNames names{[this](int caps, int pool, int rec, int mode) {
                                     return hud::object_name(w, host, caps, pool, rec, mode);
                                 },
                                 team_name, "PILOT"};
        return debrief_page(debrief_inputs(w, names), page_string, 18, rand);
    }
};

// The page's words: the picture of a page shows where a line wraps, not its spaces.
std::vector<std::string> words(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> v;
    for (std::string word; in >> word;) v.push_back(word);
    return v;
}

}  // namespace

TEST_CASE("debriefing: the original's page of a teammate who holds a grudge") {
    Wave3 g;
    // Record 1's event kind 1 (attacked me) and record 2's kind 8 (came to my aid), 10 each.
    g.event(1, 1, 10);
    g.event(2, 8, 10);
    g.remember();
    CHECK(g.ship(1).memory_kind[0] == 1);  // as the original's bytes read after the page
    CHECK(g.ship(2).memory_kind[0] == 8);
    CHECK(words(g.page().text()) ==
          words("DIRECTORY: E:\\GAMES\\ SCORE: 900 "
                "THUS FAR, 0 ICONS HAVE BEEN CAPTURED AND 0 ICONS HAVE BEEN DESTROYED. THERE ARE 3 ICONS REMAINING. "
                "YOU PLAYED FOR 3 SECONDS, BUT HAVE NO ICONS TO SHOW FOR IT. YOU FOUGHT WITH YOUR TEAMMATE, THE "
                "GOLDEN VIPER. THE GOLDEN VIPER HOLDS A GRUDGE AGAINST YOU. "
                "RELATIONS WITH OTHER TEAMS HAVE NOT CHANGED."));
    // The PLATYPUS, which the player helped, has no line: kind 8 is not in the sum [BYTES seg9:0x8218-0x821c].
}

TEST_CASE("debriefing: the original's page of two dead ships and one that owes the player") {
    Wave3 g;
    g.w.seconds = 2;
    g.kill(1, 14, 0);
    g.kill(3, 8, 1);
    g.event(1, 1, 10);
    g.event(2, 6, 10);
    g.remember();
    CHECK(g.ship(1).memory_kind[0] == 1);
    CHECK(g.ship(2).memory_kind[0] == 6);
    CHECK(words(g.page().text()) ==
          words("DIRECTORY: E:\\GAMES\\ SCORE: 900 "
                "THUS FAR, 0 ICONS HAVE BEEN CAPTURED AND 0 ICONS HAVE BEEN DESTROYED. THERE ARE 3 ICONS REMAINING. "
                "YOU PLAYED FOR 2 SECONDS, BUT HAVE NO ICONS TO SHOW FOR IT. YOUR TEAMMATE, THE GOLDEN VIPER, WAS "
                "KILLED BY YOU . THE EAGLE WAS KILLED BY A GATE BLOCK. YOU KILLED YOUR TEAMMATE, THE GOLDEN VIPER. "
                "YOU ATTACKED AN ENEMY OF THE PLATYPUS FROM THE FUZZY ONES TEAM. THE PLATYPUS OWES YOU ONE. "
                "RELATIONS WITH OTHER TEAMS HAVE NOT CHANGED."));
}

TEST_CASE("debriefing: a dead ship's line names its killer, an Enforcer has none") {
    Wave3 g;
    CHECK(g.page().ships.empty());
    g.kill(3, 14, 2);  // a ship by its name with "THE" [BYTES seg9:0x81a1]
    CHECK(g.page().ships == "THE EAGLE WAS KILLED BY THE PLATYPUS. ");
    g.kill(3, 2, 0);  // any other object with "A" [BYTES seg9:0x81a5]
    CHECK(g.page().ships == "THE EAGLE WAS KILLED BY A DEFENDER. ");
    g.kill(3, 7, 0);
    CHECK(g.page().ships == "THE EAGLE WAS KILLED BY AN AMBULANCE. ");
    g.kill(3, 14, 0);
    CHECK(g.page().ships == "THE EAGLE WAS KILLED BY YOU . ");
    // Itself: one rand() for a string that the language file lacks [BYTES seg9:0x81c4].
    int draws = 0;
    g.kill(3, 14, 3);
    CHECK(g.page([&draws] { return ++draws; }).ships == "THE EAGLE . ");
    CHECK(draws == 1);
    // Team 7 makes no line and draws nothing [BYTES seg9:0x815f-0x8164].
    g.w.design_ratings[3].team = 7;
    CHECK(g.page([&draws] { return ++draws; }).ships.empty());
    CHECK(draws == 1);
}

TEST_CASE("debriefing: an Enforcer is not among the ships the player dealt with [BYTES seg9:0x82a9-0x82b9]") {
    Wave3 v;
    v.w.design_ratings[2].team = world::kTeamEnforcers;
    v.event(2, 1, 50);
    v.event(3, 1, 10);
    v.remember();
    const std::string ships = v.page().ships;
    CHECK(ships.find("PLATYPUS") == std::string::npos);
    CHECK(ships.find("YOU FOUGHT WITH THE EAGLE") != std::string::npos);
}

TEST_CASE("debriefing: only the player's own kill is KILLED, another's stays FOUGHT WITH [BYTES seg9:0x8311-0x8336]") {
    Wave3 v;
    v.event(2, 1, 50);
    v.event(3, 1, 10);
    v.kill(2, world::kPoolShips, 0);
    v.kill(3, world::kPoolShips, 1);
    v.remember();
    const std::string ships = v.page().ships;
    CHECK(ships.find("YOU KILLED THE PLATYPUS") != std::string::npos);
    CHECK(ships.find("YOU FOUGHT WITH THE EAGLE") != std::string::npos);
}

TEST_CASE("debriefing: a ship is its own killer by the pool and the record, not by the record alone [BYTES seg9:0x80c4]") {
    Wave3 v;
    v.kill(2, world::kPoolRocks, 2);  // the rock of its own number
    v.kill(3, world::kPoolShips, 3);
    v.remember();
    int draws = 0;
    const std::string ships = v.page([&draws]() -> int { return ++draws; }).ships;
    CHECK(ships.find("THE PLATYPUS WAS KILLED BY A ROCK. ") != std::string::npos);
    CHECK(draws == 1);  // the EAGLE's alone [BYTES seg9:0x81c4]
}

TEST_CASE("debriefing: the owed line needs a living ship and a memory above 5") {
    Wave3 g;
    g.event(2, 6, 6);
    g.remember();
    CHECK(g.ship(2).revenge[0] == 6);
    const std::string relation = "YOU ATTACKED AN ENEMY OF THE PLATYPUS FROM THE FUZZY ONES TEAM. ";
    CHECK(g.page().ships == relation + "THE PLATYPUS OWES YOU ONE. ");
    g.ship(2).revenge[0] = 5;  // `jle` [BYTES seg9:0x8416-0x841b]
    CHECK(g.page().ships == relation);
    g.ship(2).revenge[0] = 6;
    g.kill(2, 3, 0);  // the relation line stays, the owed line goes [BYTES seg9:0x885e-0x8863]
    CHECK(g.page().ships == "THE PLATYPUS WAS KILLED BY A ROCK. " + relation);
}

TEST_CASE("debriefing: the verb of each event kind and the side of the owed line") {
    const std::map<int, std::string> verbs = {{1, "FOUGHT WITH "}, {2, "STOLE ICON(S) FROM "}, {4, "KILLED A FRIEND OF "}, {5, "ORDERED AN ATTACK ON "}, {6, "ATTACKED AN ENEMY OF "}, {7, "CAME TO THE AID OF "}, {8, "HELPED "}};
    for (const auto& [kind, verb] : verbs) {
        Wave3 g;
        g.ship(3).memory_kind[0] = static_cast<std::uint8_t>(kind);
        g.ship(3).revenge[0] = 10;
        g.event(3, 1, 1);  // any event of the wave puts the ship on the list
        CHECK(g.page().ships == "YOU " + verb + "THE EAGLE FROM THE PREDATORS TEAM. THE EAGLE" +
                                    (kind > 5 ? " OWES YOU ONE. " : " HOLDS A GRUDGE AGAINST YOU. "));
    }
    for (const int kind : {0, 3}) {  // no line [BYTES seg9:0x8241-0x824d]
        Wave3 g;
        g.ship(3).memory_kind[0] = static_cast<std::uint8_t>(kind);
        g.ship(3).revenge[0] = 10;
        g.event(3, 1, 1);
        CHECK(g.page().ships.empty());
    }
}

TEST_CASE("debriefing: the bytes toward the player are those of the player's own ship record") {
    // After a perspective shift the player is another record: byte +0xee + 2, word +0x72 + 4 and the bytes
    // from +0xf6 + 18 on [BYTES seg9:0x8202-0x820c seg9:0x8410-0x8416 seg9:0x843d].
    Wave3 g;
    g.w.player = 2;
    g.w.player_roster = 2;
    g.ship(3).events[9 * 2 + 1] = 12;
    g.remember();
    CHECK(g.page().ships == "YOU FOUGHT WITH THE EAGLE FROM THE PREDATORS TEAM. THE EAGLE HOLDS A GRUDGE AGAINST YOU. ");
}

namespace {

// Team 7's first killer slot names the player in this wave: DGROUP:0x4f16 and DGROUP:0x4ffa.
void enforcers_remember_player(World& w) {
    w.killers[21] = w.player_roster;
    world::contact_words(w).killer_waves[21] = w.wave;
}

}  // namespace

TEST_CASE("debriefing: the Enforcers' revenge needs a ship of team 7 and a slot of this wave") {
    Wave3 g;
    enforcers_remember_player(g.w);
    CHECK_FALSE(enforcers_seek_revenge(g.w));  // no ship of team 7 [BYTES seg9:0x8021-0x8026]
    g.w.design_ratings[3].team = 7;
    CHECK(enforcers_seek_revenge(g.w));
    g.ship(3).alive = 0;  // a dead one counts: there is no test of `alive`
    CHECK(enforcers_seek_revenge(g.w));
    g.w.ship_object(3).state = 100;  // one that waits outside does not [BYTES seg9:0x8030-0x8035]
    CHECK_FALSE(enforcers_seek_revenge(g.w));
    g.w.ship_object(3).state = 1;
    CHECK(enforcers_seek_revenge(g.w));
    world::contact_words(g.w).killer_waves[21] = 2;  // the slot of another wave [BYTES seg9:0x805a-0x805e]
    CHECK_FALSE(enforcers_seek_revenge(g.w));
    world::contact_words(g.w).killer_waves[21] = 3;
    g.w.killers[21] = 1;  // the slot of another killer [BYTES seg9:0x8051-0x8055]
    CHECK_FALSE(enforcers_seek_revenge(g.w));
    g.w.killers[23] = 0;  // any of the three will do
    world::contact_words(g.w).killer_waves[23] = 3;
    CHECK(enforcers_seek_revenge(g.w));
}

TEST_CASE("debriefing: the Enforcers' line stands before the dead ships', without the team's name [DESIGN ADR 0016]") {
    Wave3 g;
    enforcers_remember_player(g.w);
    g.w.design_ratings[2].team = 7;
    g.kill(3, 14, 0);
    CHECK(g.page().ships ==
          "THE  WILL SEEK REVENGE AGAINST YOU FOR KILLING THEIR TEAMMATE. THE EAGLE WAS KILLED BY YOU . ");
    // The team paragraph counts the same slots, and there the name is read rightly.
    CHECK(g.page().teams.find(" THE ENFORCERS WILL SEEK VENGEANCE LATER. ") != std::string::npos);
}

TEST_CASE("debriefing: the ship that waits in Dodge City, by its roster record") {
    Wave3 g;
    CHECK(g.page().teams.find("DODGE CITY") == std::string::npos);
    g.ship(2).roster_index = 3;  // the challenger's record, not its ship slot [BYTES seg9:0x87f9-0x8801]
    g.ship(3).roster_index = 2;
    g.w.duel_challenger = 3;
    CHECK(g.page().teams ==
          " \r\n \r\nRELATIONS WITH OTHER TEAMS HAVE NOT CHANGED. \r\n \r\nTHE PLATYPUS WOULD LIKE TO MEET YOU IN DODGE CITY.");
}

TEST_CASE("debriefing: a race's page and a duel's have no line about ships or teams") {
    for (const std::int16_t kind : {std::int16_t{6}, std::int16_t{7}}) {
        Wave3 g;
        g.w.kind = kind;
        g.kill(3, 14, 0);
        g.event(2, 6, 10);
        g.w.duel_challenger = 2;
        enforcers_remember_player(g.w);
        g.w.design_ratings[1].team = 7;
        const DebriefPage p = g.page();
        CHECK(p.ships.empty());  // [BYTES seg9:0x7db5 seg9:0x7fa0]
        CHECK(p.teams.empty());
        CHECK(p.text().find("CAPTURING") == std::string::npos);
        CHECK(p.text().find("NO ICONS TO SHOW") == std::string::npos);
        // A race has no play time either [BYTES seg9:0x71d8].
        CHECK((p.text().find("YOU FOUGHT FOR 3 SECONDS") != std::string::npos) == (kind == 7));
    }
}

TEST_CASE("debriefing: the inputs of the player and the directory") {
    Wave3 g;
    g.ship(0).captured = 7;
    g.ship(0).destroyed = 4;
    g.w.captured_at_start = 5;
    g.w.destroyed_at_start = 4;
    const DebriefInputs in = debrief_inputs(g.w, DebriefNames{{}, team_name, "PILOT"});
    CHECK(in.cap == 2);
    CHECK(in.des == 0);
    CHECK(in.pilot == "PILOT");
    CHECK(in.ships.size() == 4);
    CHECK(in.ships[2].team_name == "FUZZY ONES");
    CHECK(in.ships[1].same_team);
    CHECK_FALSE(in.ships[2].same_team);
    CHECK(in.ships[2].name.empty());  // without a namer
    // A player index or a directory index outside its table reads nothing.
    g.w.player = -1;
    g.w.record = 5;
    const DebriefInputs none = debrief_inputs(g.w, DebriefNames{});
    CHECK(none.cap == 0);
    CHECK(none.icons == 3);
    CHECK(none.ships.size() == 4);
}
