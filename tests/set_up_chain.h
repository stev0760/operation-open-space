// Test helper: the whole chain of a wave's set-up, from the seed of the Enter click to the first frame
// (docs/re/world.md "The chain of a first wave", C0 to C13), on the port, and its comparison with a recording that holds
// snapshots of the original's memory (oracle/digests/setup-0001.md, duel-0001.md): the state-1 load, the class table's
// fill, the new-game reset, the counting run, the icon fill, the icons' overlays, the placement with the ship roster and
// the computers' shop, and the wave's start. The input is the snapshot of the Navigation window, what Enter hands over,
// the fixture's directory and the game's MASTER files and graphics; the seeds are the only numbers put in. Every rand()
// of the chain must come at the original's place, or the states and the records after it differ. A run whose files are
// absent is skipped. Portable and header-only.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/asset_store.h"
#include "doctest.h"
#include "gfx/ship_flame.h"
#include "hazard_dump.h"
#include "hud/target.h"
#include "hud/weapons.h"
#include "invariant_check.h"
#include "nav/dir_offsets.h"
#include "nav/fs.h"
#include "roster_fakes.h"
#include "shell/rng.h"
#include "world/design_words.h"
#include "world/hazard_blocks.h"
#include "world/hazard_images.h"
#include "world/missile.h"
#include "world/player_sheet.h"
#include "world/purchases.h"
#include "world/record_bytes.h"
#include "world/rescale.h"
#include "world/roster_build.h"
#include "world/setup.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/view.h"
#include "world/weapon_load.h"
#include "world_from_dump.h"

namespace is::test::set_up_chain {

using namespace is::world;
namespace fs = std::filesystem;
namespace hd = is::test::hazard_dump;
namespace nav = is::nav;

// ---- the program's side of the set-up

// The fixture's programs with the icons each holds; the game's walk lists a directory in the
// alphabet's order (setup-0001.md, "The directory the wave is built from").
struct Program {
    const char* path = nullptr;
    int icons = 0;
};
constexpr Program kFixture[] = {
    {"E:\\GAMES\\ALPHA.EXE", 1},
    {"E:\\GAMES\\BRAVO.EXE", 1},
    {"E:\\GAMES\\CHARLIE.EXE", 1},
    {"E:\\TOOLS\\DELTA.EXE", 1},
    {"E:\\TOOLS\\ECHO.EXE", 3},
};

class FixtureIcons final : public IconReader {
public:
    int count(const std::string& path) override {
        for (const Program& p : kFixture)
            if (path == p.path) return p.icons;
        return 0;
    }
    // A cell that is not blank (seg9:0x8da).
    std::optional<is::fmt::IconCell> cell(const std::string& path, int index) override {
        if (index >= count(path)) return std::nullopt;
        is::fmt::IconCell c;
        c.bgra[33] = 0xffffffffu;
        return c;
    }
};

// A Blitter whose loaded graphics have their real sizes, which the picture builders measure.
class MeasuredBlitter final : public RecordingBlitter {
public:
    explicit MeasuredBlitter(const is::assets::AssetStore& store) : store_(store) {}
    DcId load_graphic(int id, int mode, int arg) override {
        const DcId dc = RecordingBlitter::load_graphic(id, mode, arg);
        const is::fmt::Dib dib = store_.sprite(static_cast<std::uint16_t>(id));
        set_image_size(dc, dib.width, dib.height);
        return dc;
    }

private:
    const is::assets::AssetStore& store_;
};

class ShopHost final : public WorldPurchaseHost {
public:
    ShopHost(World& w, ImageSlotTable& images) : WorldPurchaseHost(w), images_(images) {
        on_design_mass = [this](int design) {
            return design >= 0 && design < kShipCount ? w_.design_ratings[static_cast<std::size_t>(design)].mass
                                                      : std::int16_t{0};
        };
    }
    void build_sheet(int ship) override {  // seg14:0x11a8, which the roster host does
        if (on_build_sheet) on_build_sheet(ship);
    }
    bool sheet_dc(int ship) override { return image_slot(images_, kShipImageSlotBase + ship) != kDcNone; }
    int game_state() override { return 3; }

private:
    ImageSlotTable& images_;
};

// seg14:0x0's program side: the original's MASTER files, the purchases with the computers' shop on
// the World, and the sheets' measures from the game's graphics. Everything draws from the chain's
// one generator.
class ChainRoster final : public is::test::FakeHost {
public:
    ChainRoster(World& w, is::shell::Rng& chain_rng, const is::assets::AssetStore& store, std::string ship)
        : blit(store), w_(w), rng_(chain_rng), store_(store), shop_(w, images), ship_(std::move(ship)) {
        // seg10:0x533a for a weapon the pass buys, and for a gun hazard's [BYTES seg12:0x6ddc seg9:0x1c4f]
        set_weapon_image(w, [this](int weapon) { load_weapon(weapon); });
    }
    void load_weapon(int weapon) {
        const PlaceSheetCtx c = sheet_ctx(w_);
        (void)load_weapon_sheet(w_, blit, images, w_.pools, c.words, weapon, 0, w_.size, c.render, c.anim4);
    }

