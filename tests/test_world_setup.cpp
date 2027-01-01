// The wave set-up (src/world/setup.h; docs/re/world.md "Wave set-up"): the difficulty inputs,
// the power-on words, the generator's bounds, the icon fill through nav::Walker and IconReader
// (ADR 0012 decision 5) with its logged calls, the placement's invariants and the wave start.
// Everything runs on nav::MemFs with a fake icon reader, so the suite is portable.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "doctest.h"
#include "nav/dir_offsets.h"
#include "nav/fs.h"
#include "shell/rng.h"
#include "world/ambulance.h"
#include "world/hazard_blocks.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/setup.h"

using namespace is::world;
namespace nav = is::nav;

namespace {

// ExtractIcon stand-in: a file's icon count, and cells whose pixel (1, 1) is white (a blank
// cell, all pixel (0, 0)'s colour, becomes a placeholder: seg9:0x8da).
class FakeIcons : public IconReader {
public:
    std::map<std::string, int> counts;
    std::vector<std::string> asked;
    int count(const std::string& path) override {
        asked.push_back(path);
        auto it = counts.find(path);
        return it == counts.end() ? 0 : it->second;
    }
    std::optional<is::fmt::IconCell> cell(const std::string& path, int index) override {
        auto it = counts.find(path);
        if (it == counts.end() || index >= it->second) return std::nullopt;
        is::fmt::IconCell c;
        c.bgra[static_cast<std::size_t>(1 * is::fmt::kIconCell + 1)] = 0xffffffffu;
        return c;
    }
};

struct Rig {
    nav::MemFs fs;
    nav::Walker walker{fs};
    FakeIcons icons;
    is::shell::Rng rng;
    std::vector<nav::FsCall> calls;
    std::vector<std::string> log;
    World w;
    SetupHost host{rng, walker, icons};

    Rig() {
        fs.add_drive('D');
        fs.add_dir("D:\\GAMES");
        fs.add_file("D:\\GAMES\\ALPHA.EXE");
        fs.add_file("D:\\GAMES\\BETA.EXE");
        fs.add_file("D:\\GAMES\\GAMMA.DLL");
        fs.add_file("D:\\GAMES\\README.TXT");
        icons.counts["D:\\GAMES\\ALPHA.EXE"] = 2;
        icons.counts["D:\\GAMES\\GAMMA.DLL"] = 1;
        walker.record(&calls);
        host.now = [] { return 1000u; };
        host.log = [this](const std::string& s) { log.push_back(s); };
        power_on(w);
        rng.srand(1234);
        w.W = 640;
        w.H = 400;
        w.size = 1;
        w.shift = 3;
        w.detail = 3;
        w.complex = 0;
        w.handover.directory = "D:\\GAMES\\";
        w.added = 1;
        w.record = 0;
        w.dir();
    }
};

}  // namespace

TEST_CASE("world setup: power-on words [BYTES DGROUP:0x986 DGROUP:0x990]") {
    World w;
    power_on(w);
    CHECK(w.teaching_waves == std::array<std::int16_t, 6>{1, 1, 1, 1, 1, 2});
    CHECK(w.warrant == 0);
    CHECK(w.violence == 0);
    CHECK(w.budget_spent == 0);
}

TEST_CASE("world setup: budget from Complex [BYTES seg6:0x1204-0x1284]") {
    World w;
    w.wave = 20;
    for (int c = 0; c < 5; ++c) {
        w.complex = static_cast<std::int16_t>(c);
        read_budget(w);
        static const int kBudget[5] = {130, 220, 310, 420, 2000};
        static const int kW9000[5] = {0, 0, 1, 2, 2};
        CHECK(w.budget == kBudget[c]);
        CHECK(w.complex_class == kW9000[c]);
    }
    // The easy first waves: wave 0 halves the budget, wave 10 keeps it.
    w.complex = 0;
    w.wave = 0;
    read_budget(w);
    CHECK(w.budget == 65);
    w.wave = 4;
    read_budget(w);
    CHECK(w.budget == 65 + 26);
    w.wave = 10;
    read_budget(w);
    CHECK(w.budget == 130);
    // An unknown Complex leaves both words.
    w.complex = 7;
    w.wave = 10;
    w.budget = 99;
    read_budget(w);
    CHECK(w.budget == 99);
}

