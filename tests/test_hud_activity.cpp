// The activity text seg3:0x1d0a, the names seg3:0x1542, the lines
// seg3:0x31d0 (src/hud/activity.h). The expected texts are the oracle's
// watch lines (ships-0001 g1/watch1.png, ships-0005 b1/c3, win98-0001) and numbers worked from the
// listings.
#include "doctest.h"

#include <map>
#include <string>
#include <vector>

#include "base/guard.h"
#include "hud/activity.h"
#include "world/effects.h"
#include "world/hazard_blocks.h"
#include "world/pilot.h"
#include "world/relations.h"
#include "world/world.h"

using namespace is;
using namespace is::hud;

namespace {

struct AHost final : ActivityHost {
    // clang-format off
    std::map<int, std::string> s = {
        {21, ""},  // erased below: ENG_LANG.DLL has no string 21
        {152, "Icon ^N"}, {153, "Rock^N"}, {154, "Defender^N"}, {155, "Fuel Tank^N"}, {170, "Virus^N"},
        {169, "Object #"}, {347, "Ambulance^N"}, {362, "Gate Block^N"}, {363, "Hazard Block^N"}, {585, "Exit Gate^N"}, {788, "Officer"},
        {2700, "THE "}, {2701, "THE "}, {2702, "THE "}, {2703, "THE "}, {2706, "THE "}, {2707, "THE "},
        {2720, "A "}, {2721, "AN "}, {2722, "A "}, {2723, "AN "}, {2726, "A "}, {2727, "AN "},
        {2740, "THIS "}, {2741, "THIS "}, {2742, "THIS "}, {2743, "THIS "}, {2760, "FOR"}, {2762, "FOR "},
        {456, "You."}, {457, "Attacking %s"}, {458, "Because I'm In A Duel."}, {459, "As Requested By %D."},
        {460, "To Help %s."}, {462, "Because I'm Mad At %?."}, {463, "Him."}, {470, "Just Wandering."},
        {474, "Approaching %s"}, {475, "There's Nothing Better To Do."}, {478, "Capturing %s"},
        {481, ".I Need All I Can Get."}, {496, "Since You're So Loaded."}, {501, "And Trying To Repair."},
        {503, ".Target Practice."}, {1082, "You Are "}, {1083, "I'm "}, {1116, ".This Could Take A While."},
        {1128, ".Definitely A Waste Of Time."}, {1707, ".I Warned Him Enough Times."},
        {2218, "I'M STICKING CLOSE TO DEFEND %s."}, {2217, " OF "}, {2539, "To Defend"},
        {3039, "I'm Leaving The Wave, As Requested by %s."}, {3040, "I'm Attacking %s %? %s."},
        {3041, "I'm Orbiting %s While Shooting At %s."}};
    // clang-format on
    std::uint32_t clock = 0;
    std::vector<int> thinks;
    std::vector<std::string> todos;
    AHost() { s.erase(21); }
    bool load(int id, std::string& buf, int cap) override {
        auto it = s.find(id);
        if (it == s.end()) return false;
        buf = it->second;
        if (cap > 0 && static_cast<int>(buf.size()) > cap - 1) buf.resize(static_cast<std::size_t>(cap - 1));
        return true;
    }
    std::uint32_t now() const override { return clock; }
    void think(int i) override { thinks.push_back(i); }
    void todo(const std::string& w, const char* a) override { todos.push_back(w + " " + a); }
};

// A wave with the player (0), two computer ships (1, 2), rocks, icons and a fuel tank.
struct Wave {
    world::World w;
    AHost h;
    ActivityState st;
    Wave() {
        w.roles.ships = 14;
        w.player = 0;
        w.last_ship = 2;
        w.player_game = 1;
        for (int p : {0, 3, 4, 7, 14}) {
            w.pools.resize(p, 4);
            w.pools.set_in_use(p, 4);
        }
        w.design_names[0] = "Sky Talon";
        w.design_names[1] = "Golden Viper";
        w.design_names[2] = "Nemesis";
        for (int i = 0; i < 3; ++i) {
            w.ship(i).design_index = static_cast<std::int16_t>(i);
            w.ship(i).roster_index = -1;
        }
        w.icons[1].name = "BRAVO.EXE";
        w.icons[2].name = "CHARLIE.EXE";
        w.pools.rec(0, 1).capturable = 1;
        w.pools.rec(0, 2).capturable = 1;
        w.pools.rec(7, 0).state = 1;
    }
    world::Pilot p(int i) { return world::Pilot(w.ship(i)); }
    void goal(int i, int pool, int rec, int act) {
        p(i).goal_pool(static_cast<std::int16_t>(pool));
        p(i).goal_rec(static_cast<std::int16_t>(rec));
        p(i).goal_act(static_cast<std::int16_t>(act));
    }
    void text(int s, int a = 0) { activity_text(w, h, st, a, s, 3); }
};

}  // namespace