    is::shell::Rng& rng() override { return rng_; }
    std::string main_ship() override { return ship_; }
    void design_fill(World& w, int i, int s) override {
        FakeHost::design_fill(w, i, s);
        const is::fmt::ShipRecord& record = shp.records[static_cast<std::size_t>(s)];
        const is::fmt::BodyRecord& body = bod.records[static_cast<std::size_t>(record.body)];
        DesignSheetSource src;
        src.graphic_id = body.bitmap_id;
        src.file = body.bitmap_file;
        src.flame = flame_design(record.flags, body.flags, body.byte_19);
        src.body_flame_radius = body.byte_19;
        set_design_sheet_source(w, w.ship(i).design_index, src);
    }
    // The sheet is built inside the pass, at the place of seg16:0x3468's call [BYTES seg16:0x362b].
    void purchases(World& w, int i) override {
        shop_.on_build_sheet = [this, &w](int ship) {
            PlaceSheetCtx c = sheet_ctx(w);
            (void)ship_sheet_build(c, ship, true);
        };
        wave_setup_purchases(w, shop_, missile_state(w).words, i, w.player_game != 0, w.restored, w.plus);
    }
    SlotWords slot_words(int j) override { return SlotWords{ship_slot_cache(w_).words(w_, images, j), 0, 0, 0}; }
    void set_slot_words(int j, const SlotWords& v) override { ship_slot_cache(w_).set_words(w_, images, j, v.dc); }
    void slot_free(int j) override { ship_slot_cache(w_).free(w_, blit, images, j); }
    void ship_tail(World& w, int i) override {
        const std::int16_t raw_side = w.ship_object(i).size;
        ship_tail_sizes(w, i, ship_sheet_height(w, i));
        PlaceSheetCtx c = sheet_ctx(w);
        (void)ship_sheet_flame(c, i);
        placement_tail(w, i, raw_side, shot_state(w));
    }
    // ISPACE.DLL ordinal 2 without its pixels: a black sheet of the graphic's measures.
    SheetRenderer renderer() {
        return [this](const SheetRequest& r, SheetPixels& px) {
            const is::fmt::Dib dib = store_.sprite(static_cast<std::uint16_t>(r.graphic_id));
            const SheetGeometry g = sheet_geometry(dib.width, dib.height, r.gap_word, r.mode, r.scale);
            px.w = g.w;
            px.h = g.h;
            px.index.assign(static_cast<std::size_t>(g.w) * static_cast<std::size_t>(g.h), 0);
            px.source_height = dib.height;
            graphic_in[r.slot] = r.graphic_id;
            return true;
        };
    }

