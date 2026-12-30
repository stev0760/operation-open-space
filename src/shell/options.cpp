#include "shell/options.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <exception>
#include <string>
#include <system_error>

#include "assets/asset_store.h"
#include "assets/game_files.h"
#include "formats/bytes.h"
#include "shell/edition.h"
#include "shell/full_path.h"
#include "shell/seed_word.h"

namespace is::shell {

namespace {

bool same(const std::filesystem::path& a, const char* b) {
    return a.native() == std::filesystem::path(b).native();
}

// The switches whose value is a path.
struct PathSwitch {
    const char* name = nullptr;
    std::optional<std::filesystem::path> Options::* value = nullptr;
};
constexpr std::array<PathSwitch, 7> kPathSwitches = {{{"--game", &Options::game_dir},
                                                      {"--ini", &Options::ini},
                                                      {"--install", &Options::install},
                                                      {"--to", &Options::to},
                                                      {"--script", &Options::script},
                                                      {"--state-log", &Options::state_log},
                                                      {"--record", &Options::record}}};

// The value of --pace or --trial-day: a whole number of least ... most in decimal digits.
constexpr int kLeastPace = 1, kMostPace = 1000;
std::optional<int> number_in(const std::string& text, int least, int most) {
    int number = 0;
    const char* const end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, number);
    if (stop != end || error != std::errc() || number < least || number > most) return std::nullopt;
    return number;
}

// Reads the switch args[i] with its value into `o` and leaves `i` on the last argument it took.
// Returns why it cannot be read; empty when it can.
std::string read_switch(const std::vector<std::filesystem::path>& args, std::size_t& i, Options& o) {
    const std::filesystem::path& a = args[i];
    if (same(a, "--window")) {
        if (o.window) return "--window given twice";
        o.window = true;
        return {};
    }
    const auto path = std::find_if(kPathSwitches.begin(), kPathSwitches.end(),
                                   [&](const PathSwitch& s) { return same(a, s.name); });
    const bool seed = same(a, "--seed"), pace = same(a, "--pace"), trial_day = same(a, "--trial-day");
    if (path == kPathSwitches.end() && !seed && !pace && !trial_day) return "unknown argument: " + fmt::path_utf8(a);
    const std::string name = fmt::path_utf8(a);
    std::string twice = name + " given twice";
    if (i + 1 >= args.size()) return name + " needs a value";
    const std::filesystem::path& value = args[++i];
    if (seed) {
        if (o.seed) return twice;
        o.seed = seed_word(fmt::path_utf8(value));
        return o.seed ? std::string() : "--seed is not one to four hex digits";
    }
    if (pace) {
        if (o.pace) return twice;
        o.pace = number_in(fmt::path_utf8(value), kLeastPace, kMostPace);
        return o.pace ? std::string() : "--pace is not a number from 1 to 1000";
    }
    if (trial_day) {
        if (o.trial_day) return twice;
        o.trial_day = number_in(fmt::path_utf8(value), kLeastTrialDay, kMostTrialDay);
        return o.trial_day ? std::string() : "--trial-day is not a number from 1 to 32767";
    }
    if (o.*path->value) return twice;
    o.*path->value = full_path(value);
    return {};
}

// Whether two paths lead to one file. It need not exist yet: then by its name and its directory.
bool same_file(const std::filesystem::path& a, const std::filesystem::path& b) {
    const std::filesystem::path x = a.lexically_normal(), y = b.lexically_normal();
    if (names_match(x, y)) return true;
    std::error_code ec;
    if (std::filesystem::equivalent(x, y, ec) && !ec) return true;
    ec.clear();
    return names_match(x.filename(), y.filename()) &&
           std::filesystem::equivalent(x.parent_path(), y.parent_path(), ec) && !ec;
}

// Two switches that name one file, which one of the two would write over: the text that says so, or
// empty.
std::string same_file_fault(const Options& o) {
    constexpr std::array<PathSwitch, 4> kFiles = {{{"--ini", &Options::ini},
                                                   {"--script", &Options::script},
                                                   {"--state-log", &Options::state_log},
                                                   {"--record", &Options::record}}};
    for (std::size_t i = 0; i < kFiles.size(); ++i) {
        for (std::size_t j = i + 1; j < kFiles.size(); ++j) {
            const std::optional<std::filesystem::path>&a = o.*kFiles[i].value, &b = o.*kFiles[j].value;
            if (a && b && same_file(*a, *b))
                return std::string(kFiles[i].name) + " and " + kFiles[j].name + " name the same file";
        }
    }
    return {};
}

// What is wrong with switches that are right one by one; empty when they go together.
std::string combination_fault(const Options& o) {
    if (o.to && !o.install) return "--to needs --install";
    if (o.install && o.game_dir) return "--install and --game exclude each other";
    if (o.install && o.script) return "--script and --install exclude each other";
    if (o.install && o.state_log) return "--state-log and --install exclude each other";
    if (o.install && o.seed) return "--seed and --install exclude each other";
    if (o.install && o.trial_day) return "--trial-day and --install exclude each other";
    if (o.script && !o.ini) return "--script needs --ini: a debug run writes beside that file";
    if (o.record && !o.script) return "--record needs --script";
    if (o.window && !o.script) return "--window needs --script";
    if (o.pace && !o.window) return "--pace needs --window";
    return same_file_fault(o);
}

}  // namespace

OptionsResult parse_options(const std::vector<std::filesystem::path>& args) {
    OptionsResult r;
    r.unattended = std::any_of(args.begin(), args.end(), [](const auto& a) { return same(a, "--script"); });
    for (std::size_t i = 0; i < args.size() && r.error.empty(); ++i) r.error = read_switch(args, i, r.options);
    if (r.error.empty()) r.error = combination_fault(r.options);
    return r;
}

bool lies_in(const std::filesystem::path& file, const std::filesystem::path& directory) {
    std::error_code ec;
    std::filesystem::path up = std::filesystem::absolute(file, ec).lexically_normal();
    if (ec) up = file.lexically_normal();
    while (up.has_relative_path()) {  // a root is above no directory
        up = up.parent_path();
        ec.clear();
        if (std::filesystem::equivalent(up, directory, ec) && !ec) return true;
    }
    return false;
}

bool holds_game_modules(const assets::GameFiles& files) {
    return files.has(assets::kMainProgram) && files.has(assets::kGameDll) &&
           files.has(assets::kGraphicsDll);
}

std::optional<std::filesystem::path> choose_asset_dir(
    const std::filesystem::path& exe_dir, const std::optional<std::filesystem::path>& named,
    std::string* why) {
    std::string tried;
    const auto check = [&](const std::filesystem::path& dir) {
        try {
            if (holds_game_modules(assets::GameFiles(dir))) return true;
            tried += fmt::path_utf8(dir) + ": no INSPACE.EXE, ISPACE.DLL and IGRAPHIC.DLL\n";
        } catch (const std::exception& x) {
            tried += fmt::path_utf8(dir) + ": " + x.what() + "\n";
        }
        return false;
    };
    if (!exe_dir.empty() && check(exe_dir)) return exe_dir;
    if (named && check(*named)) return named;
    if (why) *why = tried;
    return std::nullopt;
}

}  // namespace is::shell
