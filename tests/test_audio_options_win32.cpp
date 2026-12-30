// The Options #100 and Audio Options #999 dialogs under Win32 (Wine in CTest): each one created
// modeless from its ENG_LANG.DLL template with its ported procedure, its fills checked against
// sound.md "Audio Options and Options" and OK's INI writes in their order. Skips without the
// original files (IS_ORIGINAL_DIR).
#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "dialogs/audio_options_win32.h"
#include "dialogs/dialogs_win32.h"
#include "doctest.h"
#include "door_fakes.h"
#include "formats/res16.h"
#include "platform/text_win32.h"
#include "settings/settings.h"

using namespace is::dialogs;

namespace {

std::filesystem::path original_dir() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    if (!v || !*v || !std::filesystem::is_directory(v)) return {};
    return v;
}

struct Rig {
    std::filesystem::path dir = original_dir();
    std::unique_ptr<is::assets::AssetStore> store;
    is::settings::IniFile ini{std::filesystem::temp_directory_path() / "is_audio_options_test.ini"};
    OptionsEnv env;
    OptionsSession session;
    std::vector<is::audio::Settings> rereads;
    std::vector<int> sounds;
    int restarts = 0;

    bool ok() const { return !dir.empty(); }
    Rig() {
        if (dir.empty()) return;
        store = std::make_unique<is::assets::AssetStore>(dir);
        env.instance = GetModuleHandleW(nullptr);
        env.store = store.get();
        env.ini = &ini;
        env.lang = [this](int id) {
            auto s = store->find_string(static_cast<std::uint16_t>(id));
            return s ? *s : std::string();
        };
        env.exe_string = [this](int id) {
            auto s = is::fmt::load_string(store->module(is::assets::kMainProgram),
                                          static_cast<std::uint16_t>(id));
            return s ? *s : std::string();
        };
        env.reread = [this](const is::audio::Settings& s) { rereads.push_back(s); };
        env.sound = [this](int id) { sounds.push_back(id); };
        env.music_restart = [this] { ++restarts; };
        const auto set = [&](const char* k, const char* v) {
            ini.set(is::settings::kGameSection, k, v);
        };
        set("MixChannels", "6");
        set("StereoEffect", "1");
        set("FXMusic", "30");
        set("Music", "0");
        set("SoundFX", "1");
        set("VoiceFX", "0");
        set("PurgeSound", "0");
        set("StereoSwap", "1");
        set("SoundVolume", "80");
        set("SoundSystem", "-1");
        set("FrameRateSet", "36");
        set("Detail", "3");
        set("Quick", "2");
        set("Complex", "1");
        set("Size", "1");
        load_live_settings(session, ini);
    }
};

int count(HWND d, int id) { return static_cast<int>(SendDlgItemMessageW(d, id, CB_GETCOUNT, 0, 0)); }
int sel(HWND d, int id) { return static_cast<int>(SendDlgItemMessageW(d, id, CB_GETCURSEL, 0, 0)); }
std::wstring item(HWND d, int id, int i) {
    wchar_t buf[64] = L"";
    SendDlgItemMessageW(d, id, CB_GETLBTEXT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(buf));
    return buf;
}
std::wstring text(HWND d, int id) {
    wchar_t buf[128] = L"";
    GetDlgItemTextW(d, id, buf, 128);
    return buf;
}

}  // namespace

TEST_CASE("audio options win32: Audio Options #999 fills and OK") {
    Rig r;
    if (!r.ok()) return;
    AudioDialog d(r.env, r.session);
    HWND h = d.create_modeless();
    REQUIRE(h != nullptr);
    CHECK(count(h, aud::kMixChannels) == 8);
    CHECK(item(h, aud::kMixChannels, 7) == L"8");
    CHECK(sel(h, aud::kMixChannels) == 5);
    CHECK(count(h, aud::kStereoEffect) == 4);
    CHECK(item(h, aud::kStereoEffect, 0) == L"Minimal");
    CHECK(item(h, aud::kStereoEffect, 3) == L"More");
    CHECK(sel(h, aud::kStereoEffect) == 1);
    CHECK(IsDlgButtonChecked(h, aud::kSoundFx) == BST_CHECKED);
    CHECK(IsDlgButtonChecked(h, aud::kVoiceFx) == BST_UNCHECKED);
    CHECK(IsDlgButtonChecked(h, aud::kMusic) == BST_UNCHECKED);
    CHECK(IsDlgButtonChecked(h, aud::kKeep) == BST_CHECKED);  // PurgeSound 0
    CHECK(IsDlgButtonChecked(h, aud::kSwap) == BST_CHECKED);
    CHECK(GetScrollPos(GetDlgItem(h, aud::kBalanceBar), SB_CTL) == 30);
    for (int id : {aud::kSwap, aud::kStereoEffect, aud::kBalanceBar, aud::kMusic, aud::kMixChannels})
        CHECK(IsWindowEnabled(GetDlgItem(h, id)));  // capability 3

    // The balance bar moves FXMusic in memory and recomputes the volumes.
    SendMessageW(h, WM_HSCROLL, MAKEWPARAM(SB_LINEDOWN, 0),
                 reinterpret_cast<LPARAM>(GetDlgItem(h, aud::kBalanceBar)));
    CHECK(r.session.live.fx_music == 31);
    REQUIRE(!r.rereads.empty());
    CHECK(r.rereads.back().fx_music == 31);

    // Mix Channels 3, Music on, OK.
    SendDlgItemMessageW(h, aud::kMixChannels, CB_SETCURSEL, 2, 0);
    CheckDlgButton(h, aud::kMusic, BST_CHECKED);
    SendMessageW(h, WM_COMMAND, MAKEWPARAM(aud::kOk, BN_CLICKED), 0);
    CHECK(d.ended());
    CHECK(d.result() == 1);
    const std::vector<IniWrite> want{{"StereoEffect", "1"}, {"FXMusic", "31"}, {"Music", "1"}, {"SoundFX", "1"}, {"VoiceFX", "0"}, {"MixChannels", "3"}, {"PurgeSound", "0"}, {"StereoSwap", "1"}};
    CHECK(d.writes() == want);
    CHECK(r.ini.get_int(is::settings::kGameSection, "MixChannels", 0) == 3);
    CHECK(r.rereads.back().mix_channels == 3);
    CHECK(r.rereads.back().music == 1);
}