TEST_CASE("seg3:0x1542 names and articles") {
    Wave v;
    // A ship: the design name, mode 5 becomes 1 ("THE "), g = 2 without design bit 0x20.
    CHECK(object_name(v.w, v.h, 1, 14, 2, 5) == "THE NEMESIS");
    CHECK(object_name(v.w, v.h, 0, 14, 1, 3) == "THIS Golden Viper");
    CHECK(object_name(v.w, v.h, 0, 14, 1, 0) == "Golden Viper");
    CHECK(object_name(v.w, v.h, 0, 14, 1, 6) == "FOR Golden Viper");  // 2760 + 0 + 2
    // An icon: "Icon " + the index, and with caps the file name in parentheses; mode 5 no article.
    CHECK(object_name(v.w, v.h, 1, 0, 2, 5) == "ICON 2 (CHARLIE.EXE)");
    CHECK(object_name(v.w, v.h, 0, 0, 1, 0) == "Icon 1");
    CHECK(object_name(v.w, v.h, 1, 0, 1, 2) == "ICON 1 (BRAVO.EXE)");  // mode 2 becomes 5
    // A rock: modes 1 and 5 become 2 ("A "); mode 0 none; the code cut.
    CHECK(object_name(v.w, v.h, 1, 3, 0, 5) == "A ROCK");
    CHECK(object_name(v.w, v.h, 1, 3, 0, 0) == "ROCK");
    // Pool 4 with DGROUP:0x9214 = 0: "Fuel Tank", mode 5 kept.
    CHECK(object_name(v.w, v.h, 1, 4, 0, 5) == "FUEL TANK");
    // The exit gate (pool 12, an even record): mode 5 becomes 1.
    CHECK(object_name(v.w, v.h, 1, 12, 0, 5) == "THE EXIT GATE");
    CHECK(object_name(v.w, v.h, 0, 7, 0, 0) == "Ambulance");
    CHECK(object_name(v.w, v.h, 0, 2, 3, 1) == "A Defender");
    CHECK(object_name(v.w, v.h, 0, 13, 0, 0) == "Object #13");
}

TEST_CASE("seg3:0x1542 a pool-8 record's name goes by its kind, a gate post's too [BYTES seg3:0x186c-0x189c]") {
    Wave v;
    v.w.pools.resize(world::kPoolGatePosts, 4);
    world::hazard_entry(v.w, 1).kind() = world::kHazardKindGatePost;
    world::hazard_entry(v.w, 2).kind() = world::kHazardKindBlock;
    CHECK(object_name(v.w, v.h, 0, world::kPoolGatePosts, 1, 0) == "Gate Block");
    CHECK(object_name(v.w, v.h, 0, world::kPoolGatePosts, 2, 0) == "Hazard Block");
}

TEST_CASE("seg17:0x8e60 an Enforcer's name") {
    Wave v;
    world::set_ship_sb(v.w.ship(2), world::pw::kClass, 1);
    // (2·2 + 3)·(1 + 2) = 21, ·8 = 168, ·9 = 1512, ·2 = 3024, / 4 = 756, + 956 = 1712.
    CHECK(ship_pilot_name(v.w, v.h, 2) == "Officer 1712");
}

TEST_CASE("seg3:0x31d0 the dot and the watch lines") {
    ActivityState st;
    store_lines(st, 3, "I'm Attacking Rock", ".Target Practice.");
    CHECK(st.watch_line1 == "I'M ATTACKING ROCK.");
    CHECK(st.watch_line2 == "TARGET PRACTICE.");
    store_lines(st, 3, "I'm Approaching Fuel Tank", "");
    CHECK(st.watch_line1 == "I'M APPROACHING FUEL TANK.");
    store_lines(st, 1, "I'm Here!", "Now");
    CHECK(st.command_line == "I'm Here! Now");
}