TEST_CASE("world setup: score level [BYTES seg9:0x484c]") {
    World w;
    w.rating = 0;
    level_from_score(w);
    CHECK(w.score_level == 0);
    w.rating = 26000;
    level_from_score(w);
    CHECK(w.score_level == 0);
    w.rating = 26001;
    level_from_score(w);
    CHECK(w.score_level == 1);
    w.rating = 700001;
    level_from_score(w);
    CHECK(w.score_level == 12);
}

TEST_CASE("world setup: new game resets [BYTES seg9:0xc06 seg9:0xc56]") {
    World w;
    power_on(w);
    w.restored = 0;
    w.score = 5;
    w.rating = 6;
    w.wa1cd = 3;
    w.wave = 7;
    new_game(w);
    CHECK(w.score == 0);
    CHECK(w.wave == 0);
    CHECK(w.warrant == -1);
    CHECK(w.violence == 100);
    CHECK(w.budget_spent == 0);
    // world.md "New-game reset" [BYTES seg9:0xc52 seg9:0xc7f seg9:0xc97
    // seg9:0xcb0 seg9:0xcc8]: the rating and DGROUP:0xa1cd cleared, DGROUP:0xa1cf and the bytes
    // DGROUP:0xa193 ... 0xa196 = 1, all 8 x 3 words of DGROUP:0x4eec = -1.
    CHECK(w.rating == 0);
    CHECK(w.wa1cd == 0);
    CHECK(w.wa1cf == 1);
    for (std::uint8_t b : w.ba193) CHECK(b == 1);
    for (std::int16_t v : w.killers) CHECK(v == -1);
    CHECK(w.teaching_waves[0] == 1);
    CHECK(w.teaching_waves[5] == 2);
    // A restored game keeps the score and the wave.
    World r;
    power_on(r);
    r.restored = 1;
    r.score = 5;
    r.wave = 7;
    new_game(r);
    CHECK(r.score == 5);
    CHECK(r.wave == 7);
}

TEST_CASE("world setup: seg9:0x2828, the type-7 test and DGROUP:0x9346") {
    // world.md "seg9:0x2828": DGROUP:0x964a = 9 ... 15 with DGROUP:0x9332 >= 2
    // draws one rand() % 100 for 80 %, but a ship of design type 7 makes it certain (no draw)
    // [BYTES seg9:0x2862 seg9:0x2aa6 seg9:0x2aad seg9:0x2abc]; wave 0 clears DGROUP:0x932c again.
    Rig r;
    r.w.wave = 0;
    r.w.crimes_session = 10;
    r.w.violence = 100;  // below 180: DGROUP:0x9332 = 2
    r.w.last_ship = 1;
    std::uint32_t before = r.rng.state();
    wave0_followups(r.w, r.host);
    CHECK(r.w.violence_class == 2);
    CHECK(r.w.patrol_wanted == 0);
    CHECK(r.rng.state() != before);  // the 80 % draw
    r.w.ship(1).design_index = 3;
    r.host.design_type = [](int d) { return static_cast<std::int16_t>(d == 3 ? 7 : 0); };
    before = r.rng.state();
    wave0_followups(r.w, r.host);
    CHECK(r.rng.state() == before);  // certain: no draw
    // world.md "DGROUP:0x9346" (C017): a ship with byte +0xec != 0, type 7, byte +0x5e = 0,
    // +0x54 = 14 and +0x56 = the player gives DGROUP:0x9346 = the player's +0xd6
    // [BYTES seg9:0x29d6 seg9:0x29ea seg9:0x29f1 seg9:0x29fb seg9:0x2a05 seg9:0x2a09].
    r.w.warrant = -1;
    ShipRecord& s = r.w.ship(1);
    s.alive = 1;
    s.enemies = 0;
    s.weapon_class = 0;
    s.order_pool = 14;
    s.order_rec = static_cast<std::int16_t>(r.w.player);
    std::int16_t d6 = 4321;
    std::memcpy(reinterpret_cast<unsigned char*>(&r.w.ship(r.w.player)) + 0xd6, &d6, 2);
    wave0_followups(r.w, r.host);
    CHECK(r.w.warrant == 4321);
    // +0x54 != 14 leaves it.
    r.w.warrant = -1;
    s.order_pool = 13;
    wave0_followups(r.w, r.host);
    CHECK(r.w.warrant == -1);
}

