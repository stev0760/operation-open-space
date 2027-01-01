// State 2, the wave debriefing, and the GAME OVER screen's lines (docs/re/shell.md "State 2,
// debriefing", "State 4, GAME OVER"; docs/re/core.md "The debriefing"). Portable.
//
// - seg9:0x6fee: the page text of page kind 2 (debrief_page), line by line, from what it reads of the
//   World (debrief_inputs).
// - seg9:0x6dec(arg): the box, its title bar and labels, the page origin and clip, the page load
//   seg17:0x30b0(11, 3500) on the first frame, the typer step and DGROUP:0x1e74 (Debriefing).
// - seg9:0x6a12: the six GAME OVER lines (game_over_lines).
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "briefing/briefing.h"
#include "briefing/lang_format.h"
#include "shell/game_state.h"
#include "world/race_post.h"

namespace is::world {
class World;
}

namespace is::briefing {

// String ids of the page [BYTES ENG_LANG.DLL STRING 20] id 318 [BYTES ENG_LANG.DLL STRING 35]
// id 545 [BYTES ENG_LANG.DLL STRING 140] ids 2238-2239 [BYTES ENG_LANG.DLL STRING 135] id 2146
// [BYTES ENG_LANG.DLL STRING 188] ids 3003-3007 [BYTES ENG_LANG.DLL STRING 189] ids 3010-3017.
constexpr int kStrDirectory = 318, kStrColon = 545, kStrRaceTrack = 2239, kStrDuel = 2146;
constexpr int kStrDebriefTitle = 3003, kStrEscContinue = 2238;
constexpr int kStrScore = 3004, kStrFinished = 3005, kStrOfIts = 3006, kStrThusFar = 3007;
constexpr int kStrPlayedFor = 3010, kStrCapturing = 3012, kStrRevenge = 3013, kStrKilled = 3014;
constexpr int kStrRelation = 3017, kStrWasKilledBy = 879, kStrYou = 885, kStrNoChange = 789;
constexpr int kStrDodgeCity = 629;
constexpr int kStrOwesOne = 881, kStrHoldsGrudge = 882;  // [BYTES ENG_LANG.DLL STRING 56]

// One ship of the page's lines about ships, from its record.
struct DebriefShip {
    bool alive = true;            // byte +0xec != 0
    bool team7 = false;           // design word DGROUP:0x970a + 0xad·(+0x4e) = 7
    bool same_team = false;       // that word equals the player's
    std::string name;             // seg3:0x1542(0, 14, i, ..., 1)
    int killer_pool = -1, killer_rec = -1;  // words +0x06 / +0x08
    std::string killer_name;      // seg3:0x1542(1, +0x06, +0x08, ..., 1 or 2), for a ship that 3014 names
    // What the ship remembers of the player (docs/re/ships.md "The relation memory (seg14:0x421c)"), as the
    // wave end has just written it: the event kind 1 ... 8, byte +0xee + player (DGROUP:0x717e +
    // 0x15a·i + player), and its strength, word +0x72 + 2·player (DGROUP:0x7102).
    std::uint8_t relation = 0;
    std::int16_t strength = 0;
    std::array<std::int8_t, 8> towards{};  // bytes +0xf6 + 9·player + k (DGROUP:0x7186)
    std::string team_name;        // seg13:0x218a(team)
};

// The relations paragraph's inputs (seg9:0x8455-0x87d9; s4-hall.md section 4 with
// s4-hall-verify.md claims 53-59).
struct DebriefRelations {
    int tp = 0;                           // the player's design team, DGROUP:0x970a + 0xad·(P +0x4e)
    std::array<bool, 8> present{};        // a ship 0 ... DGROUP:0x9316 has design team t (no alive test)
    std::array<std::int16_t, 8> now{};    // T(t, tp), word DGROUP:0x3824 + 2(8t + tp)
    std::array<std::int16_t, 8> start{};  // DGROUP:0x9350 + 2t, the wave start's copy
    // #{j < 3 : word DGROUP:0x4eec + 2(3t + j) = DGROUP:0x931c and word DGROUP:0x4fd0 + 2(3t + j) =
    // DGROUP:0x91f8} [BYTES seg9:0x8540-0x857b].
    std::array<std::int16_t, 8> v{};
    std::array<std::string, 8> names{};   // seg13:0x218a(t), INI [Teams] Team<t + 1>
};

// A ship of a race on the page, one of those that set out.
struct DebriefRacer {
    std::string name;            // seg3:0x1542(0, 14, i, ..., 0): the design's name without an article
    bool enforcer = false;       // its design's team is 7
    std::uint8_t status = 0;     // the object's `race_status` (world/race_state.h)
    std::uint32_t start = 0;     // RaceState::start: its time when it has finished, else the gun's frame
    std::uint32_t best_lap = 0;  // RaceState::best_lap
};
// What the race block reads (seg9:0x71d3-0x7db5).
struct DebriefRace {
    int laps = 0;                      // DGROUP:0x9ea0
    std::uint32_t frames = 0;          // DGROUP:0x1e68 at the wave's end
    std::vector<DebriefRacer> racers;  // 0 ... world::last_racer
    world::RacePosting records;
};
// What the duel block reads (seg9:0x7e17-0x7fa0).
struct DebriefDuel {
    int opponents = 0;            // DGROUP:0x9316
    int hits = 0;                 // the player's shots that hit, DGROUP:0x9680
    std::int32_t damage = 0;      // and what they did, DGROUP:0x8e00
    int hits_taken = 0;           // DGROUP:0x9682
    std::int32_t damage_taken = 0;  // DGROUP:0x8e04
    int engine = 0;               // the player's word +0x26, the state of his engine
};

// The values seg9:0x6fee reads.
struct DebriefInputs {
    int kind = 0;                 // DGROUP:0x9320 (6 race, 7 duel)
    std::string directory;        // DGROUP:0x38c8
    int race = 0;                 // DGROUP:0x94e
    std::uint32_t score = 0;      // DGROUP:0x1e58
    int icons = 0;                // DGROUP:0x94a6, the directory's icons
    int destroyed = 0;            // directory word +0x14e
    int captured = 0;             // directory word +0x150
    int dir_state = 0;            // directory byte +0x1d0 (2: finished)
    std::string pilot;            // DGROUP:0x380c
    int seconds = 0;              // DGROUP:0x934e
    int cap = 0;                  // player word +0xd2 - DGROUP:0x9370
    int des = 0;                  // player word +0xd0 - DGROUP:0x9372
    int player = 0;               // DGROUP:0x9646
    std::vector<DebriefShip> ships;  // 0 ... DGROUP:0x9316
    bool revenge = false;         // string 3013 stands on the page (enforcers_seek_revenge)
    bool dodge_city = false;      // DGROUP:0x93b6 != -1
    std::string dodge_name;       // seg3:0x1542(1, 14, seg14:0x4520(DGROUP:0x93b6, DGROUP:0x9316), ..., 1)
    // The team paragraph (relations_paragraph); the default holds no team, which gives 789.
    DebriefRelations relations;
    DebriefRace race_result;  // in a race (debrief_race)
    DebriefDuel duel;         // in a duel
};

// The names the page asks the program for.
struct DebriefNames {
    // seg3:0x1542(caps, pool, rec, buf, mode), an object's name with its article (hud/activity.h
    // object_name).
    std::function<std::string(int caps, int pool, int rec, int mode)> object;
    std::function<std::string(int team)> team;  // seg13:0x218a(t), INI [Teams] Team<t + 1>, 20 bytes
    std::string pilot;                          // DGROUP:0x380c, INI ThePlayer
};
// What seg9:0x6fee reads, from the World after the wave end's directory step (wave_end.h
// wave_into_directory), which writes what the ships remember. Without `object` the ships have no
// names.
DebriefInputs debrief_inputs(const world::World& w, const DebriefNames& names);
// The race of the page: what the racers did, and the records as world::post_race found and left them, which the original
// posts while it writes the page.
DebriefRace debrief_race(const world::World& w, const DebriefNames& names, const world::RacePosting& records);
// Whether string 3013 stands on the page: some ship 0 ... DGROUP:0x9316 is of team 7 and its pool-14 word
// `state` is not 100 (no test of `alive`), and one of team 7's three killer slots names the player in
// this wave [BYTES seg9:0x7ffd-0x8070]. A dead Enforcer fills a slot only when its byte +0xee +
// (the killer's ship slot) is above 5; its set-up clears those bytes for the ship slots 0 ... 4, and the
// wave end writes none for a ship without a roster record. So it takes a killer in ship slot 5 or
// above, for the player after a perspective shift, and a value that an earlier wave's ship left there
// [BYTES seg4:0x77a1-0x77bc seg14:0x1af3-0x1b1b seg14:0x4230-0x4239].
bool enforcers_seek_revenge(const world::World& w);

// seg9:0x8455-0x87d9 [BYTES seg9:0x8455-0x87d0]: two slots filled in two passes over the teams t
// = 0 ... 7 other than the player's and present, the second skipping slot 0's team; a team is taken
// when |d - 50v| > |best d of the slot| or v != 0 (16-bit, seg9:0x88ba abs), d = T(t, tp) -
// DGROUP:0x9350[t]; no take gives 789, else " THE " + name, the second team joined by " AND THE "
// before one verb (both d < 0, both d > 0, or the same v != 0) or after the first verb with its
// own, and ". ". A verb: v != 0 917 [918 for v = 2, 919 for v > 2] 884, else 798 + (878 for d < 0,
// else 799) + 248. The class [bp-0x32 + 2k] written per candidate has no reader.
std::string relations_paragraph(const DebriefRelations& r, const LangLookup& lang);

// The words DGROUP:0x9350 ... 0x935e, the wave start's copy of T(t, tp) for t = 0 ... 7 [BYTES
// seg9:0x654c-0x6583]; their only reader is seg9:0x85fd (verified claim 54). DGROUP:0x9360 and
// DGROUP:0x9374, written beside them, have no reader and no home [DESIGN].
struct RelationsSnapshot {
    std::array<std::int16_t, 8> start_attitudes{};
};
// The World's snapshot.
RelationsSnapshot& relations_snapshot(world::World& w);
const RelationsSnapshot& relations_snapshot(const world::World& w);
// seg9:0x654c-0x6583 at the wave start, on the World's team table (roster_build.h
// RosterWords::team_table) and the player's design team.
void snapshot_relations(world::World& w);
// The paragraph's inputs from the World, the snapshot and the team names.
DebriefRelations debrief_relations(const world::World& w, const std::function<std::string(int)>& team_name);

// seg17:0x42ea(1): " \r\n" [BYTES seg17:0x42ea DGROUP:0xbb5 DGROUP:0xbb7].
constexpr const char* kPageBreak = " \r\n";

// seg9:0x6fee's page in its three parts: the wave (the directory, the score, the play time and the
// icons), the lines about ships (3013, 3014, 3017 with 881 / 882) and the teams (the team paragraph and
// Dodge City).
struct DebriefPage {
    std::string wave, ships, teams;
    // The page block DGROUP:0x6078, cut to its 1999 characters.
    std::string text() const;
};
// seg9:0x6fee. A race (kind 6) has no line after the directory's but its own block, and a duel (kind 7)
// none after the play time's but its own [BYTES seg9:0x71d8 seg9:0x7db5 seg9:0x7e13 seg9:0x7fa0]. `rand` is rand(), drawn once per dead ship that killed itself
// (seg9:0x81c4). `phase` is DGROUP:0x93aa for %N.
DebriefPage debrief_page(const DebriefInputs& in, const LangLookup& lang, int phase,
                         const std::function<int()>& rand);
// debrief_page's text.
std::string debrief_text(const DebriefInputs& in, const LangLookup& lang, int phase,
                         const std::function<int()>& rand);

// seg9:0x6dec's rectangles for W = DGROUP:0x90ea, H = DGROUP:0x10 [BYTES seg9:0x6e29-0x6f73].
struct DebriefBox {
    int L = 0, T = 0, R = 0, B = 0;  // DGROUP:0x6084 ... 0x608a: centre ± (290, 173)
    int cL = 0, cR = 0;              // max(L - 6, 0), min(R + 6, W)
    Bevel frame{};                   // seg11:0x1774(2, L - 6, T - 15, R + 6, B + 6), unclamped
    Bevel title_bar{};               // seg11:0x1774(-1, cL, T - 15, cR, T + 10)
    Label title{};                   // 3003 at (cL + 5, T - 13), 22 x 10, TA_LEFT
    Label esc{};                     // 2238 at (cR - 7, T - 6), 14 x 0, TA_RIGHT
    int ox = 0, oy = 0;              // DGROUP:0x5000 = L + 14, DGROUP:0x5002 = T + 18
    int clip_l = 0, clip_t = 0, clip_r = 0, clip_b = 0;  // DGROUP:0x93ae (L, T + 18, R, B)
};
DebriefBox debrief_box(int W, int H, int wave, const LangLookup& lang);
// seg9:0x6dec's box: seg11:0x1774(2, L - 6, T - 15, R + 6,
// B + 6) with the unclamped edges, the filled title bar seg11:0x1774(-1, cL, T - 15, cR, T + 10),
// then seg9:0x8bec of the title (3003 with DGROUP:0x91f8; 22 x 10, TA_LEFT) and of 2238 (14 x 0,
// TA_RIGHT), each with its white copy 2 px down and right under the 0x025A5A5A text. The interior
// is not filled [BYTES seg9:0x6e7b-0x6f22 seg9:0x8bec-0x8d17]. The clip that follows is the
// caller's (Debriefing::frame).
void draw_debrief_box(Canvas& c, const DebriefBox& b);

// seg9:0x6a12's line: seg10:0x94c4(font 0, align, colour, x, y, text).
struct GameOverLine {
    int align = 0;  // 0 left, 2 right, 6 centre
    std::uint32_t colour = 0;
    int x = 0, y = 0;
    std::string text;
};
// The six lines for W, H, the wave DGROUP:0x91f8, the player's words +0xd2 and +0xd0 and the
// score; none in the demo (DGROUP:0x95bc = 0) [BYTES seg9:0x6a20-0x6bb6].
std::vector<GameOverLine> game_over_lines(int W, int H, int wave, int captured, int destroyed,
                                          std::uint32_t score, bool player_game,
                                          const LangLookup& lang);

// The state-2 screen: seg9:0x6dec(0) per frame, seg9:0x6dec(1) on a repaint.
class Debriefing {
public:
    Debriefing(Canvas& c, Host& h) : c_(c), h_(h), typer_(c, h) {}

