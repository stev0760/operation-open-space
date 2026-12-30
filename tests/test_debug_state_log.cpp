// The state log of a run (src/debug/state_log.h): its lines byte for byte, when a step writes one,
// and what ends a wave. tools/debug/compare_state_logs.py reads the same text
// (re/tests/test_compare_state_logs.py). Portable.
#include "debug/state_log.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

#include "doctest.h"
#include "shell/game_state.h"

namespace {

namespace shell = is::shell;
namespace fs = std::filesystem;
using is::debug::StateLog;

const std::string kHead =
    "open-space state log 1\n"
    "parts random objects ships effects wave roster directories icons scenery shots pilots modules flight visit\n";

// A file of the test's own, gone with it.
class LogFile {
public:
    explicit LogFile(const std::string& name) : path_(fs::temp_directory_path() / ("is-state-log-" + name + ".txt")) { remove(); }
    ~LogFile() { remove(); }
    LogFile(const LogFile&) = delete;
    LogFile& operator=(const LogFile&) = delete;
    const fs::path& path() const { return path_; }
    std::string text() const {
        std::ifstream in(path_, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

private:
    void remove() const {
        std::error_code ignored;
        fs::remove(path_, ignored);
    }
    fs::path path_;
};

// The digests n, n + 1, ...
is::world::WorldDigest digests_from(std::uint32_t n) {
    is::world::WorldDigest d{};
    for (std::uint32_t& each : d) each = n++;
    return d;
}
const std::string kFromZero =
    " 00000000 00000001 00000002 00000003 00000004 00000005 00000006 00000007 00000008 00000009 0000000a 0000000b 0000000c 0000000d\n";

// The lines of `text` that begin with `kind`.
std::vector<std::string> lines_of(const std::string& text, char kind) {
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t end = text.find('\n', at);
        if (text[at] == kind) out.push_back(text.substr(at, end - at));
        at = end == std::string::npos ? text.size() : end + 1;
    }
    return out;
}

}  // namespace

TEST_CASE("debug state log: a step without a frame and in the same state writes nothing") {
    const StateLog log;
    CHECK_FALSE(log.wants({100, 0, 0}));
    CHECK(log.wants({100, 1, 0}));
    CHECK(log.wants({100, 0, 3}));
}

TEST_CASE("debug state log: the version, the parts, a frame, a change of state, a wave's end and the run's end") {
    const LogFile file("lines");
    StateLog log;
    REQUIRE(log.open(file.path()));
    CHECK(file.text() == kHead);
    log.step({1000, 1, shell::kWave}, digests_from(0), {});
    log.step({1000, 1, shell::kWave}, digests_from(0), {});  // nothing new
    CHECK_FALSE(log.wants({1027, 1, shell::kWave}));
    CHECK(log.wants({1027, 2, shell::kWave}));
    is::world::WaveSummary w;
    w.wave = 3;
    w.seconds = 61;
    w.score = 4294967295LL;
    w.credit = -150;
    w.violence = 7;
    w.ships_alive = 2;
    w.icons_left = 4;
    w.icons_captured = 5;
    w.icons_destroyed = 6;
    w.roster = 40;
    w.directories = 12;
    log.step({4294967295u, 2, shell::kDebriefing}, digests_from(0xfffffff2u), w);
    log.end("ended", {5, 2, shell::kDebriefing});
    CHECK_FALSE(log.failed());
    const std::string last =
        " fffffff2 fffffff3 fffffff4 fffffff5 fffffff6 fffffff7 fffffff8 fffffff9 fffffffa fffffffb fffffffc fffffffd fffffffe ffffffff\n";
    CHECK(file.text() == kHead + "f 1 1000 1" + kFromZero + "s 1000 0 1\n" + "f 2 4294967295 2" + last + "s 4294967295 1 2\n" +
                             "w 3 4294967295 2 seconds=61 score=4294967295 credit=-150 violence=7 ships_alive=2 icons_left=4 "
                             "icons_captured=5 icons_destroyed=6 roster=40 directories=12" +
                             last + "e ended 5 2\n");
}

TEST_CASE("debug state log: an invariant that did not hold, between its frame and the run's end") {
    const LogFile file("broken");
    StateLog log;
    REQUIRE(log.open(file.path()));
    const is::debug::LoggedStep step{1027, 1, shell::kWave};
    log.step(step, digests_from(0), {});
    is::world::Breach of_a_ship;
    of_a_ship.name = "ship-systems";
    of_a_ship.pool = 14;
    of_a_ship.rec = 2;
    of_a_ship.what = "the state log leaves the text to the program's log";
    log.broken(of_a_ship, step);
    is::world::Breach of_no_record;
    of_no_record.name = "roster-size";
    log.broken(of_no_record, step);
    log.end("broken", step);
    CHECK(file.text() == kHead + "f 1 1027 1" + kFromZero + "s 1027 0 1\nb ship-systems 1027 1 14 2\n" +
                             "b roster-size 1027 1 -1 -1\ne broken 1027 1\n");
}

TEST_CASE("debug state log: a wave ends when its screen gives way, not at the ambulance's visit or the help window") {
    const LogFile file("waves");
    StateLog log;
    REQUIRE(log.open(file.path()));
    std::uint32_t tick = 0;
    const auto goes_to = [&](int state) {
        ++tick;
        is::world::WaveSummary w;
        w.wave = state;
        log.step({tick, 0, state}, {}, w);
        return lines_of(file.text(), 'w').size();  // the log is flushed at a wave's end
    };
    CHECK(goes_to(shell::kBriefing) == 0);  // no wave has begun
    CHECK(goes_to(shell::kWave) == 0);
    CHECK(goes_to(shell::kAmbulance) == 0);
    CHECK(goes_to(shell::kWave) == 0);
    CHECK(goes_to(shell::kHelp) == 0);
    CHECK(goes_to(shell::kWave) == 0);
    CHECK(goes_to(shell::kDebriefing) == 1);
    CHECK(goes_to(shell::kBriefing) == 1);
    CHECK(goes_to(shell::kHelp) == 1);
    CHECK(goes_to(shell::kIntro) == 1);
    CHECK(goes_to(shell::kWave) == 1);
    CHECK(goes_to(shell::kAmbulance) == 1);
    CHECK(goes_to(shell::kEnding) == 2);  // the visit's other way out
    log.end("ended", {tick, 0, shell::kEnding});
    CHECK(lines_of(file.text(), 's').size() == tick);
    CHECK(lines_of(file.text(), 'f').empty());
}

TEST_CASE("debug state log: a run that was cut off keeps what was written up to the last wave's end") {
    const LogFile file("cut");
    {
        StateLog log;
        REQUIRE(log.open(file.path()));
        log.step({1, 1, shell::kWave}, {}, {});
        log.step({2, 2, shell::kGameOver}, {}, {});
        const std::string text = file.text();
        CHECK(lines_of(text, 'f').size() == 2);
        CHECK(lines_of(text, 'w').size() == 1);
        CHECK(text.back() == '\n');
    }
    CHECK(lines_of(file.text(), 'e').empty());
}

TEST_CASE("debug state log: the end closes the file, and a new log starts afresh") {
    const LogFile file("again");
    StateLog log;
    REQUIRE(log.open(file.path()));
    log.step({1, 1, shell::kWave}, {}, {});
    log.end("stuck", {9, 1, shell::kWave});
    const std::string first = file.text();
    log.step({10, 2, shell::kWave}, {}, {});
    log.end("ended", {11, 2, shell::kWave});
    CHECK(file.text() == first);
    CHECK_FALSE(log.failed());
    REQUIRE(log.open(file.path()));
    CHECK(log.wants({1, 1, shell::kIntro}));
    CHECK(file.text() == kHead);
}

TEST_CASE("debug state log: a file that cannot be made, and a disk that is full") {
    StateLog log;
    CHECK_FALSE(log.open(fs::temp_directory_path() / "is-state-log-no-such-directory" / "log.txt"));
    log.step({1, 1, shell::kWave}, {}, {});
    log.end("ended", {1, 1, shell::kWave});
    std::error_code ignored;
    if (!fs::exists("/dev/full", ignored)) return;  // Linux has a file whose every write fails
    StateLog full;
    CHECK_FALSE(full.open("/dev/full"));
    CHECK(full.failed());
}
