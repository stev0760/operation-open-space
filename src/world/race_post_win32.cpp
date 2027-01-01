// The program's side of the record files (race_post.h): Win32, and the host's twin after it.
#include "world/race_post.h"

#ifdef _WIN32
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

#include "app/app.h"
#include "app/game_ini.h"
#include "app/store_string.h"
#include "formats/bytes.h"
#include "formats/race_records.h"
#include "platform/text_win32.h"
#include "platform/whole_file_win32.h"
#include "settings/ini_location.h"

namespace is::world {

namespace {

// Where the port keeps the record files: beside the saved games. The original keeps them in the directory of INI
// `RacePath`, DGROUP:0x900a [BYTES seg6:0x9c8 seg6:0x8b9e-0x8bc8], which the port's own INI gives as GAMES in the user's
// copy of the game, and that copy is only read [DESIGN ADR 0002 decision 5, ADR 0004 decision 5]. Whether the files go
// back there is for the user to decide.
std::filesystem::path own_directory() { return app::g.local_path / L"GAMES"; }

std::filesystem::path record_file(const std::filesystem::path& directory, const std::string& course) {
    return directory / platform::widen(course + ".rac");  // DGROUP:0xfde, DGROUP:0xfe8
}

RaceRecordFiles::Read records_of(std::filesystem::path directory) {
    return [directory = std::move(directory)](const std::string& course) {
        return platform::read_whole_file(record_file(directory, course), fmt::kRaceRecordsMost * fmt::kRaceRecordSize);
    };
}

bool write_records(const std::string& course, const std::vector<std::uint8_t>& file) {
    const std::filesystem::path path = record_file(own_directory(), course);
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    const DWORD error = platform::replace_whole_file(path, file);
    if (error != ERROR_SUCCESS)
        app::log("race records: " + fmt::path_utf8(path) + " is not written (" + std::to_string(error) + ")");
    return error == ERROR_SUCCESS;
}

}  // namespace

RaceRecordFiles program_race_records() {
    RaceRecordFiles f;
    f.quick_intro = app::ini_int("QuickIntro", 0) != 0;
    f.officer = app::store_string(788);
    f.read = records_of(own_directory());
    // The records that the game's own directory holds come along until the port has its own of the course. A debug run
    // reads nothing but what lies beside its INI, so that it repeats (ADR 0018).
    const std::filesystem::path original = settings::path_from_ini(app::ini_string("RacePath", "", 0x6d));
    if (!app::g.debug_run && !original.empty()) f.read = first_found(f.read, records_of(original));
    f.write = write_records;
    return f;
}

}  // namespace is::world

#else  // the host

namespace is::world {

// No directory to keep them in: every course is without records.
RaceRecordFiles program_race_records() { return {}; }

}  // namespace is::world
#endif
