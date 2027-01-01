// The digests of the World's parts (src/world/state_digest.h): equal worlds give equal rows, a value
// that changes shows in its own part and in no other, what the drawing side holds shows in none, and
// a wave played twice gives the same row at every frame. One of the waves is hazards-0002's b01, set
// up from the snapshots of the original's memory; it is skipped without the recording. Portable.
#include "world/state_digest.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "doctest.h"
#include "hazard_dump.h"
#include "nav/fs.h"
#include "shell/rng.h"
#include "world/collide.h"
#include "world/damage.h"
#include "world/input.h"
#include "world/record_bytes.h"
#include "world/setup.h"
#include "world/update.h"
#include "world/view.h"
#include "world/visibility.h"
#include "world/world_parts.h"
#include "world_from_dump.h"

using namespace is::world;
namespace hd = is::test::hazard_dump;

namespace {

// A World and the frame's words beside it, with an element in each list.
struct Fixture {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyState keys;
    KeyLatch latch;
    CollideGlobals collide;
    RepairState repair;
    JoyState stick;
    JoyButtons stick_buttons;
    DebrisTable debris{};

    Fixture() {
        w.records.resize(2);
        w.roster.resize(2);
        w.stars.resize(3);
        w.parts->bolt.shape.branches.resize(1);
        w.parts->roster_side[{41, 7}] = 1;
    }
    WorldParts& parts() { return *w.parts; }
    WorldDigest digest() const { return is::world::digest(w, {g, f, view, keys, latch, collide, repair, debris, stick, stick_buttons}); }
};

// The names of the parts in which two rows differ, with a blank between them.
std::string differing(const WorldDigest& a, const WorldDigest& b) {
    std::string names;
    for (std::size_t k = 0; k < a.size(); ++k)
        if (a[k] != b[k]) names += (names.empty() ? "" : " ") + std::string(kDigestPartNames[k]);
    return names;
}

// One value of the game written, and the parts it shows in.
struct Change {
    const char* parts = nullptr;
    const char* what = nullptr;
    void (*make)(Fixture&) = nullptr;
};

// clang-format off
const Change kChanges[] = {
    {"random", "a draw", [](Fixture& x) { (void)world_rng(x.w).rand(); }},

    {"objects", "a record's word", [](Fixture& x) { x.w.pools.rec(kPool7, 9).damage = 1; }},
    {"objects", "a record's last byte", [](Fixture& x) { x.w.pools.rec(kPool7, 0).alt_old_palette = 0x100; }},
    {"objects", "a count in use", [](Fixture& x) { x.w.pools.set_in_use(20, 1); }},
    {"objects", "an allocated count alone", [](Fixture& x) { x.w.pools.set_allocated(3, 10); }},
    {"objects", "one more record", [](Fixture& x) { x.w.pools.resize(15, 1); }},
    {"objects", "a missile's entry", [](Fixture& x) { x.w.pools.missile(9).lock = 1; }},
    {"objects", "the bad indices", [](Fixture& x) { x.w.pools.bad_index_count = 1; }},
    {"objects", "a role", [](Fixture& x) { x.w.roles.rocks = 4; }},

    {"ships", "a ship's first word", [](Fixture& x) { x.w.ships[0].countdown = 1; }},
    {"ships", "a ship's last word", [](Fixture& x) { x.w.ships[7].refresh_at.set(0x10000); }},
    {"ships", "the player", [](Fixture& x) { x.w.player = 1; }},
    {"ships", "the last ship", [](Fixture& x) { x.w.last_ship = 1; }},

    {"effects", "an entry", [](Fixture& x) { x.w.effects[44].start.set(1); }},
    {"effects", "the entries in use", [](Fixture& x) { x.w.effect_count = 1; }},
    {"effects", "a pool of an entry effect", [](Fixture& x) { x.w.entry_effect_pools[3] = 1; }},
    {"effects", "an entry's world point", [](Fixture& x) { x.parts().effects.sides.point[44].y = 1; }},
    {"effects", "the sound's point", [](Fixture& x) { x.parts().effects.sound_y = 1; }},
    {"effects", "a pod", [](Fixture& x) { x.parts().effects.pods[15].count[9] = 1; }},
    {"effects", "a piece", [](Fixture& x) { x.parts().effects.pieces[99].wy = 1; }},
    {"effects", "the colours' time", [](Fixture& x) { x.parts().effects.colour_offset_time = 1; }},

    {"wave", "the score", [](Fixture& x) { x.w.score = 1; }},
    {"wave", "the frame counter", [](Fixture& x) { x.w.frames = 1; }},
    {"wave", "the wave's deadline", [](Fixture& x) { x.w.wave_end_due = 1; }},
    {"wave", "the detail", [](Fixture& x) { x.w.detail = 2; }},
    {"wave", "the mode of play", [](Fixture& x) { x.w.play_mode = PlayMode::kCommand; }},
    {"wave", "a truth value", [](Fixture& x) { x.w.sheet_due = false; }},
    {"wave", "the weapon picture due", [](Fixture& x) { x.w.picture_due = PictureDue::kRestored; }},
    {"wave", "the player's cell", [](Fixture& x) { x.w.player_cell.b = 1; }},
    {"wave", "a teaching wave", [](Fixture& x) { x.w.teaching_waves[5] = 1; }},
    {"wave", "the command line", [](Fixture& x) { x.w.command_line = "X"; }},
    {"wave", "the ambulance's state", [](Fixture& x) { x.w.amb_state = 1; }},
    {"wave", "a pod's recipient", [](Fixture& x) { x.w.pod_recipient[7] = 1; }},

    {"roster", "a record", [](Fixture& x) { x.w.roster[1].gap = 1; }},
    {"roster", "one more record", [](Fixture& x) { x.w.roster.resize(3); }},
    {"roster", "a crime", [](Fixture& x) { x.w.crimes_served[9] = 1; }},
    {"roster", "a killer", [](Fixture& x) { x.w.killers[23] = 1; }},
    {"roster", "a design's rating", [](Fixture& x) { x.w.design_ratings[7].pull_off_wings = 1; }},
    {"roster", "a design's name", [](Fixture& x) { x.w.design_names[7] = "X"; }},
    {"roster", "a design's words", [](Fixture& x) { x.parts().designs.words[7].flame_radius = 1; }},
    {"roster", "a design's body", [](Fixture& x) { x.parts().designs.bodies[7].known = true; }},
    {"roster", "the teams' table", [](Fixture& x) { x.parts().roster.team_table[63] = 1; }},
    {"roster", "an attitude at the start", [](Fixture& x) { x.parts().relations_at_start.start_attitudes[7] = 1; }},

    {"directories", "a record's byte", [](Fixture& x) { x.w.records[1].set_byte(kDirRecordSize - 1, 1); }},
    {"directories", "one more record", [](Fixture& x) { x.w.records.resize(3); }},
    {"directories", "the current record", [](Fixture& x) { x.w.record = 1; }},
    {"directories", "Enter's directory", [](Fixture& x) { x.w.handover.directory = "T:\\"; }},

    {"icons", "an icon's name", [](Fixture& x) { x.w.icons[7].name = "A.EXE"; }},
    {"icons", "an icon's fragment", [](Fixture& x) { x.w.icons[7].fragment[3] = 1; }},
    {"icons", "a pixel of the strip", [](Fixture& x) { x.w.strip[7].cell.bgra[1023] = 1; }},
    {"icons", "a cell's kind", [](Fixture& x) { x.w.strip[0].kind = IconSlot::Kind::kIcon; }},
    {"icons", "the icons left", [](Fixture& x) { x.w.icons_b = 1; }},
    {"icons", "a fragment's icon", [](Fixture& x) { x.w.fragment_icon[63] = 1; }},

    {"scenery", "a gate", [](Fixture& x) { x.w.gate[3].speed = 1; }},
    {"scenery", "a block", [](Fixture& x) { x.w.pool8[79].w[0x19] = 1; }},
    {"scenery", "a place", [](Fixture& x) { x.w.places[9].rate = 1; }},
    {"scenery", "a link", [](Fixture& x) { x.w.links[2].line[7] = 1; }},
    {"scenery", "a puff of smoke", [](Fixture& x) { x.w.smoke[19].drawn = 1; }},
    {"scenery", "a particle", [](Fixture& x) { x.w.particles[39].age = 1; }},
    {"scenery", "a star", [](Fixture& x) { x.w.stars[2].on = 1; }},
    {"scenery", "a dust mark", [](Fixture& x) { x.w.gun_words.marks[4].life = 1; }},
    {"scenery", "a hazard's class", [](Fixture& x) { x.w.classes[12].name_id = 1; }},

    {"wave", "a race's course", [](Fixture& x) { x.w.race.course = 1; }},
    {"wave", "the races won", [](Fixture& x) { x.w.race.won = 1; }},
    {"wave", "the last race's wave", [](Fixture& x) { x.w.race.last_wave = 1; }},
    {"wave", "a race's base handicap", [](Fixture& x) { x.w.race.base_handicap = 1; }},
    {"wave", "a racer's tank", [](Fixture& x) { x.w.race.tank[3] = 1; }},
    {"directories", "a race's laps", [](Fixture& x) { x.w.race.laps = 5; }},
    {"directories", "a race's difficulty", [](Fixture& x) { x.w.race.difficulty = 1; }},
    {"directories", "the opponents' strength", [](Fixture& x) { x.w.race.opponent = 1; }},
    {"roster", "a racer's gap", [](Fixture& x) { x.w.race.gap[7] = 1; }},
    {"pilots", "a racer's handicap", [](Fixture& x) { x.w.race.handicap[7] = 1; }},
    {"flight", "a race over", [](Fixture& x) { x.w.race.phase = kRaceOver; }},
    {"flight", "a race's skid", [](Fixture& x) { x.w.race.skid_due = 1; }},
    {"scenery", "a course's flags", [](Fixture& x) { x.w.race.flags = 1; }},
    {"scenery", "a course's walls", [](Fixture& x) { x.w.race.walls = 1; }},
    {"scenery", "a course's guns", [](Fixture& x) { x.w.race.guns = 1; }},
    {"scenery", "a racer's start", [](Fixture& x) { x.w.race.start[7] = 1; }},
    {"scenery", "a racer's crossing", [](Fixture& x) { x.w.race.crossing[7] = 1; }},
    {"scenery", "the crossing before", [](Fixture& x) { x.w.race.crossing_before[7] = 1; }},
    {"scenery", "a racer's best lap", [](Fixture& x) { x.w.race.best_lap[7] = 1; }},
    {"scenery", "a flag passed", [](Fixture& x) { x.w.race.passages.assign(3, 0u); }},
    {"scenery", "a racer's distance", [](Fixture& x) { x.w.race.flag_distance[7] = 1; }},
    {"scenery", "a fifth ship's tank", [](Fixture& x) { x.w.race.tank[4] = 1; }},
    {"scenery", "the countdown", [](Fixture& x) { x.w.race.countdown = 1; }},
    {"scenery", "the player's place", [](Fixture& x) { x.w.race.place = 1; }},
    {"scenery", "a wall's line", [](Fixture& x) { x.w.race.lines[39].y1 = 1; }},
    {"scenery", "the walls' flicker", [](Fixture& x) { x.w.race.flicker_until = 1; }},
    {"scenery", "a flag at a wall hit", [](Fixture& x) { x.w.race.hit_flag[7] = 1; }},
    {"scenery", "a racer's wall hits", [](Fixture& x) { x.w.race.hits[7] = 1; }},
    {"scenery", "the centres stored", [](Fixture& x) { x.w.race.centres_unset = 0; }},
    {"scenery", "the finish line", [](Fixture& x) { x.w.race.finish_line.y1 = 1; }},
    {"scenery", "the line of the place", [](Fixture& x) { x.w.race.place_line = "1ST PLACE"; }},

    {"shots", "a slot's word", [](Fixture& x) { x.parts().shots.words.back() = 1; }},
    {"shots", "a muzzle", [](Fixture& x) { x.parts().shots.muzzle.back() = 1; }},
    {"shots", "a weapon's word", [](Fixture& x) { x.parts().missiles.words.set_word(26, ww::kPrice, 1); }},
    {"shots", "the bolt", [](Fixture& x) { x.parts().bolt.pending = 1; }},
    {"shots", "a point of the bolt's branch", [](Fixture& x) { x.parts().bolt.shape.branches[0][4].y = 1; }},
    {"shots", "a bolt's point more", [](Fixture& x) { x.parts().bolt.shape.main.resize(1); }},
    {"shots", "a rope's impulse", [](Fixture& x) { x.parts().tethers.impulse_h = 1; }},

    {"pilots", "a pilot's deadline", [](Fixture& x) { x.w.pilot.pirate_due = 1; }},
    {"pilots", "the taunt", [](Fixture& x) { x.w.pilot.taunt = "X"; }},
    {"pilots", "the steer", [](Fixture& x) { x.parts().steer.tab_slot = 1; }},
    {"pilots", "a command", [](Fixture& x) { x.parts().commands.ambulance_wave[7] = 1; }},
    {"pilots", "a call for help", [](Fixture& x) { x.parts().contacts.current_crime = 1; }},
    {"pilots", "the law", [](Fixture& x) { x.parts().law.arrest_officer = 1; }},
    {"pilots", "the player's tick", [](Fixture& x) { x.parts().player_tick.virus_goal_frame = 1; }},
    {"pilots", "the viruses' clock", [](Fixture& x) { x.parts().viruses.recharge_due = 1; }},
    {"pilots", "the defenders' mover", [](Fixture& x) { x.parts().defender_mover.next_oy = 1; }},
    {"pilots", "a defender", [](Fixture& x) { x.parts().defenders.e[31].spin_until = 1; }},

    {"modules", "a cheat", [](Fixture& x) { x.parts().cheats.force_crime = 1; }},
    {"modules", "the shift", [](Fixture& x) { x.parts().shift.saved_mode = PlayMode::kCommand; }},
    {"modules", "the shield's direction", [](Fixture& x) { x.parts().shield_direction = 1; }},
    {"modules", "the Size change", [](Fixture& x) { x.parts().size_session.refused = true; }},
    {"modules", "a byte beside the roster", [](Fixture& x) { x.parts().roster_side[{41, 7}] = 2; }},
    {"modules", "a place beside the roster", [](Fixture& x) { x.parts().roster_side[{41, 8}] = 0; }},

    {"flight", "the clock of the pass", [](Fixture& x) { x.g.now = 1; }},
    {"flight", "the particles' burst", [](Fixture& x) { x.g.burst[39].y = 1; }},
    {"flight", "a word of the frame", [](Fixture& x) { x.f.rock_heat = 1; }},
    {"flight", "the view", [](Fixture& x) { x.view.active[3].bottom = 1; }},
    {"flight", "the zoom", [](Fixture& x) { x.keys.zoom = 1; }},
    {"flight", "a key held", [](Fixture& x) { x.latch.key_down(0xff, true); }},
    {"flight", "the collision", [](Fixture& x) { x.collide.pod_ship[31] = 1; }},
    {"flight", "the repair", [](Fixture& x) { x.repair.countdown[7] = 1; }},
    {"flight", "the stick", [](Fixture& x) { x.stick.buttons[3] = 1; }},
    {"flight", "a button of the stick before", [](Fixture& x) { x.stick_buttons.previous[2] = 1; }},
    {"flight", "a torn wing", [](Fixture& x) { x.debris[2].counter = 1; }},

    {"visit", "the phase", [](Fixture& x) { x.parts().visit.phase = 1; }},
    {"visit", "the monitor's text", [](Fixture& x) { x.parts().visit.text = "X"; }},
    {"visit", "the screen's measures", [](Fixture& x) { x.parts().visit.lay.vy = 1; }},
    {"visit", "the ambulance", [](Fixture& x) { x.parts().ambulance.reentry_due = 1; }},
    {"visit", "the ambulance's served ship, a word of the shop's", [](Fixture& x) { x.parts().ambulance.served_alive = 7; }},
    {"visit", "a weapon bought", [](Fixture& x) { x.parts().shop.bought[26] = 1; }},
    {"visit", "the shop's credit", [](Fixture& x) { x.parts().shop.credit = -1; }},

    // The ids and windows of the drawing side, a path of the machine and what the guards give out.
    {"", "the shop's windows", [](Fixture& x) { x.parts().shop.dlg = 1, x.parts().shop.sell_dlg = 1; }},
    {"", "the pieces' sources", [](Fixture& x) { x.parts().effects.piece_src[0] = 1, x.parts().effects.piece_src_owned[0] = true; }},
    {"", "the effects' brushes", [](Fixture& x) { x.parts().effects.brushes[0] = 1, x.parts().effects.brushes_made = true; }},
    {"", "the ropes' pens", [](Fixture& x) { x.parts().tethers.pens[0] = 1; }},
    {"", "the debris' strip", [](Fixture& x) { x.debris[0].dc = 1, x.debris[0].mask = 1, x.debris[0].gdi[4] = 1; }},
    {"", "the wave's brushes", [](Fixture& x) { x.parts().wave_graphics.star[0] = 1; }},
    {"", "the game's own path", [](Fixture& x) { x.w.program_path = "C:\\GAME\\"; }},
    {"", "a block of the guards", [](Fixture& x) { x.w.pool8_scratch.w[0] = 1; }},
    {"", "a pool-5 entry of the guards", [](Fixture& x) { x.collide.pool5_scratch.age = 1; }},
    {"", "a record of the guards", [](Fixture& x) { x.parts().scratch.team_word = 1; }},
};
// clang-format on

// ---- a wave played

class NoIcons final : public IconReader {
public:
    int count(const std::string&) override { return 0; }
    std::optional<is::fmt::IconCell> cell(const std::string&, int) override { return std::nullopt; }
};

// The frame's calls out without a drawing side; the pass finds what is on screen by itself.
class QuietHost final : public UpdateHost {
public:
    VisibilityGlobals vis;
    const VisibilityGlobals* visible_list() override { return &vis; }
    Blitter* blitter() override { return nullptr; }
    void visibility() override {
        ::is::world::visibility(frame_ctx->flight.pools, frame_ctx->view, vis, frame_ctx->flight.rng, VisibilityHost{});
    }
};

// The snapshots before and after Enter of a recorded wave.
struct Recording {
    hd::Dump before, after;
};
std::optional<Recording> load_recording(const std::string& run) {
    const auto dir = hd::run_dir(run);
    if (dir.empty()) return std::nullopt;
    const auto before = hd::read_dump(dir / "ish-N.bin");
    const auto after = hd::read_dump(dir / "ish-B0.bin");
    if (!before || !after || before->b.size() != 0x10000 || after->b.size() != 0x10000) return std::nullopt;
    return Recording{*before, *after};
}

// The rows of a wave from `seed`: after its set-up, then after each of `frames` frames in which the
// player thrusts, turns and fires. Without a recording the World is a new game's.
std::vector<WorldDigest> play(const Recording* recording, std::uint16_t seed, int frames) {
    const auto x = std::make_unique<Fixture>();
    World& w = x->w;
    if (recording != nullptr) {
        is::test::settings_from(w, recording->before);
        is::test::game_words_from(w, recording->before);
        is::test::handover_from(w, recording->after);
    } else {
        power_on(w);
        w.W = 1024;
        w.H = 683;
        w.complex = 1;
        w.handover.directory = "D:\\GAMES\\";
    }
    is::nav::MemFs fs;
    is::nav::Walker walker{fs};
    NoIcons icons;
    is::shell::Rng rng;
    rng.srand(seed);
    set_world_rng(w, rng);
    SetupHost host{rng, walker, icons};
    x->g.now = 1000;
    host.now = [&x] { return x->g.now; };
    state1_load(w, host);
    new_game(w);
    enter_briefing(w, host);
    start_wave(w, host);

    QuietHost quiet;
    quiet.world = &w;
    JoyState joy;
    JoyButtons buttons;
    x->g.player = w.player;
    x->g.last_ship = w.last_ship;
    x->g.gates = w.gates;
    x->g.wave_kind = w.kind;
    x->view.play_w = w.W;
    x->view.play_h = w.H;
    x->view.shift = w.shift;
    x->latch.key_down(kVkUp, false);
    x->latch.key_down(is::shell::kVkSpace, false);
    UpdateCtx c{FlightCtx{w.pools, w.ships, x->g, x->latch, quiet, rng, w.play_mode, w.race}, x->f, x->view, quiet, joy, buttons};
    std::vector<WorldDigest> rows = {x->digest()};
    for (int k = 0; k < frames; ++k) {
        x->g.now += 28;
        wave_pass(c, false);
        wave_frame(c);
        rows.push_back(x->digest());
    }
    return rows;
}

void check_replay(const Recording* recording) {
    constexpr std::uint16_t kSeed = 37816;
    const std::vector<WorldDigest> first = play(recording, kSeed, 200);
    const std::vector<WorldDigest> second = play(recording, kSeed, 200);
    REQUIRE(first.size() == second.size());
    for (std::size_t k = 0; k < first.size(); ++k) {
        CAPTURE(k);
        REQUIRE(differing(first[k], second[k]) == "");
    }
    // Every frame moves something, and another seed gives another wave.
    for (std::size_t k = 1; k < first.size(); ++k) {
        CAPTURE(k);
        CHECK(first[k] != first[k - 1]);
    }
    CHECK(play(recording, kSeed + 1, 200).back() != first.back());
}

}  // namespace