// The selection is the session's count - 1, so with no session (a start at sound
// system 0) combo 128 shows nothing and OK writes MixChannels 0 through Audio OK's path
// [BYTES ISPACE.DLL seg9:0x2fdf seg9:0x3367] [ORACLE sound-0002].
TEST_CASE("audio options win32: Mix Channels follows the session count") {
    Rig r;
    if (!r.ok()) return;
    std::vector<is::audio::Settings> oks;
    r.env.audio_ok = [&](const is::audio::Settings& s) { oks.push_back(s); };
    {
        r.env.channels = [] { return 2; };
        AudioDialog d(r.env, r.session);
        HWND h = d.create_modeless();
        REQUIRE(h != nullptr);
        CHECK(sel(h, aud::kMixChannels) == 1);  // the session's 2, not the INI's 6
    }
    r.env.channels = [] { return 0; };
    AudioDialog d(r.env, r.session);
    HWND h = d.create_modeless();
    REQUIRE(h != nullptr);
    CHECK(sel(h, aud::kMixChannels) == CB_ERR);
    const std::size_t before = r.rereads.size();
    SendMessageW(h, WM_COMMAND, MAKEWPARAM(aud::kOk, BN_CLICKED), 0);
    CHECK(d.ended());
    CHECK(r.ini.get_int(is::settings::kGameSection, "MixChannels", -5) == 0);
    REQUIRE(oks.size() == 1);
    CHECK(oks.back().mix_channels == 0);
    CHECK(r.rereads.size() == before);  // Audio OK goes through audio_ok, not reread
}

TEST_CASE("audio options win32: ordinal 10 command 0 opens Options or says it is open") {
    Rig r;
    if (!r.ok()) return;
    doortest::FakeDialogDoor door;
    r.env.dialogs = &door;
    door.results = {1};
    CHECK(options_ordinal10(r.env, r.session) == 1);
    CHECK(door.dialogs == std::vector<int>{100});
    CHECK(door.boxes.empty());
    CHECK(r.sounds == std::vector<int>{0x6e, 0x13});
    OptionsDialog open(r.env, r.session);
    REQUIRE(open.create_modeless());
    CHECK(options_ordinal10(r.env, r.session) == 0);
    CHECK(door.dialogs.size() == 1);
    REQUIRE(door.boxes.size() == 1);
    CHECK(door.boxes[0].name == std::string("options-in-use"));
    CHECK(door.boxes[0].owner == nullptr);
    CHECK((door.boxes[0].text == is::platform::widen(r.env.lang(2220))));
    CHECK((door.boxes[0].caption == L"Inner Space"));
    CHECK(door.boxes[0].flags == (MB_OK | MB_ICONEXCLAMATION));
}

// What ISPACE.DLL keeps between the dialogs lies in the session a dialog is given, so it outlives the
// dialog and reaches no other session.
TEST_CASE("audio options win32: a session keeps its settings and its open dialog between the dialogs") {
    Rig r;
    if (!r.ok()) return;
    OptionsSession other;
    {
        AudioDialog d(r.env, r.session);
        HWND h = d.create_modeless();
        REQUIRE(h != nullptr);
        SendMessageW(h, WM_HSCROLL, MAKEWPARAM(SB_LINEDOWN, 0),
                     reinterpret_cast<LPARAM>(GetDlgItem(h, aud::kBalanceBar)));
        SendMessageW(h, WM_COMMAND, MAKEWPARAM(aud::kCancel, BN_CLICKED), 0);
        CHECK(d.ended());
    }
    CHECK(r.session.live.fx_music == 31);  // moved on the bar, kept after Cancel
    CHECK(r.ini.get_int(is::settings::kGameSection, "FXMusic", 0) == 30);
    CHECK_FALSE(other.loaded);
    {
        AudioDialog d(r.env, r.session);
        HWND h = d.create_modeless();
        REQUIRE(h != nullptr);
        CHECK(GetScrollPos(GetDlgItem(h, aud::kBalanceBar), SB_CTL) == 31);  // not read again
        AudioDialog fresh(r.env, other);
        HWND f = fresh.create_modeless();
        REQUIRE(f != nullptr);
        CHECK(other.loaded);  // the first dialog of a session reads the INI
        CHECK(GetScrollPos(GetDlgItem(f, aud::kBalanceBar), SB_CTL) == 30);
    }
    {
        OptionsDialog d(r.env, r.session);
        REQUIRE(d.create_modeless() != nullptr);
        CHECK(r.session.open_dialog == d.hwnd());
        CHECK_FALSE(OptionsDialog::open(other));
    }
    CHECK_FALSE(OptionsDialog::open(r.session));
    CHECK(r.session.live.fx_music == 31);
}

