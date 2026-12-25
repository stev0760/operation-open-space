// The Options/Setup and Audio Options dialogs on the controls of their templates
// (AssetStore::dialog_template); their rules are audio_options.h. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "base/dialog_door.h"
#include "dialogs/audio_options.h"
#include "platform/handles_win32.h"

namespace is::assets {
class AssetStore;
}

namespace is::dialogs {

// Everything the two dialogs read or do outside their controls.
struct OptionsEnv {
    HINSTANCE instance = nullptr;
    HWND owner = nullptr;  // the main window (ordinal 10's hwnd)
    const assets::AssetStore* store = nullptr;
    settings::IniFile* ini = nullptr;
    HICON game_icon = nullptr;  // borrowed from the program (app::g.icon), as Env::game_icon
    int capability = kPortCapability;
    bool wavemix = true;  // the port's mixer stands for WAVEMIX.DLL [DESIGN ADR 0011]
    // ENG_LANG.DLL and INSPACE.EXE strings, cp1252; empty when missing.
    std::function<std::string(int)> lang;
    std::function<std::string(int)> exe_string;
    // The kind label of a sound module: ENG_LANG's 2314 "Compressed" when the module holds a
    // string 2314, ENG_LANG's 1148 "NONE" when it is not loaded, and empty (the template's
    // "Normal" stays) when it has no string 2314 [BYTES ISPACE.DLL seg9:0x1b36-0x1bf1]. Null:
    // empty.
    std::function<std::string(bool voice)> module_kind;
    // The INI changed: persist it.
    std::function<void()> ini_changed;
    // ISPACE.DLL seg9:0xa9e and the INI reader seg9:0x22ca: the sound settings in memory changed.
    std::function<void(const audio::Settings&)> reread;
    // Audio OK's steps 2-4 (audio::SoundSystem::audio_ok); null: reread (M7 s3 fixer).
    std::function<void(const audio::Settings&)> audio_ok;
    // ISPACE.DLL DGROUP:0x219e, the session's channel count (audio::SoundSystem::channels); null:
    // the INI's MixChannels, for a dialog without a sound system (M7 s3 fixer).
    std::function<int()> channels;
    // ISPACE.DLL seg9:0x298c(id): ordinal 9 directly, the test sound.
    std::function<void(int)> sound;
    // ISPACE.DLL seg9:0x3906(DGROUP:0xaa4, 1): the stored track again.
    std::function<void()> music_restart;
    // WinHelp(<Path><Language>_HELP.HLP, HELP_CONTEXT, 15) [BYTES ISPACE.DLL seg9:0x1e55].
    std::function<void()> help;
    std::function<void(const std::string&, const char*)> todo;
    // What opens the dialogs and shows their message box, as Env::dialogs.
    DialogDoor* dialogs = nullptr;
};

// What ISPACE.DLL keeps in memory between the dialogs. The program has one, for its whole run
// (dialogs/hooks.h Program::options).
struct OptionsSession {
    // The sound settings: SoundVolume and FXMusic moved on a bar stay changed after Cancel
    // (sound.md "Options OK and Cancel" item 4 and Audio OK item 5).
    audio::Settings live{};
    bool loaded = false;         // `live` was read from the INI
    HWND open_dialog = nullptr;  // ISPACE.DLL DGROUP:0x69c, OptionsDialog::open
};
// Reads the settings from the INI, as the INI reader does.
void load_live_settings(OptionsSession& session, const settings::IniFile& ini);

class OptionsDialogBase : public ModalDialog {
public:
    OptionsDialogBase(OptionsEnv& env, OptionsSession& session, std::uint16_t id)
        : env_(env), session_(session), template_(id) {}
    ~OptionsDialogBase() override;
    OptionsDialogBase(const OptionsDialogBase&) = delete;
    OptionsDialogBase& operator=(const OptionsDialogBase&) = delete;

    int dialog_id() const override { return template_; }
    int run_modal() override;  // only a DialogDoor calls it, as Dialog's
    HWND create_modeless();  // the tests
    void* open_modeless() override { return create_modeless(); }
    HWND hwnd() const { return hwnd_; }
    int result() const override { return result_; }
    bool ended() const override { return ended_; }
    const std::vector<IniWrite>& writes() const { return writes_; }
    INT_PTR handle(HWND h, UINT msg, WPARAM w, LPARAM l);

protected:
    virtual void init() = 0;
    virtual void command(int id) = 0;
    virtual void hscroll(int id, int code, int pos) = 0;
    void end(int r);
    void write(const IniWrite& w);
    void enable(int id, bool on);
    void add(int id, const std::string& cp1252);
    void select(int id, int index);
    int selection(int id) const;
    void set_text(int id, const std::string& cp1252);
    std::string lang(int id) const { return env_.lang ? env_.lang(id) : std::string(); }

    OptionsEnv& env_;
    OptionsSession& session_;
    std::uint16_t template_;
    HWND hwnd_ = nullptr;
    // The two fonts of WM_INITDIALOG, given to the controls: owned here, so they outlive the
    // controls (as Dialog's).
    platform::UniqueFont normal_, bold_;
    bool modal_ = false;
    bool ended_ = false;
    int result_ = 0;
    std::vector<IniWrite> writes_;
};

// Audio Options #999 (ordinal 38, ISPACE.DLL seg9:0x2f30).
class AudioDialog final : public OptionsDialogBase {
public:
    AudioDialog(OptionsEnv& env, OptionsSession& session) : OptionsDialogBase(env, session, kDlgAudio) {}

protected:
    void init() override;
    void command(int id) override;
    void hscroll(int id, int code, int pos) override;

private:
    void ok();  // ISPACE.DLL seg9:0x331a
    int fx_music_shown_ = -1;  // ISPACE.DLL DGROUP:0xd04
};

// Options/Setup #100 (ordinal 11, ISPACE.DLL seg9:0x15cc).
class OptionsDialog final : public OptionsDialogBase {
public:
    OptionsDialog(OptionsEnv& env, OptionsSession& session)
        : OptionsDialogBase(env, session, kDlgOptions) {}
    ~OptionsDialog() override;
    // ISPACE.DLL DGROUP:0x69c: an Options dialog is open (the already-in-use test).
    static bool open(const OptionsSession& session);

protected:
    void init() override;
    void command(int id) override;
    void hscroll(int id, int code, int pos) override;

private:
    void close(bool ok);  // ISPACE.DLL seg9:0x1fae
    void show_speed(int position);  // ISPACE.DLL seg9:0x1ea8
    int music_at_open_ = 1;  // ISPACE.DLL DGROUP:0x2220
    int speed_ = 500;        // ISPACE.DLL DGROUP:0xcfe
    int speed_shown_ = -1;   // DGROUP:0xd00
    int volume_shown_ = -1;  // DGROUP:0xd02
};

// Ordinal 10 command 0 (ISPACE.DLL seg9:0x1546): string 2220 in a box when an Options dialog
// is open (returns 0), else sounds 0x6e and 0x13 through seg9:0x298c and DIALOG 100 [BYTES
// ISPACE.DLL seg9:0x1553 seg9:0x157a seg9:0x158f seg9:0x1596 seg9:0x15ba].
int options_ordinal10(OptionsEnv& env, OptionsSession& session);

}  // namespace is::dialogs
#endif