TEST_CASE("state digest: every part has a name of its own") {
    const std::set<std::string> names(kDigestPartNames.begin(), kDigestPartNames.end());
    CHECK(names.size() == kDigestParts);
}

TEST_CASE("state digest: equal worlds give equal rows, and a digest changes nothing") {
    const auto a = std::make_unique<Fixture>();
    const auto b = std::make_unique<Fixture>();
    const WorldDigest first = a->digest();
    CHECK(first == b->digest());
    CHECK(first == a->digest());
}

TEST_CASE("state digest: the first part is the state of the World's generator") {
    const auto x = std::make_unique<Fixture>();
    is::shell::Rng rng;
    set_world_rng(x->w, rng);
    rng.set_state(0x12345678);
    CHECK(x->digest()[static_cast<std::size_t>(DigestPart::kRandom)] == 0x12345678u);
}

TEST_CASE("state digest: a value that changes shows in its own part alone") {
    const WorldDigest before = std::make_unique<Fixture>()->digest();
    std::set<std::string> parts;
    for (const Change& change : kChanges) {
        CAPTURE(change.what);
        const auto x = std::make_unique<Fixture>();
        change.make(*x);
        CHECK(differing(before, x->digest()) == change.parts);
        parts.insert(change.parts);
    }
    CHECK(parts.size() == kDigestParts + 1);  // every part, and none
}

