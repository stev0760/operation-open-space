// The dialogs of a debug run (src/platform/scripted_dialogs_win32.h): acts on controls, the answers of
// boxes, dialogs, pickers and popup menus, over windows of the test's own and over the game's real
// templates (the last part skips without the original files, IS_ORIGINAL_DIR). Win32 only.
#ifdef _WIN32
#include "platform/scripted_dialogs_win32.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/asset_store.h"
#include "debug/script.h"
#include "dialogs/dialogs_win32.h"
#include "doctest.h"
#include "platform/handles_win32.h"
#include "platform/text_win32.h"
#include "settings/settings.h"

using is::debug::ControlAct;
using is::platform::act_on;
using is::platform::ScriptedDialogs;

namespace {

using Lines = std::vector<std::string>;

constexpr int kList = 101, kSeveral = 102, kCombo = 103, kEdit = 104, kFixed = 105, kBox = 106, kButton = 107,
              kDisabled = 108, kBar = 109, kUpright = 110, kLabel = 111;

// A window with one control of each kind, which writes down what the controls tell it.
class Panel final : public is::ModalDialog {
public:
    explicit Panel(int number = 5) : number_(number) {}
    ~Panel() override {
        if (window_ != nullptr && IsWindow(window_)) {
            SetWindowLongPtrW(window_, GWLP_USERDATA, 0);
            DestroyWindow(window_);
        }
    }
    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;

    int dialog_id() const override { return number_; }
    const void* owner_window() const override { return owner; }
    int run_modal() override {
        FAIL("a debug run opens no dialog with a loop");
        return -1;
    }
    void* open_modeless() override {
        if (!opens) return nullptr;
        WNDCLASSW c{};
        c.lpfnWndProc = proc;
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpszClassName = L"IsScriptedPanel";
        RegisterClassW(&c);  // refused when it is registered already
        window_ = CreateWindowExW(0, c.lpszClassName, L"", WS_POPUP | WS_VISIBLE, 0, 0, 300, 300, owner, nullptr,
                                  c.hInstance, this);
        if (window_ == nullptr) return nullptr;
        const HWND list = add(L"LISTBOX", kList, LBS_NOTIFY);
        const HWND several = add(L"LISTBOX", kSeveral, LBS_NOTIFY | LBS_EXTENDEDSEL);
        const HWND combo = add(L"COMBOBOX", kCombo, CBS_DROPDOWNLIST);
        for (const wchar_t* const row : {L"alpha", L"beta", L"gamma \u00e9"}) {
            SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row));
            SendMessageW(several, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row));
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row));
        }
        const HWND edit = add(L"EDIT", kEdit, ES_LEFT | ES_AUTOHSCROLL);
        SendMessageW(edit, EM_LIMITTEXT, 8, 0);
        add(L"EDIT", kFixed, ES_READONLY);
        add(L"BUTTON", kBox, BS_AUTOCHECKBOX);
        add(L"BUTTON", kButton, BS_PUSHBUTTON);
        add(L"BUTTON", kDisabled, BS_PUSHBUTTON | WS_DISABLED);
        SetScrollRange(add(L"SCROLLBAR", kBar, SBS_HORZ), SB_CTL, 10, 90, FALSE);
        SetScrollRange(add(L"SCROLLBAR", kUpright, SBS_VERT), SB_CTL, 0, 5, FALSE);
        add(L"STATIC", kLabel, SS_LEFT);
        told.clear();  // what the controls said while they were made
        return window_;
    }
    bool ended() const override { return ended_; }
    int result() const override { return result_; }

    HWND window() const { return window_; }
    HWND control(int id) const { return GetDlgItem(window_, id); }
    LRESULT ask(int id, UINT msg, WPARAM w = 0, LPARAM l = 0) const { return SendMessageW(control(id), msg, w, l); }

    Lines told;
    HWND owner = nullptr;
    bool opens = true;
    int ends_on = 0;         // the command that ends the dialog, with this number as its result
    int posts_on = 0;        // the command after which the dialog posts `posted` to itself
    std::vector<int> posted;

