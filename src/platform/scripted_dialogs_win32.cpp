#ifdef _WIN32
#include "platform/scripted_dialogs_win32.h"

#include <string_view>
#include <utility>

#include "debug/words.h"
#include "platform/text_win32.h"

namespace is::platform {

using debug::Answer;
using debug::Asked;
using debug::ControlAct;

namespace {

// The Cancel of the game's dialogs, beside the system's IDCANCEL.
constexpr int kGameCancel = 333;
// The commands a dialog may post to itself after one act: more means that it never comes to rest.
constexpr int kMostPosted = 1000;

std::string control_name(int id) { return "control " + std::to_string(id); }

bool is_class(HWND control, const char* name) { return lstrcmpiA(window_class_name(control).c_str(), name) == 0; }
bool has_style(HWND control, LONG style) { return (GetWindowLongW(control, GWL_STYLE) & style) == style; }

// The notice of a control to the window it stands in.
void notify(HWND window, HWND control, int id, WORD code) {
    SendMessageW(window, WM_COMMAND, MAKEWPARAM(static_cast<WORD>(id), code), reinterpret_cast<LPARAM>(control));
}

// The messages of the two kinds of list.
struct ListKind {
    UINT count = 0, find = 0, select = 0;
    WORD changed = 0;
};
constexpr ListKind kListBox = {LB_GETCOUNT, LB_FINDSTRING, LB_SETCURSEL, LBN_SELCHANGE};
constexpr ListKind kComboBox = {CB_GETCOUNT, CB_FINDSTRING, CB_SETCURSEL, CBN_SELCHANGE};

std::string choose_row(HWND window, HWND control, const ControlAct& act) {
    const bool combo = is_class(control, "ComboBox");
    if (!combo && !is_class(control, "ListBox")) return control_name(act.id) + " is no list";
    const ListKind& list = combo ? kComboBox : kListBox;
    const LRESULT rows = SendMessageW(control, list.count, 0, 0);
    if (act.kind == ControlAct::Kind::kAny && rows <= 0) return {};
    LRESULT row = act.kind == ControlAct::Kind::kAny ? act.number % rows : act.number;
    if (act.kind == ControlAct::Kind::kText) {
        const std::wstring text = wide_from_utf8(act.text);
        row = SendMessageW(control, list.find, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(text.c_str()));
        if (row < 0) return control_name(act.id) + " has no row that starts with \"" + act.text + "\"";
    }
    if (row >= rows)
        return control_name(act.id) + " has " + std::to_string(rows) + " rows and no row " + std::to_string(row);
    if (!combo && (GetWindowLongW(control, GWL_STYLE) & (LBS_MULTIPLESEL | LBS_EXTENDEDSEL)) != 0) {
        // A click in a list of several choices leaves its own row chosen alone.
        SendMessageW(control, LB_SETSEL, FALSE, -1);
        SendMessageW(control, LB_SETSEL, TRUE, row);
    } else {
        SendMessageW(control, list.select, static_cast<WPARAM>(row), 0);
    }
    notify(window, control, act.id, list.changed);
    return {};
}

std::string set_check(HWND window, HWND control, const ControlAct& act) {
    const LONG type = GetWindowLongW(control, GWL_STYLE) & BS_TYPEMASK;
    const bool checks = type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || type == BS_RADIOBUTTON ||
                        type == BS_3STATE || type == BS_AUTO3STATE || type == BS_AUTORADIOBUTTON;
    if (!is_class(control, "Button") || !checks) return control_name(act.id) + " is no check box";
    SendMessageW(control, BM_SETCHECK, act.number != 0 ? BST_CHECKED : BST_UNCHECKED, 0);
    notify(window, control, act.id, BN_CLICKED);
    return {};
}

std::string write_text(HWND control, const ControlAct& act) {
    if (!is_class(control, "Edit")) return control_name(act.id) + " is no text field";
    if (has_style(control, ES_READONLY)) return control_name(act.id) + " is read-only";
    // Put in as typed: the field's own limit cuts it.
    const std::wstring text = wide_from_utf8(act.text);
    SendMessageW(control, EM_SETSEL, 0, -1);
    SendMessageW(control, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
    return {};
}

// The thumb let go at a position. The window moves the bar itself, as after the user's hand.
std::string slide(HWND window, HWND control, const ControlAct& act) {
    if (!is_class(control, "ScrollBar")) return control_name(act.id) + " is no scroll bar";
    int least = 0, most = 0;
    GetScrollRange(control, SB_CTL, &least, &most);
    if (act.number < least || act.number > most)
        return control_name(act.id) + " slides from " + std::to_string(least) + " to " + std::to_string(most) +
               ", not to " + std::to_string(act.number);
    const UINT msg = has_style(control, SBS_VERT) ? WM_VSCROLL : WM_HSCROLL;
    const auto bar = reinterpret_cast<LPARAM>(control);
    SendMessageW(window, msg, MAKEWPARAM(SB_THUMBPOSITION, static_cast<WORD>(act.number)), bar);
    SendMessageW(window, msg, MAKEWPARAM(SB_ENDSCROLL, 0), bar);
    return {};
}

// Hands a dialog the commands it has posted to itself (the double click of a list, a first command from
// its start).
void hand_posted(HWND dialog) {
    MSG m{};
    for (int i = 0; i < kMostPosted && IsWindow(dialog); ++i) {
        if (!PeekMessageW(&m, dialog, WM_COMMAND, WM_COMMAND, PM_REMOVE)) return;
        if (m.message == WM_QUIT) {  // no filter keeps it out [REF Win32 SDK PeekMessage]: the loop's
            PostQuitMessage(static_cast<int>(m.wParam));
            return;
        }
        DispatchMessageW(&m);
    }
}

}  // namespace

std::string act_on(HWND window, const ControlAct& act) {
    const HWND control = GetDlgItem(window, act.id);
    const bool press = act.kind == ControlAct::Kind::kPress;
    if (control == nullptr) {
        // Enter and Esc give a dialog these two without a button of theirs.
        if (!press || (act.id != IDOK && act.id != IDCANCEL)) return "there is no " + control_name(act.id);
        notify(window, nullptr, act.id, BN_CLICKED);
        return {};
    }
    if (!IsWindowEnabled(control)) return {};
    switch (act.kind) {
    case ControlAct::Kind::kPress:
        if (!is_class(control, "Button")) return control_name(act.id) + " is no button";
        notify(window, control, act.id, BN_CLICKED);
        return {};
    case ControlAct::Kind::kRow:
    case ControlAct::Kind::kAny:
    case ControlAct::Kind::kText: return choose_row(window, control, act);
    case ControlAct::Kind::kDouble:
        if (!is_class(control, "ListBox")) return control_name(act.id) + " is no list box";
        notify(window, control, act.id, LBN_DBLCLK);
        return {};
    case ControlAct::Kind::kCheck: return set_check(window, control, act);
    case ControlAct::Kind::kWrite: return write_text(control, act);
    case ControlAct::Kind::kSlide: return slide(window, control, act);
    }
    return {};
}

ScriptedDialogs::ScriptedDialogs(debug::AnswerBook& book, ManualClock& clock, Host host)
    : book_(book), clock_(clock), host_(std::move(host)) {}

const Answer* ScriptedDialogs::answer_to(Asked asked, const std::string& name, int dialog, const std::string& what) {
    const Answer* const answer = book_.take(asked, name, dialog, clock_.now());
    if (answer == nullptr) {
        host_.unanswered(what);
        return nullptr;
    }
    host_.given(*answer);
    clock_.advance(answer->takes);
    return answer;
}

void ScriptedDialogs::log_answer(const std::string& what, const Answer* answer, int result) {
    host_.log(what + (answer != nullptr ? " answered by line " + std::to_string(answer->line) : " not answered") +
              ", result " + std::to_string(result));
}

int ScriptedDialogs::box(const BoxRequest& r) {
    const std::string what = std::string("box ") + r.name;
    const Answer* const answer = answer_to(Asked::kBox, r.name, 0, what);
    int button = debug::least_button(r.flags);
    if (answer != nullptr) {
        if (debug::box_has_button(r.flags, answer->button)) button = answer->button;
        else host_.misfit(what + " has no button " + std::string(debug::word_of(debug::kBoxButtonWords, answer->button)));
    }
    log_answer(what, answer, button);
    return button;
}

void ScriptedDialogs::answer_dialog(ModalDialog& d, HWND window, const Answer* answer, const std::string& what) {
    hand_posted(window);
    if (answer == nullptr) {
        for (const int id : {kGameCancel, IDCANCEL, IDOK}) {
            if (d.ended()) return;
            ControlAct cancel;
            cancel.id = id;
            // Ignored: a dialog need not have each of the three.
            static_cast<void>(act_on(window, cancel));
            hand_posted(window);
        }
    } else {
        for (const ControlAct& act : answer->acts) {
            if (d.ended()) return;
            const std::string why = act_on(window, act);
            if (!why.empty()) {
                host_.misfit(what + ": " + why);
                return;
            }
            hand_posted(window);
        }
    }
    if (!d.ended()) host_.misfit(what + " is still open after the last act");
}

int ScriptedDialogs::run(ModalDialog& d) {
    const std::string what = "dialog " + std::to_string(d.dialog_id());
    const Answer* const answer = answer_to(Asked::kDialog, {}, d.dialog_id(), what);
    const auto window = static_cast<HWND>(d.open_modeless());
    if (window == nullptr) {
        host_.log(what + " does not open");
        return -1;
    }
    const HWND owner = GetWindow(window, GW_OWNER);
    answer_dialog(d, window, answer, what);
    const int result = d.ended() ? d.result() : -1;
    // The end of a modal dialog: its window goes and its owner is active again.
    if (IsWindow(window)) DestroyWindow(window);
    if (owner != nullptr) SetActiveWindow(owner);
    log_answer(what, answer, result);
    return result;
}

std::optional<std::filesystem::path> ScriptedDialogs::pick_file(const PickRequest& r) {
    const std::string what = std::string("pick ") + r.name;
    const Answer* const answer = answer_to(Asked::kPick, r.name, 0, what);
    std::optional<std::filesystem::path> file;
    if (answer != nullptr && answer->file) file = wide_from_utf8(*answer->file);
    log_answer(what, answer, file ? 1 : 0);
    return file;
}

void ScriptedDialogs::popup(const PopupRequest& r) {
    const std::string what = std::string("popup ") + r.name;
    const Answer* const answer = answer_to(Asked::kPopup, r.name, 0, what);
    const UINT command = answer != nullptr ? answer->command : 0;
    if (command != 0) {
        const UINT state = GetMenuState(static_cast<HMENU>(r.menu), command, MF_BYCOMMAND);
        if (state == static_cast<UINT>(-1) || (state & (MF_GRAYED | MF_DISABLED)) != 0)
            host_.misfit(what + " has no item " + std::to_string(command) + " to choose");
        else
            PostMessageW(static_cast<HWND>(r.owner), WM_COMMAND, command, 0);
    }
    log_answer(what, answer, static_cast<int>(command));
}

}  // namespace is::platform
#endif