TEST_CASE("world setup: centre exclusion [BYTES seg10:0x998 seg10:0x99d]") {
    World w;
    w.W = 640;
    w.H = 400;
    w.shift = 3;
    const Rect16 r = centre_exclusion(w);
    CHECK(r.l == static_cast<std::int16_t>((1600 - 320) << 3));
    CHECK(r.r == static_cast<std::int16_t>((1600 + 320) << 3));
    CHECK(r.t == static_cast<std::int16_t>((1600 - 200) << 3));
    CHECK(r.b == static_cast<std::int16_t>((1600 + 200) << 3));
}

TEST_CASE("world setup: blank cell [BYTES seg9:0x8da]") {
    StripCell c;
    CHECK(blank_cell(c));
    c.kind = StripCell::Kind::kIcon;
    CHECK(blank_cell(c));  // all black still matches pixel (0, 0)
    c.cell.bgra[33] = 0xffffffffu;
    CHECK_FALSE(blank_cell(c));
}

TEST_CASE("world setup: the generator stays within the pools' bounds for 200 seeds") {
    for (int seed = 0; seed < 200; ++seed) {
        Rig r;
        r.rng.srand(static_cast<std::uint16_t>(seed));
        r.w.wave = static_cast<std::int16_t>(seed % 40);
        r.w.rating = static_cast<std::uint32_t>(seed) * 5000u;
        state1_load(r.w, r.host);
        for (int p = 0; p <= kPoolShips; ++p) {
            CHECK(r.w.pools.in_use(p) >= 0);
            CHECK(r.w.pools.in_use(p) <= r.w.pools.allocated(p));
        }
        CHECK(r.w.pools.allocated(kPoolIcons) == kIconRecords);
    }
}

TEST_CASE("world setup: the load is deterministic in the seed") {
    Rig a, b;
    a.w.wave = b.w.wave = 3;
    a.rng.srand(77);
    b.rng.srand(77);
    state1_load(a.w, a.host);
    state1_load(b.w, b.host);
    CHECK(a.w.kind == b.w.kind);
    CHECK(describe_counts(a.w) == describe_counts(b.w));
    CHECK(a.rng.state() == b.rng.state());
}

TEST_CASE("world setup: icon fill through the walker and the reader [BYTES seg9:0x0 seg9:0x156]") {
    Rig r;
    r.w.wave = 1;
    state1_load(r.w, r.host);
    r.calls.clear();
    r.icons.asked.clear();
    fill_icons(r.w, r.host);
    // *.exe then *.dll with attribute 1 (read-only), from DGROUP:0x38c8 [BYTES seg9:0x2a].
    REQUIRE(r.calls.size() >= 2);
    CHECK(r.calls[0].op == nav::FsCall::Op::kFindFirst);
    CHECK(r.calls[0].path == "D:\\GAMES\\*.exe");
    CHECK(r.calls[0].arg == static_cast<int>(nav::kAttrReadOnly));
    CHECK(r.calls[0].routine == "seg9:0x0");
    bool dll = false;
    for (const nav::FsCall& c : r.calls)
        if (c.op == nav::FsCall::Op::kFindFirst && c.path == "D:\\GAMES\\*.dll") dll = true;
    CHECK(dll);
    // ExtractIcon(path, -1) once per listed program, through the walker's log.
    CHECK(r.icons.asked == std::vector<std::string>{"D:\\GAMES\\ALPHA.EXE", "D:\\GAMES\\BETA.EXE",
                                                    "D:\\GAMES\\GAMMA.DLL"});
    int extract_count = 0;
    for (const nav::FsCall& c : r.calls)
        if (c.op == nav::FsCall::Op::kExtractIcon && c.arg == -1) ++extract_count;
    CHECK(extract_count == 3);
    // 2 + 0 (a placeholder) + 1 icons = 4 candidates, all within the limit of 8.
    CHECK(r.w.icon_tries == 4);
    CHECK(r.w.icons_a == 4);
    CHECK(r.w.icons_c == 4);
    CHECK(r.w.icons[0].name == "ALPHA.EXE");
    CHECK(r.w.icons[2].name == "BETA.EXE");
    CHECK(r.w.icons[3].name == "GAMMA.DLL");
    CHECK(r.w.strip[0].kind == StripCell::Kind::kIcon);
    CHECK(r.w.strip[1].kind == StripCell::Kind::kIcon);
    CHECK(r.w.strip[2].kind == StripCell::Kind::kPlaceholder);
    CHECK(r.w.strip[3].kind == StripCell::Kind::kIcon);
    // The README is never asked about: the masks filter it.
    for (const std::string& s : r.icons.asked) CHECK(s.find("README") == std::string::npos);
}