private:
    HWND add(const wchar_t* kind, int id, DWORD style) const {
        return CreateWindowExW(0, kind, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 100, 60, window_,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    }
    void command(int id, int code) {
        told.push_back("command " + std::to_string(id) + "/" + std::to_string(code));
        if (id == posts_on)
            for (const int next : posted) PostMessageW(window_, WM_COMMAND, static_cast<WPARAM>(next), 0);
        if (id == ends_on) {
            ended_ = true;
            result_ = id;
        }
    }
    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_NCCREATE)
            SetWindowLongPtrW(
                h, GWLP_USERDATA,
                reinterpret_cast<LONG_PTR>(reinterpret_cast<const CREATESTRUCTW*>(l)->lpCreateParams));
        if (auto* const self = reinterpret_cast<Panel*>(GetWindowLongPtrW(h, GWLP_USERDATA))) {
            if (msg == WM_COMMAND) self->command(LOWORD(w), HIWORD(w));
            if (msg == WM_HSCROLL || msg == WM_VSCROLL)
                self->told.push_back(std::string(msg == WM_HSCROLL ? "across " : "down ") +
                                     std::to_string(GetDlgCtrlID(reinterpret_cast<HWND>(l))) + "/" +
                                     std::to_string(LOWORD(w)) + "/" + std::to_string(HIWORD(w)));
        }
        return DefWindowProcW(h, msg, w, l);
    }

    int number_ = 0;
    HWND window_ = nullptr;
    bool ended_ = false;
    int result_ = 0;
};

ControlAct act(ControlAct::Kind kind, int id, int number = 0, std::string text = {}) {
    ControlAct a;
    a.kind = kind;
    a.id = id;
    a.number = number;
    a.text = std::move(text);
    return a;
}

using Kind = ControlAct::Kind;

// The door over the answers of a script's lines, with what the debug run is told. The clock starts at
// tick 100, the lines' start tick.
struct Door {
    explicit Door(const std::string& lines) : book(answers_of(lines)) {}
    static std::vector<is::debug::Answer> answers_of(const std::string& lines) {
        is::debug::ScriptResult r = is::debug::parse_script("open-space script 1\nset tick 100\n" + lines);
        REQUIRE_MESSAGE(r.script, r.reason);
        return r.script->answers;
    }
    ScriptedDialogs::Host host() {
        ScriptedDialogs::Host h;
        h.given = [this](const is::debug::Answer& a) {
            told.push_back("given " + std::to_string(a.line) + " at " + std::to_string(clock.now()));
        };
        h.unanswered = [this](const std::string& what) { told.push_back("unanswered " + what); };
        h.misfit = [this](const std::string& why) { told.push_back("misfit " + why); };
        h.log = [this](const std::string& line) { log.push_back(line); };
        return h;
    }
    Lines told, log;
    is::debug::AnswerBook book;
    is::ManualClock clock{100};
    ScriptedDialogs door{book, clock, host()};
};

is::BoxRequest box_of(const char* name, unsigned flags) {
    is::BoxRequest r;
    r.name = name;
    r.flags = flags;
    return r;
}

}  // namespace

TEST_CASE("scripted dialogs: the acts on each kind of control") {
    Panel p;
    REQUIRE(p.open_modeless() != nullptr);
    const HWND w = p.window();

    CHECK(act_on(w, act(Kind::kRow, kList, 1)).empty());
    CHECK(p.ask(kList, LB_GETCURSEL) == 1);
    CHECK(act_on(w, act(Kind::kText, kList, 0, "gamma \xc3\xa9")).empty());
    CHECK(p.ask(kList, LB_GETCURSEL) == 2);
    CHECK(act_on(w, act(Kind::kDouble, kList)).empty());
    CHECK(act_on(w, act(Kind::kRow, kCombo, 2)).empty());
    CHECK(p.ask(kCombo, CB_GETCURSEL) == 2);
    CHECK(act_on(w, act(Kind::kText, kCombo, 0, "BE")).empty());  // the lists compare in any case
    CHECK(p.ask(kCombo, CB_GETCURSEL) == 1);
    CHECK(p.told == Lines{"command 101/1", "command 101/1", "command 101/2", "command 103/1", "command 103/1"});
    p.told.clear();

    // Any number names a row, counted round the list; a list without rows has none, and that is no fault.
    CHECK(act_on(w, act(Kind::kAny, kList, 7)).empty());
    CHECK(p.ask(kList, LB_GETCURSEL) == 1);
    CHECK(act_on(w, act(Kind::kAny, kCombo, 65535)).empty());
    CHECK(p.ask(kCombo, CB_GETCURSEL) == 0);
    CHECK(p.told == Lines{"command 101/1", "command 103/1"});
    p.told.clear();
    SendDlgItemMessageW(w, kSeveral, LB_RESETCONTENT, 0, 0);
    CHECK(act_on(w, act(Kind::kAny, kSeveral, 4)).empty());
    CHECK(p.told.empty());
    for (const wchar_t* const row : {L"one", L"two", L"three"})
        SendDlgItemMessageW(w, kSeveral, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row));

    // A click in a list of several choices leaves its row alone.
    CHECK(act_on(w, act(Kind::kRow, kSeveral, 0)).empty());
    CHECK(act_on(w, act(Kind::kRow, kSeveral, 2)).empty());
    CHECK(p.ask(kSeveral, LB_GETSELCOUNT) == 1);
    CHECK(p.ask(kSeveral, LB_GETSEL, 2) > 0);
    p.told.clear();

    CHECK(act_on(w, act(Kind::kPress, kButton)).empty());
    CHECK(act_on(w, act(Kind::kCheck, kBox, 1)).empty());
    CHECK(IsDlgButtonChecked(w, kBox) == BST_CHECKED);
    CHECK(act_on(w, act(Kind::kCheck, kBox, 0)).empty());
    CHECK(IsDlgButtonChecked(w, kBox) == BST_UNCHECKED);
    CHECK(p.told == Lines{"command 107/0", "command 106/0", "command 106/0"});
    p.told.clear();

    CHECK(act_on(w, act(Kind::kSlide, kBar, 25)).empty());
    CHECK(act_on(w, act(Kind::kSlide, kUpright, 5)).empty());
    CHECK(p.told == Lines{"across 109/4/25", "across 109/8/0", "down 110/4/5", "down 110/8/0"});

    CHECK(act_on(w, act(Kind::kWrite, kEdit, 0, "first")).empty());
    CHECK(act_on(w, act(Kind::kWrite, kEdit, 0, "N\xc3\xa9 name and more")).empty());
    wchar_t text[32] = L"";
    GetDlgItemTextW(w, kEdit, text, 32);
    CHECK((std::wstring(text) == L"N\u00e9 name "));  // the field takes eight characters
}

