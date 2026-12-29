// The Command-mode prompt's box under Win32 (Wine in CTest), answered by a script: the F12 key's
// (INSPACE.EXE seg10:0xa96c) and New Game's (ISPACE.DLL seg10:0x250c), their sounds and what they
// leave in the INI, against runs p1 and n2 of oracle/digests/strategy-0001.md. Skips without the
// original files (IS_ORIGINAL_DIR).
#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_store.h"
#include "dialogs/dialogs_win32.h"
#include "doctest.h"
#include "door_fakes.h"
#include "platform/text_win32.h"
#include "settings/settings.h"
#include "world/play_mode.h"

using namespace is::dialogs;

namespace {

constexpr std::string_view kSection = is::settings::kGameSection;

std::filesystem::path game_dir() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    return v != nullptr && *v != '\0' && std::filesystem::is_directory(v) ? std::filesystem::path(v)
                                                                          : std::filesystem::path();
}

// The prompt's surroundings: the game's strings, an INI, a scripted door and the sounds played.
struct PromptRig {
    std::filesystem::path dir = game_dir();
    std::unique_ptr<is::assets::AssetStore> store;
    is::settings::IniFile ini{std::filesystem::temp_directory_path() / "is_strategy_shell_test.ini"};
    Env env;
    doortest::FakeDialogDoor door;
    std::vector<int> sounds;
    int saves = 0;

    PromptRig() {
        env.ini = &ini;
        env.dialogs = &door;
        env.sound = [this](int id) { sounds.push_back(id); };
        env.ini_changed = [this] { ++saves; };
        if (dir.empty()) return;
        store = std::make_unique<is::assets::AssetStore>(dir);
        env.instance = GetModuleHandleW(nullptr);
        env.store = store.get();
        env.local_path = std::filesystem::temp_directory_path() / "is_dialogs_none";
        env.text_dir = env.ship_dir = dir;
        env.screen_cx = 1024;
        env.screen_cy = 768;
        env.x5 = 0;
        env.lang = [this](int id) { return store->find_string(static_cast<std::uint16_t>(id)).value_or(""); };
        ini.set(kSection, "MainShip", "TRANSFORMER");
        ini.set(kSection, "ThePlayer", "Your Name");
    }
    bool ok() const { return store != nullptr; }
    int strat_ask() const { return ini.get_int(kSection, "StratAsk", 0); }
};

// New Game with PLAY set to `play` (-1: nothing selected), then OK.
struct NewGameRun {
    NewGame dialog;
    HWND window = nullptr;
    NewGameRun(PromptRig& r, int play) : dialog(r.env, false, {{'C', {}}}) {
        window = dialog.create_modeless();
        REQUIRE(window != nullptr);
        SendDlgItemMessageW(window, 325, CB_SETCURSEL, static_cast<WPARAM>(play), 0);
        ok();
    }
    void ok() {
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(1, BN_CLICKED), reinterpret_cast<LPARAM>(GetDlgItem(window, 1)));
    }
    ~NewGameRun() {
        if (!dialog.ended()) SendMessageW(window, WM_COMMAND, MAKEWPARAM(333, BN_CLICKED), 0);
    }
    NewGameRun(const NewGameRun&) = delete;
    NewGameRun& operator=(const NewGameRun&) = delete;
};

}  // namespace

TEST_CASE("prompt win32: F12 asks while StratAsk is 0 or 1, and a Yes adds 10 [BYTES seg10:0xa96c-0xaa7d]") {
    struct Row {
        std::optional<int> before;  // no key: 0
        int answer = 0;
        bool asks = false, on = false;
        int after = 0;
    };
    const std::vector<Row> rows = {
        {std::nullopt, IDYES, true, true, 10},  // [ORACLE strategy-0001] p1
        {0, IDYES, true, true, 10},
        {1, IDYES, true, true, 11},
        {0, IDNO, true, false, 0},  // p1's first F12
        {1, IDCANCEL, true, false, 1},
        {2, IDNO, false, true, 2},
        {10, IDNO, false, true, 10},
        {11, IDNO, false, true, 11},
        {-1, IDNO, false, true, -1},
    };
    for (const Row& row : rows) {
        PromptRig r;
        CAPTURE(row.before.value_or(-99));
        CAPTURE(row.answer);
        if (row.before) r.ini.set_int(kSection, "StratAsk", *row.before);
        r.door.answer = row.answer;
        CHECK(confirm_command_mode(r.env) == row.on);
        CHECK(r.door.boxes.size() == (row.asks ? 1u : 0u));
        CHECK(r.sounds == (row.asks ? std::vector<int>{0x2c} : std::vector<int>{}));
        CHECK(r.strat_ask() == row.after);
        CHECK(r.saves == (row.after != row.before.value_or(0) ? 1 : 0));
    }
}