TEST_CASE("world setup: the icon limit of 10 candidates [BYTES seg9:0x0]") {
    Rig r;
    for (int i = 0; i < 6; ++i) {
        const std::string name = "D:\\GAMES\\P" + std::to_string(i) + ".EXE";
        r.fs.add_file(name);
        r.icons.counts[name] = 3;
    }
    r.w.wave = 1;
    state1_load(r.w, r.host);
    fill_icons(r.w, r.host);
    CHECK(r.w.icon_tries <= 10);
    CHECK(r.w.icons_a <= 8);
    CHECK(r.w.pools.in_use(kPoolIcons) <= kIconRecords);
}

// seg9:0x6624 clears the dword DGROUP:0x6da8 at every placement (`sub eax, eax; mov [0x6da8],
// eax`), so a re-entry watch the tick set before the wave ended does not reach the next wave
// [BYTES seg9:0x694a-0x694d].
TEST_CASE("world setup: the placement clears the re-entry deadline DGROUP:0x6da8") {
    Rig r;
    r.w.wave = 1;
    state1_load(r.w, r.host);
    new_game(r.w);
    ambulance_state(r.w).reentry_due = 1;
    enter_briefing(r.w, r.host);
    REQUIRE(r.w.placed == 1);
    CHECK(ambulance_state(r.w).reentry_due == 0);
}

// In a wave the word is read by the wing that tears off, by the ambulance's repairs and by the roster's build for a
// call-in: they find 0 in the first wave of a restored game too.
TEST_CASE("world setup: the restored game's word ends with the placement [BYTES seg9:0x6951-0x695e seg9:0x698d-0x698f]") {
    struct Row {
        std::int16_t wave = 0, restored = 0;  // the waves behind the player; the entry counts the new one
        PictureDue due = PictureDue::kNone;
    };
    for (const Row& row : {Row{0, 0, PictureDue::kFirstWave}, Row{0, 1, PictureDue::kRestored},
                           Row{5, 1, PictureDue::kRestored}, Row{5, 0, PictureDue::kNone}}) {
        CAPTURE(row.wave);
        CAPTURE(row.restored);
        Rig r;
        r.w.wave = row.wave;
        state1_load(r.w, r.host);
        new_game(r.w);
        r.w.wave = row.wave;
        r.w.restored = row.restored;
        enter_briefing(r.w, r.host);
        REQUIRE(r.w.placed == 1);
        CHECK(r.w.restored == 0);
        CHECK(r.w.picture_due == row.due);
    }
}

TEST_CASE("world setup: the briefing entry places once and the wave start follows") {
    Rig r;
    r.w.wave = 1;
    state1_load(r.w, r.host);
    new_game(r.w);
    r.w.wave = 1;
    enter_briefing(r.w, r.host);
    CHECK(r.w.placed == 1);
    CHECK(r.w.strip_slots == r.w.pools.in_use(kPoolIcons));
    CHECK(r.w.strip_slots >= 1);
    // The placers keep every record inside the world [BYTES seg10:0x864 seg10:0xa26 seg9:0xdf6].
    const int cells = static_cast<int>(kWorldCells) << r.w.shift;
    for (int p : {kPoolIcons, kPoolRocks}) {
        for (int i = 0; i < r.w.pools.in_use(p); ++i) {
            const ObjectRecord& o = r.w.pools.rec(p, i);
            CHECK(o.x >= 0);
            CHECK(o.y >= 0);
            CHECK(o.x < cells);
            CHECK(o.y < cells);
        }
    }
    // The latch DGROUP:0x93b0: place() returns at once while it is set [BYTES seg9:0x6624
    // seg9:0x6633]; the briefing entry clears it first [BYTES seg9:0x5d24]
    // (the old check held trivially).
    REQUIRE(r.w.placed == 1);
    const std::int16_t gx = r.w.pools.rec(kPoolGatePosts, 0).x, gy = r.w.pools.rec(kPoolGatePosts, 0).y;
    const std::uint32_t state = r.rng.state();
    place(r.w, r.host);
    CHECK(r.rng.state() == state);
    CHECK(r.w.pools.rec(kPoolGatePosts, 0).x == gx);
    CHECK(r.w.pools.rec(kPoolGatePosts, 0).y == gy);
    r.w.wave = 0;
    enter_briefing(r.w, r.host);
    CHECK(r.w.placed == 1);
    CHECK(r.rng.state() != state);  // placed again, drawing rand()
    // The wave start: the player's ship (ship_setup_minimal) is in play.
    r.w.command_line = "the wave before";
    start_wave(r.w, r.host);
    CHECK(r.w.command_line.empty());  // [BYTES seg9:0x60ce-0x60d6]
    CHECK(r.w.pools.in_use(kPoolShips) >= 1);
    CHECK(r.w.pools.rec(kPoolShips, r.w.player).state != 0);
}

