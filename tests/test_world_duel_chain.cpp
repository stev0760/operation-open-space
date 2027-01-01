// The ships of the recorded duels (docs/re/races.md "The duel's opponents", "The opponents' orders"): the whole set-up
// of a duel in Dodge City with one, two and three opponents, from the seed of the Enter click (set_up_chain.h), against
// the snapshots of oracle/digests/duel-0001.md. The comparison covers every object, ship and roster record and the two
// score words; the opponents, their orders and their target words are named here besides. Skipped without the bulk or
// the game's files. Portable.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "doctest.h"
#include "set_up_chain.h"

using namespace is::world;
using namespace is::test::set_up_chain;

namespace {

// The seeds and the states of duel-0001.md: every run with a forced seed draws from it at Enter and at the briefing's
// end alike. The set-up's end is the generator's state in the snapshot Q.
constexpr std::uint16_t kForcedSeed = 0x1a21;
constexpr std::uint32_t kForcedFirstRun = 0x5915fb2e;
Recording forced(const char* run, std::uint32_t after_set_up) {
    return {run, kForcedSeed, kForcedFirstRun, after_set_up, kForcedSeed, "duel-0001"};
}

// One opponent of a duel as the recordings hold it.
struct Opponent {
    const char* design = nullptr;
    std::int16_t team = 0;
};

// The ships 1 ... n of a duel: new records of the roster one after another, each with the order to attack the player.
void check_opponents(Chain* chain, const std::vector<Opponent>& expected, int first_record) {
    if (chain == nullptr) return;
    const World& w = chain->w;
    REQUIRE(w.last_ship == static_cast<int>(expected.size()));
    for (std::size_t k = 0; k < expected.size(); ++k) {
        const int i = static_cast<int>(k) + 1;
        CAPTURE(i);
        const ShipRecord& s = w.ships[static_cast<std::size_t>(i)];
        CHECK(s.roster_index == first_record + static_cast<int>(k));
        const RosterRecord& r = w.roster.at(static_cast<std::size_t>(s.roster_index));
        CHECK(chain->roster.shp.records.at(static_cast<std::size_t>(r.shp)).name == expected[k].design);
        CHECK(design_team(w, s.design_index) == expected[k].team);
        CHECK(s.order == 4);
        CHECK(s.order_pool == kPoolShips);
        CHECK(s.order_rec == w.player);
        CHECK(s.order_by == i);
        CHECK(s.target_pool == kPoolShips);
        CHECK(s.target_rec == w.player);
    }
    // The player's own order stays his.
    CHECK(w.ships[static_cast<std::size_t>(w.player)].order == 0);
}

}  // namespace

TEST_CASE("duel chain: the opponents of a forced seed, one to three [ORACLE duel-0001]") {
    for (const char* run : {"d1", "d1b"}) check_opponents(check_first_wave(forced(run, 0x07fec4e9)).get(), {{"MIG 29", 1}}, 3);
    check_opponents(check_first_wave(forced("d2", 0xcf2c1369)).get(), {{"SKY TALON", 0}, {"SKY TALON", 0}}, 3);
    check_opponents(check_first_wave(forced("d3", 0xc2235dca)).get(), {{"CANADIAN", 4}, {"SKY TALON", 0}, {"VIPER", 5}}, 3);
}

TEST_CASE("duel chain: the opponents of the clock's seeds [ORACLE duel-0001]") {
    for (const Recording& r : std::vector<Recording>{{"u1", 0x9382, 0xb9397a24, 0x90ddc8ec, 0x9b82, "duel-0001"},
                                                     {"u2", 0xa0e9, 0x6dd723f9, 0xc63d2bf1, 0xa8ea, "duel-0001"},
                                                     {"u3", 0xadac, 0x8bd23c07, 0x9359b50e, 0xb5bd, "duel-0001"}})
        (void)check_first_wave(r);
}