TEST_CASE("scripted dialogs: a disabled control stands as it is") {
    Panel p;
    REQUIRE(p.open_modeless() != nullptr);
    CHECK(act_on(p.window(), act(Kind::kPress, kDisabled)).empty());
    EnableWindow(p.control(kList), FALSE);
    p.told.clear();
    CHECK(act_on(p.window(), act(Kind::kRow, kList, 1)).empty());
    CHECK(p.ask(kList, LB_GETCURSEL) == LB_ERR);
    CHECK(p.told.empty());
}

TEST_CASE("scripted dialogs: acts that cannot be say why and change nothing") {
    Panel p;
    REQUIRE(p.open_modeless() != nullptr);
    const HWND w = p.window();
    CHECK(act_on(w, act(Kind::kPress, 999)) == "there is no control 999");
    CHECK(act_on(w, act(Kind::kRow, 1, 0)) == "there is no control 1");
    CHECK(act_on(w, act(Kind::kPress, kList)) == "control 101 is no button");
    CHECK(act_on(w, act(Kind::kRow, kButton, 0)) == "control 107 is no list");
    CHECK(act_on(w, act(Kind::kAny, kButton, 0)) == "control 107 is no list");
    CHECK(act_on(w, act(Kind::kRow, kList, 3)) == "control 101 has 3 rows and no row 3");
    CHECK(act_on(w, act(Kind::kRow, kCombo, 65535)) == "control 103 has 3 rows and no row 65535");
    CHECK(act_on(w, act(Kind::kText, kList, 0, "delta")) == "control 101 has no row that starts with \"delta\"");
    CHECK(act_on(w, act(Kind::kDouble, kCombo)) == "control 103 is no list box");
    CHECK(act_on(w, act(Kind::kCheck, kButton, 1)) == "control 107 is no check box");
    CHECK(act_on(w, act(Kind::kCheck, kList, 1)) == "control 101 is no check box");
    CHECK(act_on(w, act(Kind::kWrite, kLabel, 0, "x")) == "control 111 is no text field");
    CHECK(act_on(w, act(Kind::kWrite, kFixed, 0, "x")) == "control 105 is read-only");
    CHECK(act_on(w, act(Kind::kSlide, kEdit, 1)) == "control 104 is no scroll bar");
    CHECK(act_on(w, act(Kind::kSlide, kBar, 91)) == "control 109 slides from 10 to 90, not to 91");
    CHECK(act_on(w, act(Kind::kSlide, kBar, 9)) == "control 109 slides from 10 to 90, not to 9");
    CHECK(p.told.empty());
    // Enter and Esc reach a dialog without a button of theirs.
    CHECK(act_on(w, act(Kind::kPress, IDCANCEL)).empty());
    CHECK(p.told == Lines{"command 2/0"});
}