TEST_CASE("seg3:0x1d0a the oracle's watch lines") {
    Wave v;
    // ships-0001: "I'M APPROACHING ROCK / THERE'S NOTHING BETTER TO DO."
    v.goal(1, 3, 2, 3);
    v.text(1);
    CHECK(v.st.watch_line1 == "I'M APPROACHING ROCK");
    CHECK(v.st.watch_line2 == "THERE'S NOTHING BETTER TO DO.");
    // ships-0005: "I'M ATTACKING ROCK." / "TARGET PRACTICE."
    v.goal(2, 3, 1, 1);
    v.text(2);
    CHECK(v.st.watch_line1 == "I'M ATTACKING ROCK.");
    CHECK(v.st.watch_line2 == "TARGET PRACTICE.");
    // ships-0005 c3: "I'M APPROACHING FUEL TANK" and "I'M APPROACHING ICON 2 (CHARLIE.EXE)"
    v.goal(2, 4, 0, 3);
    v.text(2);
    CHECK(v.st.watch_line1 == "I'M APPROACHING FUEL TANK");
    v.goal(2, 0, 2, 3);
    v.text(2);
    CHECK(v.st.watch_line1 == "I'M APPROACHING ICON 2 (CHARLIE.EXE)");
    // ships-0005 c3: "CAPTURING ICON 2 (CHARLIE.EXE). / I NEED ALL I CAN GET."
    v.goal(2, 0, 2, 2);
    v.text(2);
    CHECK(v.st.watch_line1 == "I'M CAPTURING ICON 2 (CHARLIE.EXE).");
    CHECK(v.st.watch_line2 == "I NEED ALL I CAN GET.");
    // ships-0005 b1: "I'M ATTACKING ICON 1 (BRAVO.EXE) AS REQUESTED BY SKY TALON."; the %D code is
    // a stack offset, so no article.
    v.goal(1, 0, 1, 1);
    v.p(1).order(2);
    v.p(1).order_by(0);
    v.text(1);
    CHECK(v.st.watch_line1 == "I'M ATTACKING ICON 1 (BRAVO.EXE)");
    CHECK(v.st.watch_line2 == "AS REQUESTED BY SKY TALON.");
    // ships-0005 b1: "I'M ATTACKING YOU." / "SINCE YOU'RE SO LOADED." (reaction 0x0d at the viewer)
    v.p(1).order(0);
    v.goal(1, 14, 0, 1);
    world::set_ship_b(v.w.ship(1), world::pw::kReaction, 0x0d);
    v.text(1);
    CHECK(v.st.watch_line1 == "I'M ATTACKING YOU.");
    CHECK(v.st.watch_line2 == "SINCE YOU'RE SO LOADED.");
    // win98-0001: "I'M ATTACKING THE NEMESIS. I WARNED HIM ENOUGH TIMES." (its own order, 0x14)
    world::set_ship_b(v.w.ship(1), world::pw::kReaction, 0x14);
    v.goal(1, 14, 2, 1);
    v.p(1).order(3);
    v.p(1).order_by(1);
    v.text(1);
    CHECK(v.st.watch_line1 == "I'M ATTACKING THE NEMESIS.");
    CHECK(v.st.watch_line2 == "I WARNED HIM ENOUGH TIMES.");
    // ships-0001 w-19: "I'M ATTACKING A HAZARD BLOCK. / THIS COULD TAKE A WHILE." (pool 8 kind 1)
    v.p(1).order(0);
    world::set_ship_b(v.w.ship(1), world::pw::kReaction, 0);
    v.w.pool8[3].at(world::HazardEntryLayout::kKind) = 1;
    v.goal(1, 8, 3, 1);
    v.text(1);
    CHECK(v.st.watch_line1 == "I'M ATTACKING A HAZARD BLOCK.");
    CHECK(v.st.watch_line2 == "THIS COULD TAKE A WHILE.");
    // The player watching itself in a player game: "You Are " and no line 2.
    v.goal(0, 3, 0, 3);
    v.text(0, 100);
    CHECK(v.st.watch_line1 == "YOU ARE APPROACHING ROCK.");
    CHECK(v.st.watch_line2.empty());
}