TEST_CASE("world setup: a wave begins with its first gate at rest, whatever the wave before left there [BYTES seg9:0x14e9 seg9:0x1500] [DESIGN ADR 0019 decision 4]") {
    int several = 0;  // waves with a second gate, whose speed is its own
    for (const std::int16_t left_there : {std::int16_t{-1}, std::int16_t{1}, std::int16_t{0}})
        for (std::uint16_t seed = 1; seed <= 20; ++seed) {
            CAPTURE(left_there);
            CAPTURE(seed);
            Rig r;
            state1_load(r.w, r.host);
            new_game(r.w);
            r.w.wave = 9;
            r.w.gate[0].speed = left_there;
            r.rng.srand(seed);
            enter_briefing(r.w, r.host);
            REQUIRE(r.w.kind != kDuelWave);
            CHECK(r.w.gate[0].speed == 0);
            if (r.w.gates > 1) {
                ++several;
                CHECK(r.w.gate[1].speed == 1);
            }
            start_wave(r.w, r.host);
            CHECK(r.w.gate[0].speed == 0);
        }
    CHECK(several > 0);
}

TEST_CASE("world setup: the chance block needs an edition other than 0 and 3") {
    // world.md "Ships at wave start", "Chance block" [BYTES seg9:0x6126
    // seg9:0x612c]: score level 5, kind 0, six waves since DGROUP:0x93ac, no weapons: chance
    // ((6 - 3) * 2 + 5) * 2 = 22, one rand() % 100 when the edition allows it.
    for (int edition : {-1, 0, 1, 2, 3}) {
        Rig r;
        state1_load(r.w, r.host);
        new_game(r.w);
        enter_briefing(r.w, r.host);
        r.w.edition = static_cast<std::int16_t>(edition);
        r.w.score_level = 5;
        r.w.kind = 0;
        r.w.handover.demons_gate = 0;
        r.w.wave = 6;
        r.w.w93ac = 0;
        r.w.budget_spent = 0;
        r.w.budget = 100;
        r.w.added = 1;  // no resident ships: the block is the only draw
        const std::uint32_t before = r.rng.state();
        start_wave(r.w, r.host);
        INFO("edition " << edition);
        if (edition == 0 || edition == 3) {
            CHECK(r.rng.state() == before);
            CHECK(r.w.wave_event_pending == 0);
        } else {
            CHECK(r.rng.state() != before);
        }
    }
}

TEST_CASE("world setup: seed_wave takes the low word of the tick [BYTES seg11:0xb22 seg11:0xb28]") {
    is::shell::Rng rng;
    seed_wave(rng, 0x12345678u);
    CHECK(rng.state() == 0x5678u);
}

TEST_CASE("world: targetable_hazard, seg3:0x65e's code-3 table test") {
    // world.md "Key messages", "Suit test": kind word DGROUP:0x3d6c + 0x34·rec = 2 and class word
    // DGROUP:0x3d5a + 0x34·rec > 0 [BYTES seg3:0x6a2-0x6b8].
    World w;
    CHECK_FALSE(targetable_hazard(w, 0));
    w.pool8[3].at(HazardEntryLayout::kKind) = 2;
    CHECK_FALSE(targetable_hazard(w, 3));  // class 0
    w.pool8[3].at(HazardEntryLayout::kWeapon) = 1;
    CHECK(targetable_hazard(w, 3));
    w.pool8[3].at(HazardEntryLayout::kKind) = 3;  // a gate post (kind 3)
    CHECK_FALSE(targetable_hazard(w, 3));
    w.pool8[4].at(HazardEntryLayout::kKind) = 2;
    w.pool8[4].at(HazardEntryLayout::kWeapon) = -1;
    CHECK_FALSE(targetable_hazard(w, 4));
    CHECK_FALSE(targetable_hazard(w, -1));
    CHECK_FALSE(targetable_hazard(w, kPool8Max));
}