    ImageSlotTable images{};
    MeasuredBlitter blit;
    std::map<int, int> graphic_in;  // the graphic an image slot's sheet was last rendered from

private:
    PlaceSheetCtx sheet_ctx(World& w) {
        return PlaceSheetCtx{blit, images, w, missile_state(w).words, renderer(), [this, &w](int k, int pool, int id, int n) {
                                 const int h = store_.sprite(static_cast<std::uint16_t>(id)).height;
                                 const is::hud::Anim4Sheet plan = is::hud::anim4_sheet_plan(h, n);
                                 is::hud::anim4_gap_record(w.pools, pool, plan.gap);
                                 return image_slot(images, k) = blit.create_image(plan.width, plan.height);
                             }};
    }

    World& w_;
    is::shell::Rng& rng_;
    const is::assets::AssetStore& store_;
    ShopHost shop_;
    std::string ship_;
};

// ---- the recordings

// A snapshot of the original's memory: DGROUP and the blocks outside it.
struct Snapshot {
    hd::Dump g;
    std::array<std::vector<ObjectRecord>, 15> pools{};
    std::vector<RosterRecord> roster;
    std::vector<std::uint8_t> directories;  // every record
    std::vector<std::uint8_t> directory;    // the current one
};

inline std::optional<Snapshot> read_snapshot(const fs::path& dir, const std::string& tag) {
    const auto g = hd::read_dump(dir / ("ish-" + tag + ".bin"));
    if (!g || g->b.size() != 0x10000) return std::nullopt;
    Snapshot s;
    s.g = *g;
    for (std::size_t k = 0; k < s.pools.size(); ++k)
        s.pools[k] = is::test::records_from<ObjectRecord>(
            is::test::file_bytes(dir / ("ish-" + tag + "-pool" + std::to_string(k) + ".bin")));
    s.roster = is::test::records_from<RosterRecord>(is::test::file_bytes(dir / ("ish-" + tag + "-roster.bin")));
    s.directory = is::test::file_bytes(dir / ("ish-" + tag + "-dir.bin"));
    // The runs before v1 kept the current record only, which is every record of a game with one.
    s.directories = is::test::file_bytes(dir / ("ish-" + tag + "-dirall.bin"));
    if (s.directories.empty() && s.g.word(0x94a4) == 1) s.directories = s.directory;
    return s;
}

// The first runs of a restored game kept the roster without its last record. Every saved game of the
// digest holds the same three records, which v1 has whole.
inline void complete_roster(Snapshot& before) {
    const std::size_t held = static_cast<std::size_t>(before.g.word(0x931a)) + 1;
    if (before.roster.empty() || before.roster.size() >= held) return;
    const auto whole = is::test::records_from<RosterRecord>(is::test::file_bytes(hd::run_dir("v1", "setup-0001") / "ish-N-roster.bin"));
    for (std::size_t r = before.roster.size(); r < held && r < whole.size(); ++r) before.roster.push_back(whole[r]);
}

// The run's INI value; empty when absent.
inline std::string ini_value(const fs::path& dir, const std::string& key) {
    std::ifstream f(dir / "INSPACE.INI");
    std::string line;
    while (std::getline(f, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind(key + "=", 0) == 0) return line.substr(key.size() + 1);
    }
    return {};
}

// A recorded first wave: the seeds and states are setup-0001.md's "The seeds from Enter to the
// first frame", S0, S1, S2 and S3, and the same of another digest. The briefing draws nothing, so the
// wave's start draws from the briefing's seed.
struct Recording {
    const char* name = nullptr;
    std::uint16_t enter_seed = 0;
    std::uint32_t after_first_run = 0;
    std::uint32_t after_set_up = 0;  // 0 where the digest has none
    std::uint16_t briefing_seed = 0;
    const char* digest = "setup-0001";