TEST_CASE("seg3:0x1d0a LoadString(21): the 501 text stays") {
    Wave v;
    v.goal(1, 3, 0, 3);
    v.p(1).order(7);
    v.p(1).goal_app(0);
    v.w.ship(1).engine_health = 40;  // Engine < 50
    v.text(1);
    CHECK(v.st.watch_line1 == "I'M JUST WANDERING.");
    CHECK(v.st.watch_line2 == "AND TRYING TO REPAIR.");
}

TEST_CASE("seg3:0x1d0a the demo's give-up") {
    Wave v;
    v.w.player_game = 0;
    v.goal(1, 14, 2, 1);
    v.p(1).goal_since(1000);
    world::set_ship_w(v.w.ship(1), world::pw::kAttitude0 + 4, -41);
    v.h.clock = 1000 + 19001;  // +0xa4 + 19000 < now
    v.text(1);
    CHECK(v.st.watch_line2 == "DEFINITELY A WASTE OF TIME.");
    CHECK(v.st.watch_line1 == "I'M ATTACKING THE NEMESIS.");
    CHECK(v.p(1).order() == -1);
    CHECK(v.p(1).replan_at() == 0);
    CHECK(world::ship_w(v.w.ship(1), world::pw::kAttitude0 + 4) == -20);  // cwd; idiv 2
    CHECK(world::ship_b(v.w.ship(1), world::pw::kGrudge0 + 2) == 0xff);
    REQUIRE(v.h.thinks.size() == 1);
    CHECK(v.h.thinks[0] == 1);
    // Between 14000 and 19000 ms: 1127 and nothing changes.
    v.h.thinks.clear();
    v.p(1).order(0);
    v.h.clock = 1000 + 15000;
    v.h.s[1127] = "But Its Starting To Seem Futile.";
    v.text(1);
    CHECK(v.st.watch_line2 == "BUT ITS STARTING TO SEEM FUTILE.");
    CHECK(v.h.thinks.empty());
}

TEST_CASE("seg3:0x304c a defender's text") {
    Wave v;
    ActivityState st;
    DefenderWords d;
    d.owner_pool = 14;
    d.owner_rec = 2;
    d.target_pool = 14;
    d.target_rec = 0;
    d.state = 10;
    defender_text(v.w, v.h, st, 0, d, 3);
    CHECK(st.defender_message == "I'm Orbiting You. While Shooting At THE Nemesis.");
    d.state = 0;
    defender_text(v.w, v.h, st, 0, d, 3);
    CHECK(st.defender_message == "I'M STICKING CLOSE TO DEFEND THE Nemesis.");
    CHECK(st.watch_line1 == "I'M STICKING CLOSE TO ");  // seg3:0x3498 keeps the space in line 1
    CHECK(st.watch_line2 == "DEFEND THE NEMESIS.");
}

namespace {

// Ship 1 fights the player on its own account and the player watches: order 4 by ship 1 itself on
// (14, 0). The strings 1710 ... 1747 are their numbers here.
struct Duel : Wave {
    Duel() {
        for (int id = 1710; id <= 1747; ++id) h.s[id] = "." + std::to_string(id);
        goal(1, 14, 0, 1);
        order_against_player(1);
        p(1).order_by(1);
        w.ship(0).alive = w.ship(1).alive = w.ship(2).alive = 1;
        w.ship(0).engine_health = 80;
        w.ship(1).engine_health = 90;
        world::contact_words(w).hits_dealt = 3;
        w.wave = 2;
    }
    void order_against_player(int i) {
        p(i).order(4);
        p(i).order_pool(14);
        p(i).order_rec(0);
    }
    void damage(std::uint32_t dealt, std::uint32_t taken) {
        world::contact_words(w).damage_dealt = dealt;
        world::contact_words(w).damage_taken = taken;
    }
    void fight(int v) { world::set_ship_sb(w.ship(1), world::pw::kFight0, static_cast<std::int8_t>(v)); }
    void enemies(int v) { world::set_ship_sb(w.ship(1), world::pw::kClass, static_cast<std::int8_t>(v)); }
    void allies(int v) { world::set_ship_sb(w.ship(1), world::pw::kAllies, static_cast<std::int8_t>(v)); }
    int line() {
        text(1);
        return std::stoi(st.watch_line2);
    }
};

}  // namespace