TEST_CASE("world setup: seg8:0x4d94 swaps the player's and ship 0's entry times") {
    // s4-draw.md 4 [BYTES seg8:0x4da1 seg8:0x4dbe seg8:0x4dce seg9:0x64a7]: in a new directory
    // ship i enters at now + i·500000; after the swap the player (ship 1) enters first.
    Rig r;
    state1_load(r.w, r.host);
    new_game(r.w);
    enter_briefing(r.w, r.host);
    r.w.added = 1;
    r.w.last_ship = 1;
    r.w.player = 1;
    r.w.pools.resize(kPoolShips, 2);
    start_wave(r.w, r.host);
    CHECK(r.w.ships[1].entry_time.get() == 1000u);
    CHECK(r.w.ships[0].entry_time.get() == 501000u);
}

TEST_CASE("world setup: the briefing entry clears the words a wave starts from [BYTES seg9:0x5dba-0x5e53]") {
    Rig r;
    state1_load(r.w, r.host);
    new_game(r.w);
    r.w.gun_aim_frame = 5000;  // DGROUP:0x666c: the last wave's guns aimed at its frame 5000
    r.w.hit_pool.fill(3);
    r.w.hit_rec.fill(7);
    r.w.hit_stamp.fill(12);
    r.w.pod_recipient.fill(2);
    ContactWords& contact = contact_words(r.w);
    contact.hits_dealt = contact.hits_taken = 4;
    contact.damage_dealt = contact.damage_taken = 40;
    enter_briefing(r.w, r.host);
    CHECK(r.w.gun_aim_frame == 0u);
    for (std::size_t k = 0; k < 8; ++k) {
        CHECK(r.w.hit_pool[k] == 0xff);
        CHECK(r.w.hit_rec[k] == 0);
        CHECK(r.w.hit_stamp[k] == 0);
        CHECK(r.w.pod_recipient[k] == -1);
    }
    CHECK(contact.hits_dealt == 0);
    CHECK(contact.hits_taken == 0);
    CHECK(contact.damage_dealt == 0);
    CHECK(contact.damage_taken == 0);
    // The relayout of the entry pins the player's cell to the play area's centre, W 640 and H 400
    // [BYTES seg9:0x5d14 seg2:0xc38].
    CHECK(r.w.pools.rec(kPoolShips, 0).scr_x == 320);
    CHECK(r.w.pools.rec(kPoolShips, 0).scr_y == 200);
}

namespace {

// A placed wave with the ships 0 ... last in play, ship 0 the player's.
void place_wave_of(Rig& r, int last) {
    state1_load(r.w, r.host);
    new_game(r.w);
    enter_briefing(r.w, r.host);
    r.w.last_ship = static_cast<std::int16_t>(last);
    r.w.pools.resize(kPoolShips, static_cast<std::int16_t>(last + 1));
    for (int i = 0; i <= last; ++i) {
        r.w.ship(i).design_index = static_cast<std::int16_t>(i);
        r.w.ship(i).roster_index = static_cast<std::int16_t>(i);
        r.w.pools.rec(kPoolShips, i).extent = 248;
    }
}

}  // namespace

TEST_CASE("world setup: the wave start frees every ship but a Terminator of the ship it is after [BYTES seg9:0x639a-0x63b8]") {
    Rig r;
    place_wave_of(r, 4);
    for (int i = 0; i <= 4; ++i) r.w.ship(i).called_for = 0;
    set_design_team(r.w, 1, 7);  // an Enforcer of class 0, a Terminator
    set_design_team(r.w, 2, 7);  // an Interceptor
    set_design_team(r.w, 3, 3);  // a Pirate, whose attitude byte is 0 too
    r.w.ship(1).enemies = 0;
    r.w.ship(2).enemies = 1;
    r.w.ship(3).enemies = 0;
    r.w.ship(4).enemies = 2;
    r.w.added = 1;
    start_wave(r.w, r.host);
    CHECK(r.w.ship(0).called_for == -1);
    CHECK(r.w.ship(1).called_for == 0);
    CHECK(r.w.ship(2).called_for == -1);
    CHECK(r.w.ship(3).called_for == -1);
    CHECK(r.w.ship(4).called_for == -1);
}