    // What the frame reads besides the page text and the host's play mode: the play area, the wave
    // for the title and the demo flag DGROUP:0x95bc.
    struct Setup {
        int W = 0, H = 0;
        int wave = 0;
        bool player_game = true;
    };
    // seg9:0x6cc4's part: the next frame finds no page (DGROUP:0x6078 = 0) and loads it from
    // `text` [DESIGN ADR 0016 decision 6: the text is built at the wave end, from the values
    // seg9:0x6fee would read at the first frame; the wave's values do not change between the
    // two].
    void start(const Setup& s, std::string text);
    // seg9:0x6dec(arg) [BYTES seg9:0x6dec-0x6fec]. The canvas draws the box with seg11:0x1774 and
    // seg9:0x8bec.
    void frame(shell::GameState& s, int arg);
    // The page block freed (seg17:0x306e), as the briefing's next load does.
    void clear() { loaded_ = false; }

    const DebriefBox& box() const { return box_; }
    const PageTyper& typer() const { return typer_; }
    const std::string& text() const { return text_; }
    bool loaded() const { return loaded_; }

private:
    Canvas& c_;
    Host& h_;
    PageTyper typer_;
    Setup setup_;
    DebriefBox box_;
    std::string text_;
    bool loaded_ = false;  // DGROUP:0x6078 != 0
};

}  // namespace is::briefing