TEST_CASE("The duel commentary, both alive: every line, worked from the listing [BYTES seg3:0x2488-0x269b]") {
    struct Row {
        int engine = 0, mean = 0;          // the player's engine; ship 1's, the mean of the opponents
        std::uint32_t dealt = 0, taken = 0;  // DGROUP:0x8e00, DGROUP:0x8e04
        int fight = 0;
        std::uint32_t frames = 0;
        int fierce = 0, calm = 0;  // the line with byte +0x5e = 1, and with 2
    };
    const std::vector<Row> rows = {
        // 3·80/4 = 60 < 90: the opponents stand better
        {80, 90, 50, 100, 3, 0, 1710, 1711},
        {80, 90, 50, 80, 3, 0, 1713, 1714},      // 80 is not above 80
        {80, 90, 50, 100, 2, 0, 1713, 1714},
        {80, 90, 121, 122, -3, 901, 1712, 1712},
        {80, 90, 121, 122, -3, 900, 1713, 1714},
        {80, 90, 120, 122, -3, 901, 1713, 1714},
        {80, 90, 121, 122, -2, 901, 1713, 1714},
        {80, 90, 100, 61, 2, 0, 1715, 1716},     // 300/5 = 60 < 61
        {80, 90, 100, 61, -3, 0, 1717, 1717},
        {80, 90, 100, 61, 1, 0, 1719, 1718},
        {80, 90, 100, 60, 3, 0, 1720, 1720},     // 80 < 90
        {100, 90, 100, 60, 3, 0, 1715, 1716},
        {100, 90, 100, 60, 2, 0, 1721, 1721},
        {80, 90, 20000, 100, 0, 0, 1719, 1718},  // 3·20000 wraps to -5536
        {80, 90, 0x10032, 0x20064, 3, 0, 1710, 1711},  // the low words 50 and 100
        // 3·100/4 = 75, not below 75
        {100, 75, 100, 76, 2, 0, 1722, 1716},    // 300/4 = 75 < 76 and 50 < 75
        {100, 75, 100, 76, -3, 0, 1717, 1717},
        {100, 75, 100, 76, 0, 0, 1723, 1724},
        {100, 75, 100, 75, 2, 0, 1730, 1731},
        {100, 50, 100, 76, -3, 0, 1732, 1732},   // 50 is not below 50
        {100, 75, 100, 32, 0, 0, 1725, 1728},    // 100/3 = 33 > 32
        {100, 34, 100, 32, -3, 0, 1725, 1727},
        {100, 35, 100, 32, -3, 0, 1725, 1728},
        {100, 34, 100, 32, -2, 0, 1725, 1728},
        {100, 29, 100, 33, -3, 0, 1729, 1727},
        {100, 30, 100, 33, -3, 0, 1732, 1732},
        {100, 29, 100, 33, -2, 0, 1732, 1732},
    };
    for (const Row& r : rows) {
        Duel d;
        d.w.ship(0).engine_health = static_cast<std::int16_t>(r.engine);
        d.w.ship(1).engine_health = static_cast<std::int16_t>(r.mean);
        d.damage(r.dealt, r.taken);
        d.fight(r.fight);
        d.w.frames = r.frames;
        CAPTURE(r.engine);
        CAPTURE(r.mean);
        CAPTURE(r.dealt);
        CAPTURE(r.taken);
        CAPTURE(r.fight);
        CAPTURE(r.frames);
        d.enemies(1);
        CHECK(d.line() == r.fierce);
        d.enemies(2);
        CHECK(d.line() == r.calm);
    }
}