    fs::path dir() const { return hd::run_dir(name, digest); }
    std::string title() const { return std::string(digest) + "/" + name; }
};

// The drawing side of a new game's entry: the chain's own pictures.
class EntryHost final : public RescaleHost {
public:
    EntryHost(Blitter& out, ImageSlotTable& images, WeaponWords& words) : out_(out), images_(images), words_(words) {}
    Blitter* blitter() override { return &out_; }
    ImageSlotTable* images() override { return &images_; }
    void fill_weapon_words() override { is::hud::fill_weapon_words(-1, words_); }  // the registered edition

private:
    Blitter& out_;
    ImageSlotTable& images_;
    WeaponWords& words_;
};

// The set-up of one wave on the port.
struct Chain {
    nav::MemFs files;
    nav::Walker walker{files};
    FixtureIcons icons;
    is::shell::Rng rng;
    World w;
    ChainRoster roster;
    SetupHost host{rng, walker, icons};
    std::uint32_t after_first_run = 0;
    ViewState view;

    Chain(const is::assets::AssetStore& store, const std::string& main_ship) : roster(w, rng, store, main_ship) {
        REQUIRE(is::test::load_master(roster));
        files.add_drive('E');
        for (const Program& p : kFixture) files.add_file(p.path);
        set_world_rng(w, rng);
        host.ship_setup = [this](World& wd) { (void)build_wave_roster(wd, roster, -1); };
        host.design_type = [this](int design) { return design_team(w, design); };
        host.hazard_image = [this](World& wd, const HazardImageRequest& r) -> std::optional<std::int16_t> {
            HazardImageContext c{roster.blit, roster.images, wd.hazard_keys, wd.classes, roster.renderer(), 0, wd.size};
            return build_hazard_image(c, r);
        };
        host.hazard_weapon_image = [this](int weapon) { roster.load_weapon(weapon); };
        host.evict_hazard_images = [this](World& wd) {
            evict_hazard_images(roster.blit, roster.images, wd.hazard_keys, wd.classes, wd.hazard_class);
        };
        host.recentre = [this](World& wd) {
            view.play_w = wd.W;
            view.play_h = wd.H;
            view.shift = wd.shift;
            const ObjectRecord& player = wd.pools.rec(kPoolShips, wd.player);
            ViewInputs in;
            in.player_x = player.x;
            in.player_y = player.y;
            in.wave_kind = wd.kind;
            recentre(view, in);
        };
    }
    Chain(const Chain&) = delete;
    Chain& operator=(const Chain&) = delete;