TEST_CASE("prompt win32: the box F12 shows [BYTES seg10:0xaa27-0xaa37] [ORACLE strategy-0001]") {
    PromptRig r;
    if (!r.ok()) return;
    r.env.owner = GetDesktopWindow();
    r.door.answer = IDYES;
    CHECK(confirm_command_mode(r.env));
    REQUIRE(r.door.boxes.size() == 1);
    const is::BoxRequest& b = r.door.boxes[0];
    CHECK(b.name == std::string("command-mode-f12"));
    CHECK(b.owner == GetDesktopWindow());
    CHECK((b.caption == L"Inner Space"));
    CHECK(b.flags == 0x34);
    CHECK((b.text ==
           L"You have chosen Command Mode in which you command your ship to do things and don't directly control "
           L"flying it. For manual control, use Action Mode. To switch between Action and Command modes, hit F12 "
           L"while playing.\n\nDo you wish to play in Command mode?"));
    CHECK(b.text.size() == 252);
}

TEST_CASE("prompt win32: without a door F12 keeps Action mode") {
    PromptRig r;
    r.env.dialogs = nullptr;
    CHECK_FALSE(confirm_command_mode(r.env));
    CHECK(r.strat_ask() == 0);
}

TEST_CASE("prompt win32: New Game in Command mode stops the sounds, plays 0x2c and asks [BYTES ISPACE.DLL seg10:0x26d7-0x27d9]") {
    // StratAsk 10, an F12 answered Yes before: New Game's Yes makes it 11 [ORACLE strategy-0001] n2.
    PromptRig r;
    if (!r.ok()) return;
    r.ini.set_int(kSection, "StratAsk", 10);
    r.door.answer = IDNO;
    NewGameRun run(r, 1);
    CHECK_FALSE(run.dialog.ended());
    CHECK(r.sounds == std::vector<int>{0x6e, 0x2c});
    CHECK(r.ini.get_int(kSection, "PlayMode", 0) == 1);  // written before the question
    CHECK(r.strat_ask() == 10);
    r.door.answer = IDYES;
    run.ok();
    CHECK(run.dialog.ended());
    CHECK(run.dialog.result() == 1);
    CHECK(r.sounds == std::vector<int>{0x6e, 0x2c, 0x6e, 0x2c});
    CHECK(r.ini.get_int(kSection, "PlayMode", 0) == 1);
    CHECK(r.strat_ask() == 11);
    CHECK(r.door.boxes.size() == 2);
}

TEST_CASE("prompt win32: New Game's two sounds play without a question too, and not in Action mode") {
    PromptRig r;
    if (!r.ok()) return;
    r.ini.set_int(kSection, "StratAsk", 11);
    {
        NewGameRun run(r, 1);
        CHECK(run.dialog.ended());
    }
    CHECK(r.sounds == std::vector<int>{0x6e, 0x2c});
    CHECK(r.door.boxes.empty());
    r.sounds.clear();
    {
        NewGameRun run(r, 0);
        CHECK(run.dialog.ended());
    }
    CHECK(r.sounds.empty());
    CHECK(r.ini.get_int(kSection, "PlayMode", 1) == 0);
}

TEST_CASE("prompt win32: a PLAY combo with nothing selected writes -1, which plays as Command mode [BYTES ISPACE.DLL seg10:0x26ab-0x26d2]") {
    PromptRig r;
    if (!r.ok()) return;
    r.ini.set_int(kSection, "PlayMode", 7);  // not in the list: the combo opens with nothing selected
    r.door.answer = IDYES;
    NewGame d(r.env, false, {{'C', {}}});
    HWND h = d.create_modeless();
    REQUIRE(h != nullptr);
    CHECK(SendDlgItemMessageW(h, 325, CB_GETCURSEL, 0, 0) == CB_ERR);
    SendMessageW(h, WM_COMMAND, MAKEWPARAM(1, BN_CLICKED), 0);
    CHECK(d.ended());
    CHECK(r.ini.get_string(kSection, "PlayMode", "") == "-1");
    CHECK(r.door.boxes.size() == 1);
    CHECK(r.strat_ask() == 1);
    const auto mode = is::world::play_mode_from_int(r.ini.get_int(kSection, "PlayMode", 0));
    CHECK(is::world::computer_flies(mode));
    CHECK_FALSE(is::world::is_virused(mode));
}

#endif  // _WIN32
