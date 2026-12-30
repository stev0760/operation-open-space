// The debug mode's switches on the port's command line (src/shell/options.h, ADR 0018 decision 8).
#include <cstdint>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "debug_temp_file.h"
#include "doctest.h"
#include "shell/options.h"
#include "shell/seed_word.h"

using namespace is::shell;
namespace fs = std::filesystem;

namespace {

using Args = std::vector<std::filesystem::path>;

std::string error_of(const Args& args) { return parse_options(args).error; }

// A line that starts a debug run, with more behind it.
Args run_with(const Args& more) {
    Args args = {"--ini", "run/INSPACE.INI", "--script", "run/a.txt"};
    args.insert(args.end(), more.begin(), more.end());
    return args;
}

}  // namespace

TEST_CASE("debug options: every switch reaches its member") {
    const OptionsResult r = parse_options({"--game", "game", "--ini", "run/INSPACE.INI", "--script", "run/a.txt",
                                           "--state-log", "run/a.log", "--record", "run/a.rec", "--seed", "BEEF",
                                           "--window", "--pace", "25", "--trial-day", "14"});
    CHECK(r.error.empty());
    CHECK(r.unattended);
    REQUIRE(r.options.script);
    CHECK(r.options.script->filename() == "a.txt");
    REQUIRE(r.options.state_log);
    CHECK(r.options.state_log->filename() == "a.log");
    REQUIRE(r.options.record);
    CHECK(r.options.record->filename() == "a.rec");
    REQUIRE(r.options.seed);
    CHECK(*r.options.seed == 0xbeef);
    CHECK(r.options.window);
    REQUIRE(r.options.pace);
    CHECK(*r.options.pace == 25);
    REQUIRE(r.options.trial_day);
    CHECK(*r.options.trial_day == 14);
#ifdef _WIN32
    CHECK(r.options.script->is_absolute());
#endif
}

TEST_CASE("debug options: a line without them leaves every one unset") {
    const OptionsResult r = parse_options({"--ini", "a.ini"});
    CHECK(r.error.empty());
    CHECK_FALSE(r.unattended);
    CHECK_FALSE(r.options.script);
    CHECK_FALSE(r.options.state_log);
    CHECK_FALSE(r.options.record);
    CHECK_FALSE(r.options.seed);
    CHECK_FALSE(r.options.window);
    CHECK_FALSE(r.options.pace);
    CHECK_FALSE(r.options.trial_day);
}

TEST_CASE("debug options: the state log, the seed and the trial's day work in a player's run") {
    const OptionsResult r = parse_options({"--state-log", "a.log", "--seed", "1", "--trial-day", "3"});
    CHECK(r.error.empty());
    CHECK_FALSE(r.unattended);
    CHECK(r.options.seed == std::uint16_t{1});
    CHECK(r.options.trial_day == 3);
    CHECK(parse_options({"--trial-day", "15"}).options.trial_day == 15);
}

TEST_CASE("debug options: switches that make no sense together say why") {
    CHECK(error_of({"--script", "a"}) == "--script needs --ini: a debug run writes beside that file");
    CHECK(error_of({"--script", "a", "--install", "s"}) == "--script and --install exclude each other");
    CHECK(error_of({"--record", "a"}) == "--record needs --script");
    CHECK(error_of({"--ini", "i", "--record", "a"}) == "--record needs --script");
    CHECK(error_of({"--window"}) == "--window needs --script");
    CHECK(error_of(run_with({"--pace", "2"})) == "--pace needs --window");
    CHECK(error_of({"--pace", "2"}) == "--pace needs --window");
    CHECK(error_of({"--state-log", "a", "--install", "s"}) == "--state-log and --install exclude each other");
    CHECK(error_of({"--seed", "1", "--install", "s"}) == "--seed and --install exclude each other");
    CHECK(error_of({"--trial-day", "1", "--install", "s"}) == "--trial-day and --install exclude each other");
    CHECK(error_of({"--install", "s", "--game", "g"}) == "--install and --game exclude each other");
    CHECK(error_of({"--to", "d"}) == "--to needs --install");
    CHECK(error_of({"--install", "s", "--to", "d", "--ini", "i"}).empty());
}

TEST_CASE("debug options: two switches cannot name one file") {
    CHECK(error_of({"--ini", "a", "--script", "a"}) == "--ini and --script name the same file");
    CHECK(error_of(run_with({"--state-log", "run/a.txt"})) == "--script and --state-log name the same file");
    CHECK(error_of(run_with({"--record", "run/x/../a.txt"})) == "--script and --record name the same file");
    CHECK(error_of(run_with({"--state-log", "o", "--record", "o"})) == "--state-log and --record name the same file");
    CHECK(error_of({"--ini", "i", "--state-log", "i"}) == "--ini and --state-log name the same file");
}