    // The game as `before` holds it, with what Enter wrote as `entered` holds it.
    void take(const Snapshot& before, const Snapshot& entered) {
        power_on(w);
        is::test::settings_from(w, before.g);
        is::test::game_words_from(w, before.g);
        is::test::roster_tables_from(w, before.g);
        w.roster = before.roster;
        is::test::directories_from(w, before.directories);
        is::test::handover_from(w, entered.g);
        w.directory_icons = entered.g.word(0x94a6);
    }
    // The game as the debriefing of the wave before holds it, its objects included.
    void take_after_wave(const Snapshot& debriefing, const Snapshot& entered) {
        take(debriefing, entered);
        for (int k = 0; k < static_cast<int>(debriefing.pools.size()); ++k) {
            const auto& records = debriefing.pools[static_cast<std::size_t>(k)];
            w.pools.resize(k, debriefing.g.word(0x92ec + 2 * k));
            w.pools.set_in_use(k, debriefing.g.word(0x9406 + 2 * k));
            for (int i = 0; i < w.pools.records(k) && i < static_cast<int>(records.size()); ++i)
                w.pools.rec(k, i) = records[static_cast<std::size_t>(i)];
        }
        for (int k = 0; k < kPool8Max; ++k)
            for (int off = 0; off < 0x34; off += 2)
                w.pool8[static_cast<std::size_t>(k)].at(off) = debriefing.g.word(0x3d50 + 0x34 * k + off);
    }
    // The Enter click after a wave: the load runs once, in the briefing's entry.
    void next_wave(std::uint16_t seed) {
        rng.srand(seed);
        enter_briefing(w, host);
    }
    // The Enter click in the Navigation window of a fresh game, C0 to C7.
    void first_wave(std::uint16_t seed) {
        rng.srand(seed);
        EntryHost entry(roster.blit, roster.images, missile_state(w).words);
        reset_game_images(w, entry);
        state1_load(w, host);
        after_first_run = rng.state();
        new_game(w);
        enter_briefing(w, host);
    }
    // The end of the briefing, C11 to C13.
    void start(std::uint16_t seed) {
        rng.srand(seed);
        start_wave(w, host);
    }
};

// ---- the comparison

// Every word that differs, named, with both values.
struct Differences {
    std::vector<std::string> lines;
    void word(const std::string& what, int port, int original) {
        if (port != original)
            lines.push_back(what + ": port " + std::to_string(port) + ", original " + std::to_string(original));
    }
    void at(const std::string& what, int off, int port, int original) {
        char hex[24] = {};
        std::snprintf(hex, sizeof hex, " +0x%02x", static_cast<unsigned>(off));
        word(what + hex, port, original);
    }
    std::string text() const {
        std::string all;
        for (const std::string& line : lines) all += "\n  " + line;
        return all;
    }
};

// Both records word by word, but for the words `skip` names.
template <class Rec, class Skip>
void compare_records(Differences& d, const std::string& what, const Rec& port, const Rec& original, Skip skip) {
    for (int off = 0; off + 1 < static_cast<int>(sizeof(Rec)); off += 2)
        if (!skip(off)) d.at(what, off, record_word(port, off), record_word(original, off));
}

// The words of an object that are the process's and not the wave's: the DC, bitmap and palette
// handles and the code pointers.
inline bool object_word_of_the_process(int off) { return (off >= 0x3a && off <= 0x40) || (off >= 0x5e && off <= 0x68) || off == 0x6e; }
// The time words of a ship: the lock-out +0x84 and the refresh of its displays +0x156. The time of its entry, +0x88, is
// compared.
inline bool ship_time_word(int off) { return off == 0x84 || off == 0x86 || off >= 0x156; }

inline void compare_generator_words(Differences& d, const World& w, const hd::Dump& g) {
    d.word("the kind DGROUP:0x9320", w.kind, g.word(0x9320));
    d.word("the budget DGROUP:0x932a", w.budget, g.word(0x932a));
    d.word("the spent budget DGROUP:0x992", w.budget_spent, g.word(0x992));
    d.word("the opponents DGROUP:0x9338", w.opponents, g.word(0x9338));
    d.word("the teammates DGROUP:0x9336", w.teammates, g.word(0x9336));
    d.word("the level DGROUP:0x9334", w.score_level, g.word(0x9334));
    d.word("the defenders DGROUP:0x932e", w.pool2_units, g.word(0x932e));
    d.word("the gates DGROUP:0x9318", w.gates, g.word(0x9318));
    d.word("the places DGROUP:0x9344", w.place_count, g.word(0x9344));
    d.word("the wave DGROUP:0x91f8", w.wave, g.word(0x91f8));
    d.word("the violence DGROUP:0x9432", w.violence, g.word(0x9432));
    for (std::size_t k = 0; k < w.avengers.size(); ++k)
        d.word("avenger entry " + std::to_string(k), w.avengers[k], g.word(0x4f1c + 2 * static_cast<int>(k)));
    for (std::size_t k = 0; k < w.killers.size(); ++k)
        d.word("killers' entry " + std::to_string(k), w.killers[k], g.word(0x4eec + 2 * static_cast<int>(k)));
    for (int k = 0; k < 5; ++k) d.word("category " + std::to_string(k), w.categories[static_cast<std::size_t>(k)], g.word(0x933a + 2 * k));
    for (int k = 0; k < 2; ++k) {
        const std::size_t u = static_cast<std::size_t>(k);
        d.word("the gun class DGROUP:0x4ed4", w.hazard_class[u], g.word(0x4ed4 + 2 * k));
        d.word("the gun count DGROUP:0x4ee0", w.gun_counts[u], g.word(0x4ee0 + 2 * k));
        d.word("the block count DGROUP:0x4ee4", w.block_counts[u], g.word(0x4ee4 + 2 * k));
        d.word("the block class DGROUP:0x4ee8", w.block_classes[u], g.word(0x4ee8 + 2 * k));
    }
}

// The hazards' side table, the special places and the icons with their programs.
inline void compare_tables(Differences& d, World& w, const hd::Dump& g) {
    for (int k = 0; k < w.pools.in_use(kPoolGatePosts) && k < kPool8Max; ++k)
        for (int off = 0; off < 0x34; off += 2)
            if (off != HazardEntryLayout::kImageSlot)  // the picture's slot, by the pictures an earlier wave left
                d.at("hazard entry " + std::to_string(k), off, w.pool8[static_cast<std::size_t>(k)].at(off), g.word(0x3d50 + 0x34 * k + off));
    for (int q = 0; q < w.place_count; ++q) {
        const SpecialPlace& p = w.places[static_cast<std::size_t>(q)];
        const std::array<std::int16_t, 8> words{p.first, p.end, p.radius, p.icon, p.type, p.x, p.y, p.rate};
        for (int j = 0; j < 8; ++j) d.at("place " + std::to_string(q), 2 * j, words[static_cast<std::size_t>(j)], g.word(0x4f2c + 0x10 * q + 2 * j));
    }
    d.word("the icons placed DGROUP:0x9202", w.icons_placed, g.word(0x9202));
    d.word("the icons counted DGROUP:0x91fa", w.icons_a, g.word(0x91fa));
    for (int s = 0; s < kIconRecords; ++s) {
        const IconRecord& icon = w.icons[static_cast<std::size_t>(s)];
        d.word("the number of icon " + std::to_string(s), icon.number, g.word(0x57ae + 0x23 * s));
        if (icon.number >= 0 && icon.name != g.cstr(0x57b4 + 0x23 * s, 13)) d.lines.push_back("the program of icon " + std::to_string(s));
    }
}

// The directory's record but for its path, which Enter writes.
inline void compare_directory(Differences& d, World& w, const std::vector<std::uint8_t>& original) {
    if (original.size() != kDirRecordSize) return;
    for (int off = 0; off < static_cast<int>(kDirRecordSize); ++off)
        if (off < nav::kDirPath || off >= nav::kDirResidents)
            d.at("the directory's record", off, w.dir().byte(static_cast<std::size_t>(off)), original[static_cast<std::size_t>(off)]);
}

// The objects of every pool in use.
inline void compare_objects(Differences& d, const World& w, const Snapshot& o) {
    for (int k = 0; k < static_cast<int>(o.pools.size()); ++k) {
        const std::string pool = "pool " + std::to_string(k);
        d.word(pool + " in use", w.pools.in_use(k), o.g.word(0x9406 + 2 * k));
        d.word(pool + " allocated", w.pools.allocated(k), o.g.word(0x92ec + 2 * k));
        const auto& original = o.pools[static_cast<std::size_t>(k)];
        const int n = std::min<int>({w.pools.records(k), w.pools.in_use(k), static_cast<int>(original.size())});
        for (int i = 0; i < n; ++i)
            compare_records(d, pool + " record " + std::to_string(i), w.pools.rec(k, i), original[static_cast<std::size_t>(i)],
                            object_word_of_the_process);
    }
}

inline void compare_ships(Differences& d, World& w, const Snapshot& o) {
    d.word("the last ship DGROUP:0x9316", w.last_ship, o.g.word(0x9316));
    d.word("the roster's last DGROUP:0x931a", static_cast<int>(w.roster.size()) - 1, o.g.word(0x931a));
    d.word("the score of the last new ship DGROUP:0x95b4", w.new_ship_score, o.g.word(0x95b4));
    d.word("the score of the last known ship DGROUP:0x95b2", w.known_ship_score, o.g.word(0x95b2));
    // The placement of a new game's first wave selects the player's weapon (seg9:0x6951-0x6963,
    // ship word +0x18); the port's HUD does it at the wave's start.
    const bool weapon_selected = w.wave == 1;
    for (int i = 0; i <= w.last_ship && i < kShipCount; ++i) {
        ShipRecord original{};
        for (int off = 0; off < static_cast<int>(kShipRecordSize); ++off)
            set_record_byte(original, off, o.g.byte(0x7090 + static_cast<int>(kShipRecordSize) * i + off));
        compare_records(d, "ship " + std::to_string(i), w.ship(i), original, [&](int off) {
            return ship_time_word(off) || (off == 0x18 && weapon_selected && i == w.player);
        });
    }
    // The first record's name is the pilot's. The roster files of r1, r2 and r3b lack their last record,
    // which is therefore not compared.
    for (std::size_t r = 0; r < w.roster.size() && r < o.roster.size(); ++r)
        compare_records(d, "roster record " + std::to_string(r), w.roster[r], o.roster[r],
                        [r](int off) { return r == 0 && off >= rosw::kTeam && off < rosw::kWing0; });
}

inline Differences compare(World& w, const Snapshot& o) {
    Differences d;
    compare_generator_words(d, w, o.g);
    compare_tables(d, w, o.g);
    compare_directory(d, w, o.directory);
    compare_objects(d, w, o);
    compare_ships(d, w, o);
    return d;
}

// The start of the wave: the stars, the ships' places and the first view, against the first
// snapshot of state 1. No frame has run in it.
inline Differences compare_start(const Chain& c, const Snapshot& o) {
    Differences d;
    const World& w = c.w;
    const hd::Dump& g = o.g;
    d.word("the frame counter DGROUP:0x1e68", g.word(0x1e68), 0);
    d.word("the stars DGROUP:0x9152", w.star_count, g.word(0x9152));
    for (int k = 0; k < std::min<int>(w.star_count, static_cast<int>(w.stars.size())); ++k) {
        const Star& star = w.stars[static_cast<std::size_t>(k)];
        const std::string name = "star " + std::to_string(k);
        d.word(name + " x", star.x, g.word(0x2398 + 4 * k));
        d.word(name + " y", star.y, g.word(0x239a + 4 * k));
        d.word(name + " colour", static_cast<int>(star.colour), static_cast<int>(g.dword(0x2f04 + 4 * k)));
        d.word(name + " speed", star.speed, g.byte(0x91d4 + k));
        d.word(name + " phase", star.phase, g.byte(0x91e6 + k));
        d.word(name + " on", star.on, g.byte(0x91c2 + k));
    }
    d.word("the wave's event DGROUP:0x913e", w.wave_event_pending, g.word(0x913e));
    d.word("the view's left DGROUP:0x2400", c.view.x0, g.word(0x2400));
    d.word("the view's top DGROUP:0x2402", c.view.y0, g.word(0x2402));
    d.word("the view's right DGROUP:0x2404", c.view.x1, g.word(0x2404));
    d.word("the view's bottom DGROUP:0x2406", c.view.y1, g.word(0x2406));
    // A snapshot whose generator state is not the repaint's seed yet read DGROUP while the ships
    // were still being placed, and the pools after it.
    const bool dgroup_in_the_loop = g.dword(0x144c) > 0xffff;
    const auto& ships = o.pools[kPoolShips];
    for (int i = 0; i <= w.last_ship && i < static_cast<int>(ships.size()); ++i) {
        const ObjectRecord &port = w.pools.rec(kPoolShips, i), &original = ships[static_cast<std::size_t>(i)];
        const std::string name = "ship " + std::to_string(i);
        d.word(name + " x", port.x, original.x);
        d.word(name + " y", port.y, original.y);
        d.word(name + " vx", port.vx, original.vx);
        d.word(name + " vy", port.vy, original.vy);
        d.word(name + " state", port.state, original.state);
        if (dgroup_in_the_loop) continue;
        d.word(name + " called for", w.ships[static_cast<std::size_t>(i)].called_for,
               is::s8(g.byte(0x7090 + static_cast<int>(kShipRecordSize) * i + 0xcd)));
    }
    return d;
}

inline const is::assets::AssetStore* store_or_skip() {
    static const std::unique_ptr<is::assets::AssetStore> store = [] {
        const fs::path dir = is::test::original_dir();
        return dir.empty() ? nullptr : std::make_unique<is::assets::AssetStore>(dir);
    }();
    return store.get();
}

// A write into the running original between the Navigation window and Enter, done to the World.
using Poke = std::function<void(World&)>;

struct Replay {
    std::unique_ptr<Chain> chain;
    std::optional<Snapshot> finished;
};

// The first wave of a recorded run from its Enter seed; empty, with a message, without the files.
inline Replay first_wave_of(const Recording& r, const Poke& poke = {}) {
    const fs::path dir = r.dir();
    const is::assets::AssetStore* store = store_or_skip();
    if (dir.empty() || store == nullptr) {
        const std::string skipped = r.title() + " or the game's files absent: skipped";
        MESSAGE(skipped);
        return {};
    }
    auto before = read_snapshot(dir, "N");
    Replay out;
    out.finished = read_snapshot(dir, "B0");
    REQUIRE(before);
    REQUIRE(out.finished);
    complete_roster(*before);
    out.chain = std::make_unique<Chain>(*store, ini_value(dir, "MainShip"));
    out.chain->take(*before, *out.finished);
    if (poke) poke(out.chain->w);
    out.chain->first_wave(r.enter_seed);
    is::test::check_invariants(out.chain->w, false);
    return out;
}

// The wave's start from the briefing's seed.
inline void check_start(Chain& c, std::uint16_t briefing_seed, const fs::path& dir, const std::string& tag) {
    const auto started = read_snapshot(dir, tag);
    REQUIRE(started);
    c.start(briefing_seed);
    const Differences d = compare_start(c, *started);
    CHECK_MESSAGE(d.lines.empty(), d.text());
    is::test::check_invariants(c.w, true);
}

inline std::unique_ptr<Chain> check_first_wave(const Recording& r, const Poke& poke = {}) {
    const std::string where = r.title();
    INFO(where);
    Replay replay = first_wave_of(r, poke);
    if (!replay.chain) return nullptr;
    CHECK(replay.chain->after_first_run == r.after_first_run);
    if (r.after_set_up != 0) CHECK(replay.chain->rng.state() == r.after_set_up);
    const Differences d = compare(replay.chain->w, *replay.finished);
    CHECK_MESSAGE(d.lines.empty(), d.text());
    check_start(*replay.chain, r.briefing_seed, r.dir(), "W0");
    return std::move(replay.chain);
}

// A wave after the first of a gate run: the game is taken over from the snapshot of the debriefing
// before it, on the port that made the waves before, so that what a process keeps is there (the
// class table and the pictures).
struct LaterWave {
    const char* debriefing = nullptr;  // the snapshot of the wave before
    const char* round = nullptr;       // the prefix of the wave's snapshots
    std::uint16_t seed = 0;            // the repaint's (setup-0001.md, S0 of the round)
    std::uint32_t after_set_up = 0;    // S2
    std::uint16_t briefing_seed = 0;   // S3
};

inline void check_gate_run(const Recording& first, const std::vector<LaterWave>& later) {
    const Replay replay = first_wave_of(first);
    if (!replay.chain) return;
    const fs::path dir = first.dir();
    for (const LaterWave& l : later) {
        const std::string where = first.title() + " " + l.round;
        INFO(where);
        const auto debriefing = read_snapshot(dir, l.debriefing);
        const auto wave = read_snapshot(dir, std::string(l.round) + "B0");
        REQUIRE(debriefing);
        REQUIRE(wave);
        replay.chain->take_after_wave(*debriefing, *wave);
        replay.chain->next_wave(l.seed);
        is::test::check_invariants(replay.chain->w, false);
        CHECK(replay.chain->rng.state() == l.after_set_up);
        const Differences d = compare(replay.chain->w, *wave);
        CHECK_MESSAGE(d.lines.empty(), d.text());
        check_start(*replay.chain, l.briefing_seed, dir, std::string(l.round) + "W0");
    }
}

}  // namespace is::test::set_up_chain