TEST_CASE("scripted dialogs: boxes take their answers in order, then the least button") {
    Door d("+0 answer box manual after 30 with yes\n+0 answer box manual with cancel\n");
    CHECK(d.door.box(box_of("manual", MB_YESNOCANCEL)) == IDYES);
    CHECK(d.clock.now() == 130);
    CHECK(d.door.box(box_of("manual", MB_YESNOCANCEL)) == IDCANCEL);
    CHECK(d.door.box(box_of("manual", MB_YESNO)) == IDNO);
    CHECK(d.door.box(box_of("history", MB_OK | MB_ICONEXCLAMATION)) == IDOK);
    // The answer is told at the tick of the question, before its own time passes.
    CHECK(d.told == Lines{"given 3 at 100", "given 4 at 130", "unanswered box manual", "unanswered box history"});
    CHECK(d.log == Lines{"box manual answered by line 3, result 6", "box manual answered by line 4, result 2",
                         "box manual not answered, result 7", "box history not answered, result 1"});
    CHECK_FALSE(d.door.modal_open());
}

TEST_CASE("scripted dialogs: a box without the answer's button") {
    Door d("+0 answer box manual with retry\n");
    CHECK(d.door.box(box_of("manual", MB_YESNO)) == IDNO);
    CHECK(d.told == Lines{"given 3 at 100", "misfit box manual has no button retry"});
}

TEST_CASE("scripted dialogs: a dialog gets the answer's acts and what it posts to itself") {
    Door d("+0 answer dialog 5 after 20 with row 101 1; press 107; press 1; press 107\n");
    Panel p;
    p.posts_on = kButton;
    p.posted = {40, 41};
    p.ends_on = 1;
    CHECK(d.door.run(p) == 1);
    CHECK(d.clock.now() == 120);
    CHECK(p.told == Lines{"command 101/1", "command 107/0", "command 40/0", "command 41/0", "command 1/0"});
    CHECK_FALSE(IsWindow(p.window()));  // gone, as after a modal end
    CHECK(d.told == Lines{"given 3 at 100"});
    CHECK(d.log == Lines{"dialog 5 answered by line 3, result 1"});
}

TEST_CASE("scripted dialogs: the program's quit message stays for its loop") {
    Door d("+0 answer dialog 5 with press 107; press 1\n");
    Panel p;
    p.posts_on = kButton;
    p.posted = {40};
    p.ends_on = 1;
    PostQuitMessage(7);
    CHECK(d.door.run(p) == 1);
    CHECK(p.told == Lines{"command 107/0", "command 40/0", "command 1/0"});
    MSG m{};
    REQUIRE(PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE));
    while (m.message != WM_QUIT) REQUIRE(PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE));
    CHECK(m.wParam == 7);
}

TEST_CASE("scripted dialogs: the owner is active again after a dialog") {
    Panel main;
    REQUIRE(main.open_modeless() != nullptr);
    Door d("+0 answer dialog 6 with press 1\n");
    Panel p(6);
    p.owner = main.window();
    p.ends_on = 1;
    CHECK(d.door.run(p) == 1);
    CHECK(GetActiveWindow() == main.window());
}

TEST_CASE("scripted dialogs: a dialog without an answer is cancelled") {
    for (const int cancel : {333, IDCANCEL, IDOK}) {
        CAPTURE(cancel);
        Door d("");
        Panel p;
        p.ends_on = cancel;
        const int result = d.door.run(p);
        // The panel has no control 333, so that the game's Cancel cannot be pressed there.
        CHECK(result == (cancel == 333 ? -1 : cancel));
        CHECK(d.told[0] == "unanswered dialog 5");
        CHECK(d.told.size() == (cancel == 333 ? 2 : 1));
        CHECK_FALSE(IsWindow(p.window()));
    }
}

TEST_CASE("scripted dialogs: a dialog that the answer does not end") {
    Door open("+0 answer dialog 5 with press 107\n");
    Panel p;
    CHECK(open.door.run(p) == -1);
    CHECK(open.told == Lines{"given 3 at 100", "misfit dialog 5 is still open after the last act"});
    CHECK_FALSE(IsWindow(p.window()));

    Door wrong("+0 answer dialog 5 with press 900; press 1\n");
    Panel q;
    q.ends_on = 1;
    CHECK(wrong.door.run(q) == -1);
    CHECK(wrong.told == Lines{"given 3 at 100", "misfit dialog 5: there is no control 900"});
}

TEST_CASE("scripted dialogs: a dialog that cannot open, and one that never comes to rest") {
    Door d("+0 answer dialog 5 with press 1\n");
    Panel none;
    none.opens = false;
    CHECK(d.door.run(none) == -1);
    CHECK(d.log == Lines{"dialog 5 does not open"});

    Door e("+0 answer dialog 5 with press 107; press 1\n");
    Panel endless;
    endless.posts_on = kButton;
    endless.posted = {kButton};  // one more for each
    endless.ends_on = 1;
    CHECK(e.door.run(endless) == 1);
    CHECK(endless.told.size() > 100);
}