TEST_CASE("state digest: a race's gun shows with the wave's words and with the frame's") {
    const auto x = std::make_unique<Fixture>();
    const WorldDigest before = x->digest();
    x->w.race.started = 1;
    CHECK(differing(before, x->digest()) == "wave flight");
}

TEST_CASE("state digest: every word of a ship's and of an object's record counts") {
    const auto x = std::make_unique<Fixture>();
    const WorldDigest before = x->digest();
    for (int off = 0; off < static_cast<int>(kShipRecordSize); off += 2) {
        CAPTURE(off);
        set_record_word(x->w.ships[3], off, 0x4000);
        CHECK(differing(before, x->digest()) == "ships");
        set_record_word(x->w.ships[3], off, record_word(Fixture().w.ships[3], off));
    }
    for (int off = 0; off < static_cast<int>(kObjectRecordSize); off += 2) {
        CAPTURE(off);
        ObjectRecord& r = x->w.pools.rec(kPoolRocks, 4);
        set_record_word(r, off, 0x4000);
        CHECK(differing(before, x->digest()) == "objects");
        r = ObjectRecord{};
    }
    CHECK(x->digest() == before);
}

TEST_CASE("state digest: two values that change places are told apart") {
    const auto a = std::make_unique<Fixture>();
    const auto b = std::make_unique<Fixture>();
    a->w.wave = 5;
    b->w.budget = 5;
    a->w.ships[0].fuel = 5;
    b->w.ships[1].fuel = 5;
    a->w.design_names[0] = "AB";
    b->w.design_names[0] = "A";
    b->w.design_names[1] = "B";
    CHECK(differing(a->digest(), b->digest()) == "ships wave roster");
}