TEST_CASE("The duel commentary: the first hits, a partner's death, the speaker's own [BYTES seg3:0x22d7-0x23d0]") {
    Duel d;
    world::contact_words(d.w).hits_dealt = 2;
    world::contact_words(d.w).hits_taken = 2;
    CHECK(d.line() == 1735);
    CHECK(d.st.watch_line1 == "I'M ATTACKING YOU..");  // the '.' of line 2 goes to line 1
    world::contact_words(d.w).hits_taken = 3;
    CHECK(d.line() == 1720);  // no damage either way: 80 < 90
    // Ship 2 fights the player too and is dead: (90 + 90 + 40 -> -100) / 3 = -33.
    d.order_against_player(2);
    d.w.ship(2).engine_health = 40;
    d.w.ship(2).alive = 0;
    d.allies(1);
    CHECK(d.line() == 1736);
    d.allies(2);
    CHECK(d.line() == 1738);
    // A dead one before the speaker is outweighed: (-100 + 90 + 90) / 3 = 26, and 60 >= 26.
    d.goal(2, 14, 0, 1);
    d.p(2).order_by(2);
    d.w.ship(2).alive = 1;
    d.w.ship(2).engine_health = 90;
    d.w.ship(1).alive = 0;
    d.text(2);
    CHECK(d.st.watch_line2 == "1732");
    // The speaker itself dead: no -100, and its last word.
    d.p(2).order_pool(0);
    CHECK(d.line() == 1737);
    // Out of play, or against another ship: not counted.
    d.w.ship(1).alive = 1;
    d.order_against_player(2);
    d.w.ship(2).alive = 0;
    d.w.pools.rec(14, 2).state = 1;
    CHECK(d.line() == 1720);
}

TEST_CASE("The duel commentary over a dead player [BYTES seg3:0x23e1-0x2485]") {
    Duel d;
    d.w.ship(0).alive = 0;
    d.enemies(2);
    d.allies(2);
    d.w.ship(1).engine_health = 65;
    world::PodRecord& pack = world::effect_state(d.w).pods[0];
    pack.rec = 0;
    pack.resources = 0;
    CHECK(d.line() == 1745);  // the player's own pack is empty
    pack.resources = 1;
    CHECK(d.line() == 1742);  // an even wave
    d.w.wave = 3;
    CHECK(d.line() == 1739);
    d.w.duel_challenger = 4;  // byte DGROUP:0x93b6 != 0xff
    CHECK(d.line() == 1741);
    d.allies(1);
    CHECK(d.line() == 1740);
    d.enemies(0);
    CHECK(d.line() == 1747);
    d.w.ship(1).engine_health = 66;
    CHECK(d.line() == 1746);
    d.w.design_ratings[1].team = 3;
    CHECK(d.line() == 1743);
    d.enemies(3);
    CHECK(d.line() == 1744);
}

TEST_CASE("The duel commentary of a player that watches itself: ship 100 reads as dead (ADR 0016 site)") {
    Duel d;
    d.w.player_game = 0;  // a virus has the ship, or the demo: its own orders count
    d.goal(0, 14, 1, 1);
    d.p(0).order(4);
    d.p(0).order_pool(14);
    d.p(0).order_rec(0);
    d.p(0).order_by(0);
    d.w.pools.rec(14, 1).state = 0;
    std::vector<std::string> lines;
    const base::GuardTodo before = base::guard_sink();
    base::set_guard_todo([&lines](const std::string&, const char* address) { lines.push_back(address); });
    d.text(0, 100);
    base::set_guard_todo(before);
    // The byte +0x5e of ship 0 is 0: "Another Beautiful Kill! Yes!".
    d.w.ship(0).engine_health = 60;
    d.text(0, 100);
    CHECK(d.st.watch_line2 == "1747");
    CHECK(lines == std::vector<std::string>{"seg3:0x23d3"});
}

TEST_CASE("The duel commentary is only the watch window's, and only of an order against the player [BYTES seg3:0x22bc-0x22d4]") {
    Duel d;
    d.h.s[458] = "Because I'm In A Duel.";
    activity_text(d.w, d.h, d.st, 0, 1, 1);
    CHECK(d.st.command_line == "I'm Attacking You. Because I'm In A Duel.");
    d.p(1).order_rec(2);
    d.text(1);
    CHECK(d.st.watch_line2 == "BECAUSE I'M IN A DUEL.");
    // Asked by another ship: the asker's name.
    d.p(1).order_rec(0);
    d.p(1).order_by(2);
    d.text(1);
    CHECK(d.st.watch_line2 == "AS REQUESTED BY NEMESIS.");
}

TEST_CASE("seg3:0x31d0 keeps the command line within its 80 bytes [DESIGN ADR 0016 decision 2]") {
    ActivityState st;
    store_lines(st, 1, std::string(60, 'a') + "!", std::string(39, 'b'));
    CHECK(st.command_line == std::string(60, 'a') + "! " + std::string(17, 'b'));
}