TEST_CASE("world setup: the wave start forgets the ship that wants to meet the player [BYTES seg9:0x65ab]") {
    // Until then the word stands: the placement of the duel looks for that ship (seg14:0x35f4).
    Rig r;
    r.w.duel_challenger = 3;
    place_wave_of(r, 1);
    CHECK(r.w.duel_challenger == 3);
    start_wave(r.w, r.host);
    CHECK(r.w.duel_challenger == -1);
}

TEST_CASE("world setup: a resident ship draws a place until its square is clear [BYTES seg9:0x6433-0x6495]") {
    // Ship 1 was in the directory when the player left it: its roster index 1 is on the record's
    // list. Its two numbers per try, then two for the drift.
    Rig r;
    place_wave_of(r, 1);
    r.w.added = 0;
    r.w.star_count = 0;
    r.w.dir().set_byte(nav::kDirResidents, 1);
    for (int pool = 0; pool < kPoolShips; ++pool) r.w.pools.set_in_use(pool, 0);
    // One object over the world's left half: a place there is drawn again.
    r.w.pools.set_in_use(kPoolRocks, 1);
    ObjectRecord& rock = r.w.pools.rec(kPoolRocks, 0);
    rock.x = 0;
    rock.y = -4000;
    rock.extent = 12800;
    int again = 0;
    for (int seed = 1; seed <= 20; ++seed) {
        INFO("seed ", seed);
        r.rng.srand(static_cast<std::uint16_t>(seed));
        start_wave(r.w, r.host);
        is::shell::Rng ref;
        ref.srand(static_cast<std::uint16_t>(seed));
        int x = 0, y = 0, tries = 0;
        do {
            x = ref.rand() % 3200 * 8;
            y = ref.rand() % 3200 * 8;
            ++tries;
        } while (x < 12800 && y < 8800);
        if (tries > 1) ++again;
        const ObjectRecord& ship = r.w.pools.rec(kPoolShips, 1);
        CHECK(ship.x == x);
        CHECK(ship.y == y);
        CHECK(ship.vx == ref.rand() % 60 - 30);
        CHECK(ship.vy == ref.rand() % 60 - 30);
        CHECK(ship.state == 0);
        CHECK(r.rng.state() == ref.state());
    }
    CHECK(again > 0);
}

TEST_CASE("world setup: nine bytes name the residents, and a race has none [BYTES seg9:0x63dd-0x642e]") {
    // 100: the ship waits off the world for its turn; 0: it drifts in the world from the start.
    const auto state_of_ship_1 = [](int byte, std::int16_t kind) {
        Rig r;
        place_wave_of(r, 1);
        r.w.added = 0;
        r.w.kind = kind;
        for (int k = 0; k < 10; ++k) r.w.dir().set_byte(nav::kDirResidents + k, 0xff);
        r.w.dir().set_byte(static_cast<std::size_t>(nav::kDirResidents + byte), 1);
        start_wave(r.w, r.host);
        return int{r.w.pools.rec(kPoolShips, 1).state};
    };
    CHECK(state_of_ship_1(0, 0) == 0);
    CHECK(state_of_ship_1(7, 0) == 0);
    CHECK(state_of_ship_1(8, 0) == 0);  // past the list's eight: the first icon's overlay
    CHECK(state_of_ship_1(9, 0) == 100);
    CHECK(state_of_ship_1(0, kRaceWave) == 100);
}