TEST_CASE("state digest: a new game's wave flown twice gives the same rows") { check_replay(nullptr); }

TEST_CASE("state digest: a recorded wave replayed twice gives the same rows [ORACLE hazards-0002]") {
    const auto recording = load_recording("b01");
    if (!recording) {
        MESSAGE("work/oracle/hazards-0002/b01 absent: skipped");
        return;
    }
    check_replay(&*recording);
}

TEST_CASE("state digest: the summary reads the World's words") {
    const auto x = std::make_unique<Fixture>();
    World& w = x->w;
    w.wave = 3;
    w.seconds = 61;
    w.score = 0xffffffffu;
    w.violence = -2;
    w.icons_b = 4;
    w.icons_captured = 5;
    w.icons_destroyed = 6;
    w.player = 1;
    w.ships[1].credit.set(0xffffffffu);
    w.ships[1].alive = 1;
    w.ships[7].alive = 0xff;
    const WaveSummary s = summary(w);
    CHECK(s.wave == 3);
    CHECK(s.seconds == 61);
    CHECK(s.score == 4294967295LL);  // a dword without a sign
    CHECK(s.credit == -1);           // a dword with one
    CHECK(s.violence == -2);
    CHECK(s.ships_alive == 2);
    CHECK(s.icons_left == 4);
    CHECK(s.icons_captured == 5);
    CHECK(s.icons_destroyed == 6);
    CHECK(s.roster == 2);
    CHECK(s.directories == 2);
    // A player's number outside the eight ships has no credit.
    w.player = 8;
    CHECK(summary(w).credit == 0);
    w.player = -1;
    CHECK(summary(w).credit == 0);
}
