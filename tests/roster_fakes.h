// Test helper: a RosterHost on the original's MASTER files, for the tests that build a wave's ships
// (src/world/roster_build.h). The files come from IS_ORIGINAL_DIR.
#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "formats/ships.h"
#include "shell/rng.h"
#include "world/roster_build.h"

namespace is::test {

using world::design_fill_portable;
using world::RosterHost;
using world::SlotWords;
using world::World;

inline std::vector<std::uint8_t> read_all(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
inline std::filesystem::path original_dir() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    std::error_code ec;
    if (v && *v && std::filesystem::exists(std::filesystem::path(v) / "MASTER.SHP", ec)) return std::filesystem::path(v);
    return {};
}

// The default [Teams] names of INSPACE.INI (Team1 ... Team8) [BYTES INSPACE.INI].
inline constexpr const char* kTeams[8] = {"AVENGERS", "PREDATORS", "FUZZY ONES", "PIRATES", "KNIGHTS", "SPEED DEMONS", "RENEGADES", "ENFORCERS"};

struct FakeHost : RosterHost {
    is::fmt::MasterShp shp;
    is::fmt::MasterBod bod;
    is::shell::Rng r;
    std::array<SlotWords, 8> slots{};
    std::vector<int> freed, bought, tails;
    std::vector<std::string> todos;
    int fills = 0;
    const is::fmt::MasterShp& ships() override { return shp; }
    const is::fmt::MasterBod& bodies() override { return bod; }
    is::shell::Rng& rng() override { return r; }
    std::string main_ship() override { return "TRANSFORMER"; }
    std::string pilot() override { return "PILOT"; }
    std::string team_name(int t) override { return t >= 0 && t < 8 ? kTeams[t] : ""; }
    SlotWords slot_words(int j) override { return slots[static_cast<std::size_t>(j)]; }
    void set_slot_words(int j, const SlotWords& v) override { slots[static_cast<std::size_t>(j)] = v; }
    void slot_free(int j) override {
        freed.push_back(j);
        slots[static_cast<std::size_t>(j)] = SlotWords{};
    }
    void design_fill(World& w, int i, int s) override {
        ++fills;
        design_fill_portable(w, i, shp.records[static_cast<std::size_t>(s)], bod, 0);
    }
    void purchases(World&, int i) override { bought.push_back(i); }
    void ship_tail(World&, int i) override { tails.push_back(i); }
    void todo(const std::string& what, const char*) override { todos.push_back(what); }
};

inline bool load_master(FakeHost& h) {
    const std::filesystem::path dir = original_dir();
    if (dir.empty()) return false;
    const auto s = read_all(dir / "MASTER.SHP");
    const auto b = read_all(dir / "MASTER.BOD");
    h.shp = is::fmt::parse_master_shp(s.data(), s.size());
    h.bod = is::fmt::parse_master_bod(b.data(), b.size());
    return h.shp.records.size() > 88;
}

}  // namespace is::test