TEST_CASE("world setup: a resident ship in a full world takes its 10000th place [DESIGN ADR 0016 decision 4]") {
    std::vector<std::string> log;
    set_guard_todo([&log](const std::string& what, const char* address) { log.push_back(what + " " + address); });
    Rig r;
    place_wave_of(r, 1);
    r.w.added = 0;
    r.w.star_count = 0;
    r.w.dir().set_byte(nav::kDirResidents, 1);
    for (int pool = 0; pool < kPoolShips; ++pool) r.w.pools.set_in_use(pool, 0);
    r.w.pools.set_in_use(kPoolRocks, 1);
    ObjectRecord& rock = r.w.pools.rec(kPoolRocks, 0);
    rock.x = 0;
    rock.y = 0;
    rock.extent = 32000;  // the whole world, 25600 units a side
    for (int run = 0; run < 2; ++run) {
        r.rng.srand(1234);
        start_wave(r.w, r.host);
        is::shell::Rng ref;
        ref.srand(1234);
        for (int k = 0; k < 2 * 10000 + 2; ++k) (void)ref.rand();
        CHECK(r.rng.state() == ref.state());
        CHECK(r.w.pools.rec(kPoolShips, 1).state == 0);
    }
    set_guard_todo(nullptr);
    CHECK(std::count_if(log.begin(), log.end(), [](const std::string& s) { return s.find("seg9:0x62ae") != std::string::npos; }) == 1);
}

TEST_CASE("world setup: the stars at the wave start and the placement's words") {
    Rig r;
    state1_load(r.w, r.host);
    new_game(r.w);
    enter_briefing(r.w, r.host);
    // seg9:0x67f4: the beam brush index and step; seg9:0x66dd: the link slots without ends.
    CHECK(r.w.beam_index == 1);
    CHECK(r.w.beam_step == 1);
    for (int k = 0; k < r.w.pools.allocated(10); ++k) {
        CHECK(r.w.links[static_cast<std::size_t>(k)].pool_a == -1);
        CHECK(r.w.links[static_cast<std::size_t>(k)].pool_b == -1);
    }
    // seg8:0x190e at seg9:0x6117: 18 stars draw 108 numbers before the rest of the wave start.
    r.w.star_count = 18;
    r.w.added = 1;
    const std::uint32_t before = r.rng.state();
    start_wave(r.w, r.host);
    is::shell::Rng ref;
    ref.set_state(before);
    for (int k = 0; k < 108; ++k) ref.rand();
    REQUIRE(r.w.stars.size() >= 18u);
    is::shell::Rng first;
    first.set_state(before);
    CHECK(r.w.stars[0].x == first.rand() % r.w.W);
    // Nothing else in this wave start draws rand() (no resident ship, no chance block).
    CHECK(r.rng.state() == ref.state());
}

TEST_CASE("world setup: pool 6 holds the missile template, pool-7 record 0 the ambulance") {
    // seg10:0x108a-0x11ac [BYTES seg10:0x108a-0x1101 seg10:0x1103-0x11ac] (s2-missile.md 6.1,
    // verified claims 69, 70, 73), the placement's entry age 0x191 [BYTES seg9:0x66a0] (claim
    // 72) and the ambulance's `state` writes [BYTES seg9:0x5d42 seg9:0x6876] (claim 71).
    Rig r;
    r.w.wave = 1;
    state1_load(r.w, r.host);
    new_game(r.w);
    r.w.wave = 1;
    enter_briefing(r.w, r.host);
    const Pools& p = r.w.pools;
    REQUIRE(p.allocated(6) >= 1);
    for (int i = 0; i < p.allocated(6); ++i) {
        const ObjectRecord& m = p.rec(6, i);
        CHECK(m.mass == 20);
        CHECK(m.hit_sound == 6);
        CHECK(m.radar_color.get() == 0x00007f00u);
        CHECK(m.max_damage == -1);
        CHECK(m.blast_size == 5);
        CHECK(m.radar_draw.get() == kRadarSmall);
        CHECK(m.on_damage.get() == kDamageGeneric);
        CHECK(m.state == 1);
        CHECK(p.missile(i).age == 0x191);
    }
    const ObjectRecord& a = p.rec(7, 0);
    CHECK(a.mass == 800);
    CHECK(a.hit_sound == 8);
    CHECK(a.state == 1);
    CHECK(a.max_damage == 800);
    CHECK(a.radar_brush == 1);
    CHECK(a.blast_size == 7);
    CHECK(a.extent == 320);
    CHECK(a.size == 40);  // (40 << 1) >> 1 at Size 1
    CHECK(a.on_destroy.get() == kDestroyGeneric);
    CHECK(a.radar_draw.get() == kRadarShip);
    CHECK(a.on_damage.get() == kDamagePool7);
    // Pool 5's handler is seg7:0x570a [BYTES seg10:0x105a].
    for (int i = 0; i < p.allocated(5) && i < p.records(5); ++i)
        CHECK(p.rec(5, i).on_damage.get() == handler(7, 0x570a));
}