TEST_CASE("scripted dialogs: a file picker") {
    Door d("+0 answer pick install-set with \"set/\xc3\xa9.ini\"\n+0 answer pick install-set with cancel\n");
    is::PickRequest r;
    r.name = "install-set";
    const std::optional<std::filesystem::path> file = d.door.pick_file(r);
    REQUIRE(file);
    CHECK((file->wstring() == L"set/\u00e9.ini"));
    CHECK_FALSE(d.door.pick_file(r));
    CHECK_FALSE(d.door.pick_file(r));
    CHECK(d.told == Lines{"given 3 at 100", "given 4 at 100", "unanswered pick install-set"});
}

TEST_CASE("scripted dialogs: a popup menu posts the chosen command to its owner") {
    Panel owner;
    REQUIRE(owner.open_modeless() != nullptr);
    const is::platform::UniqueMenu menu(CreatePopupMenu());
    REQUIRE(menu);
    AppendMenuW(menu.get(), MF_STRING, 104, L"one");
    AppendMenuW(menu.get(), MF_STRING | MF_GRAYED, 105, L"two");
    is::PopupRequest r;
    r.name = "popup-menu";
    r.owner = owner.window();
    r.menu = menu.get();
    Door d(
        "+0 answer popup popup-menu with 104\n+0 answer popup popup-menu with 105\n"
        "+0 answer popup popup-menu with 106\n+0 answer popup popup-menu with none\n");
    for (int i = 0; i < 5; ++i) d.door.popup(r);
    MSG m{};
    int posted = 0;
    while (PeekMessageW(&m, owner.window(), WM_COMMAND, WM_COMMAND, PM_REMOVE)) {
        ++posted;
        CHECK(m.wParam == 104);
    }
    CHECK(posted == 1);
    CHECK(d.told == Lines{"given 3 at 100", "given 4 at 100", "misfit popup popup-menu has no item 105 to choose",
                          "given 5 at 100", "misfit popup popup-menu has no item 106 to choose", "given 6 at 100",
                          "unanswered popup popup-menu"});
}

TEST_CASE("scripted dialogs: the game's own dialogs") {
    const char* const original = std::getenv("IS_ORIGINAL_DIR");
    if (original == nullptr || !std::filesystem::is_directory(original)) {
        MESSAGE("IS_ORIGINAL_DIR not set: skipped");
        return;
    }
    const is::assets::AssetStore store(original);
    is::settings::IniFile ini(std::filesystem::temp_directory_path() / "is_scripted_dialogs_test.ini");
    is::dialogs::Env env;
    env.instance = GetModuleHandleW(nullptr);
    env.store = &store;
    env.ini = &ini;
    env.local_path = std::filesystem::temp_directory_path() / "is_scripted_dialogs_none";
    env.text_dir = env.ship_dir = original;
    env.x4 = env.x5 = 1;  // a player's wave: the exit dialog's Save & Exit is enabled
    env.lang = [&](int id) { return store.find_string(static_cast<std::uint16_t>(id)).value_or(std::string()); };

    Door d(
        "+0 answer dialog 267 with press 1\n"
        "+0 answer dialog 321 with write 322 \"SCRIPT\"; row 332 0; press 1\n"
        "+0 answer dialog 244 with press 593\n+0 answer dialog 244 with press 333\n");
    env.dialogs = &d.door;
    // Restore Game's NEW GAME leads to New Game in one call.
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdGameStart) == 1);
    CHECK(ini.get_string(is::settings::kGameSection, "ThePlayer", "") == "SCRIPT");
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdExit) == is::dialogs::kExitSave);
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdExit) == is::dialogs::kExitCancel);
    for (const std::string& line : d.told) CHECK(line.find("given") == 0);
    // Without an answer each dialog is cancelled.
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdExit) == is::dialogs::kExitCancel);
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdGameStart) == 0);
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdBenefits) == 0);
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdSaveGame) == 0);
    CHECK(d.told.size() == 8);
    for (const std::string& line : d.told) CHECK(line.find("misfit") == std::string::npos);
    // Save & Exit is disabled in the title: pressing it does nothing, and the dialog stays.
    env.x4 = 0;
    Door title("+0 answer dialog 244 with press 593\n");
    env.dialogs = &title.door;
    CHECK(is::dialogs::ordinal10(env, is::dialogs::kCmdExit) == -1);
    CHECK(title.told == Lines{"given 3 at 100", "misfit dialog 244 is still open after the last act"});
}
#endif