TEST_CASE("audio options win32: an exception in a dialog goes to the log and to who listens") {
    Rig r;
    if (!r.ok()) return;
    std::vector<std::string> todos, caught;
    r.env.todo = [&](const std::string& what, const char*) { todos.push_back(what); };
    r.env.caught = [&](const std::string& what) { caught.push_back(what); };
    r.env.help = [] { throw std::runtime_error("no help"); };
    OptionsDialog d(r.env, r.session);
    REQUIRE(d.create_modeless() != nullptr);
    SendMessageW(d.hwnd(), WM_COMMAND, MAKEWPARAM(opt::kHelp, BN_CLICKED), 0);
    CHECK(todos == std::vector<std::string>{"options dialog exception: no help"});
    CHECK(caught == std::vector<std::string>{"dialog 100: no help"});
    CHECK_FALSE(d.ended());
}

TEST_CASE("audio options win32: Options #100 fills, bars and OK") {
    Rig r;
    if (!r.ok()) return;
    OptionsDialog d(r.env, r.session);
    HWND h = d.create_modeless();
    REQUIRE(h != nullptr);
    CHECK(OptionsDialog::open(r.session));
    CHECK(count(h, opt::kSoundSystem) == 4);
    CHECK(item(h, opt::kSoundSystem, 0) == L"No Sound");
    CHECK(item(h, opt::kSoundSystem, 3) == L"3D Dynamic Sound");
    CHECK(sel(h, opt::kSoundSystem) == 3);  // -1 resolves to the level
    CHECK(GetScrollPos(GetDlgItem(h, opt::kVolumeBar), SB_CTL) == 80);
    CHECK(GetScrollPos(GetDlgItem(h, opt::kSpeedBar), SB_CTL) == 500);
    CHECK(text(h, opt::kSpeedLabel) == L"Play Speed  36 frames/sec");
    CHECK(count(h, opt::kDetail) == 4);
    CHECK(sel(h, opt::kDetail) == 0);
    CHECK(sel(h, opt::kQuick) == 2);
    CHECK(count(h, opt::kDifficulty) == 5);
    CHECK(sel(h, opt::kDifficulty) == 1);
    CHECK(sel(h, opt::kZoom) == 1);
    CHECK(text(h, opt::kLanguage) == L"English");
    CHECK(text(h, opt::kFxKind) == L"Normal");  // no module_kind hook: the template's text
    CHECK(IsWindowEnabled(GetDlgItem(h, opt::kAudio)));
    CHECK(IsWindowEnabled(GetDlgItem(h, opt::kVolumeBar)));

    // Master Volume: a line step, then SB_ENDSCROLL plays the test sound 0x23.
    SendMessageW(h, WM_HSCROLL, MAKEWPARAM(SB_LINEUP, 0),
                 reinterpret_cast<LPARAM>(GetDlgItem(h, opt::kVolumeBar)));
    SendMessageW(h, WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, 0),
                 reinterpret_cast<LPARAM>(GetDlgItem(h, opt::kVolumeBar)));
    CHECK(r.session.live.sound_volume == 79);
    CHECK(r.sounds == std::vector<int>{0x23});
    // Play Speed: SB_TOP is Full Out.
    SendMessageW(h, WM_HSCROLL, MAKEWPARAM(SB_TOP, 0),
                 reinterpret_cast<LPARAM>(GetDlgItem(h, opt::kSpeedBar)));
    CHECK(text(h, opt::kSpeedLabel) == L"Play Speed  Full Out");

    SendDlgItemMessageW(h, opt::kSoundSystem, CB_SETCURSEL, 2, 0);
    SendMessageW(h, WM_COMMAND, MAKEWPARAM(opt::kOk, BN_CLICKED), 0);
    CHECK(d.ended());
    const std::vector<IniWrite> want{{"Complex", "1"}, {"Braking", "0"}, {"Enhance", "1"}, {"SoundVolume", "79"}, {"SoundSystem", "2"}, {"Quick", "2"}, {"Detail", "3"}, {"Size", "1"}, {"SetSize", "1"}, {"FrameRateSet", "1200"}};
    CHECK(d.writes() == want);
    CHECK(r.restarts == 0);  // Music stays 0 and the sound system stays non-zero
}
#endif