TEST_CASE("debug options: one file under two names is one file") {
    const DebugTempFile temp;  // for a directory that exists and a name of its own
    const fs::path file = temp.path;
    const auto line = [](const fs::path& ini, const fs::path& log) {
        return error_of({"--ini", ini, "--state-log", log});
    };
    const std::string same = "--ini and --state-log name the same file";
    // Neither exists yet: the way to the directory differs.
    CHECK(line(file, file.parent_path() / "." / file.filename()) == same);
    CHECK(line(file, file.parent_path() / "other.log").empty());
#ifdef _WIN32
    std::wstring shouted = file.wstring();
    for (wchar_t& c : shouted) c = static_cast<wchar_t>(std::towupper(c));
    CHECK(line(file, shouted) == same);
    CHECK(line(L"C:\\no such\\Inspace.ini", L"c:\\NO SUCH\\INSPACE.INI") == same);
#else
    CHECK(line("/no such/Inspace.ini", "/no such/INSPACE.INI").empty());
    const fs::path link = file.parent_path() / (file.filename().string() + ".link");
    fs::create_directory_symlink(file.parent_path(), link);
    CHECK(line(file, link / file.filename()) == same);
    {
        std::ofstream(file) << "x";
    }
    const fs::path to_file = link / (file.filename().string() + ".other");
    fs::create_symlink(file, to_file);
    CHECK(line(file, to_file) == same);
    fs::remove(to_file);
    fs::remove(link);
#endif
}

TEST_CASE("debug options: a file lies in a directory or below it") {
    const fs::path dir = fs::temp_directory_path();
    CHECK(lies_in(dir / "a.txt", dir));
    CHECK(lies_in(dir / "no such" / "deeper" / "a.txt", dir));
    CHECK(lies_in(dir / "x" / ".." / "a.txt", dir));
    CHECK_FALSE(lies_in(dir / ".." / "a.txt", dir));
    CHECK_FALSE(lies_in(dir.root_path() / "a.txt", dir));
    CHECK_FALSE(lies_in(dir / "a.txt", dir / "no such"));
    CHECK_FALSE(lies_in("", dir));
}

TEST_CASE("debug options: a missing, repeated or bad value") {
    for (const char* const name : {"--script", "--state-log", "--record", "--seed", "--pace", "--trial-day"})
        CHECK(error_of({name}) == std::string(name) + " needs a value");
    for (const char* const name : {"--script", "--state-log", "--record"})
        CHECK(error_of({name, "a", name, "b"}) == std::string(name) + " given twice");
    CHECK(error_of({"--seed", "1", "--seed", "1"}) == "--seed given twice");
    CHECK(error_of({"--pace", "1", "--pace", "1"}) == "--pace given twice");
    CHECK(error_of({"--trial-day", "1", "--trial-day", "1"}) == "--trial-day given twice");
    CHECK(error_of({"--window", "--window"}) == "--window given twice");
    CHECK(error_of({"--Script", "a"}) == "unknown argument: --Script");

    for (const char* const pace : {"0", "1001", "-1", "+5", "2.5", "1x", "", " 1", "0x10", "99999999999"})
        CHECK(error_of(run_with({"--window", "--pace", pace})) == "--pace is not a number from 1 to 1000");
    for (const char* const pace : {"1", "1000", "007"}) CHECK(error_of(run_with({"--window", "--pace", pace})).empty());

    for (const char* const day : {"0", "32768", "-1", "+5", "2.5", "1x", "", " 1", "0x10", "99999999999"})
        CHECK(error_of({"--trial-day", day}) == "--trial-day is not a number from 1 to 32767");
    for (const char* const day : {"1", "14", "32767", "007"}) CHECK(error_of({"--trial-day", day}).empty());

    for (const char* const seed : {"", "g", "12345", "0x1", "-1", " 1", "1 ", "00001"})
        CHECK(error_of({"--seed", seed}) == "--seed is not one to four hex digits");
    CHECK(seed_word("0") == std::uint16_t{0});
    CHECK(seed_word("ffff") == std::uint16_t{0xffff});
    CHECK(seed_word("00aB") == std::uint16_t{0xab});
}

TEST_CASE("debug options: a line with --script is unattended however it is wrong") {
    CHECK(parse_options({"--script"}).unattended);
    CHECK(parse_options({"--nonsense", "--script", "a"}).unattended);
    CHECK(parse_options({"--ini", "--script"}).unattended);
    CHECK_FALSE(parse_options({"--nonsense"}).unattended);
}
