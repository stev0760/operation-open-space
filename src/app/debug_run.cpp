#include "app/debug_run.h"

#include <algorithm>
#include <csignal>
#include <memory>
#include <system_error>
#include <utility>
#include <variant>

#include "app/app.h"
#include "audio/audio.h"
#include "base/arith16.h"
#include "debug/keys.h"
#include "debug/state_log.h"
#include "debug/wall_calendar.h"
#include "dialogs/hooks.h"
#include "formats/bytes.h"
#include "nav/files.h"
#include "nav/fs_win32.h"
#include "nav/nav_win32.h"
#include "platform/crash_boxes_win32.h"
#include "platform/system_doors_win32.h"
#include "platform/text_win32.h"
#include "shell/command_table.h"
#include "shell/game_state.h"
#include "world/commands.h"
#include "world/flight.h"
#include "world/flight_hooks.h"
#include "world/hooks.h"
#include "world/invariants.h"
#include "world/state_digest.h"

namespace is::app {

namespace {

// The messages that one turn of the loop handles. A window that always posts one more would hold the
// loop for ever.
constexpr int kMostMessagesPerTurn = 100'000;
// How far a watched run may fall behind the real time and still catch up.
constexpr std::int32_t kMostLagMs = 200;

void say(const std::string& line) { log("debug run: " + line); }

// SIGABRT, by which a check of the standard library ends the program: the line that tells where it was.
void tell_abort(int) { say("aborted at" + platform::program_callers()); }

std::string size_text(int width, int height) { return std::to_string(width) + " x " + std::to_string(height); }

// The text on one line, as the run's last line takes it.
std::string on_one_line(std::string text) {
    while (!text.empty() && text.back() == '\n') text.pop_back();
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

// A message of the machine's own keyboard or mouse: a watched run gets them, and the script's do not
// come through the queue. The program's own posts of WM_KEYUP carry no lParam
// (shell/command_table.h) [BYTES seg2:0x13ce seg2:0x13d0].
bool is_real_input(const MSG& m) {
    switch (m.message) {
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP: return m.lParam != 0;
    default: break;
    }
    return (m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST) ||
           (m.message >= WM_NCMOUSEMOVE && m.message <= WM_NCXBUTTONDBLCLK);
}

// Sends a message through the program's dispatch, as the loop hands on one from the queue.
std::string hand_to_main(UINT msg, WPARAM wparam, LPARAM lparam) {
    if (g.main == nullptr) return "the program's window is closed";
    MSG m{g.main, msg, wparam, lparam, g.doors.clock->now(), {}};
    dispatch(m);
    return {};
}

std::filesystem::path script_directory(const shell::Options& line) {
    return line.script ? line.script->parent_path() : std::filesystem::path();
}

debug::ScriptHeader header_for(debug::ScriptHeader header, const shell::Options& line) {
    if (line.seed) header.seed = line.seed;
    if (line.trial_day) header.trial_day = line.trial_day;
    return header;
}

}  // namespace

DebugRun::DebugRun(debug::Script script, const shell::Options& line)
    : header_(header_for(script.header, line)),
      record_path_(line.record.value_or(std::filesystem::path())),
      clock_(header_.start_tick),
      calendar_(debug::calendar_of(header_.date)),
      book_(std::move(script.answers)),
      dialogs_(book_, clock_, dialog_host()),
      source_(std::move(script.events)),
      show_(line.window),
      pace_(static_cast<std::uint32_t>(line.pace.value_or(1))) {
    if (header_.tree)
        tree_ = (script_directory(line) / platform::wide_from_utf8(header_.tree->directory)).lexically_normal();
    input_.move_pointer(header_.screen_w / 2, header_.screen_h / 2);
}

platform::ScriptedDialogs::Host DebugRun::dialog_host() {
    platform::ScriptedDialogs::Host host;
    host.given = [this](const debug::Answer& a) { record_.answer(a, clock_.now()); };
    host.unanswered = [this](const std::string& what) {
        if (header_.unanswered == debug::Unanswered::kStop) stop(debug::Outcome::kUnanswered, what + " has no answer");
    };
    host.misfit = [this](const std::string& why) { stop(debug::Outcome::kUnanswered, why); };
    host.log = say;
    return host;
}

bool DebugRun::open_record() {
    if (record_path_.empty()) return true;
    debug::ScriptHeader header = header_;
    if (header.tree)  // as the record's own directory sees it
        header.tree->directory = tree_.lexically_proximate(record_path_.parent_path()).generic_u8string();
    if (header.tree && header.tree->directory.size() > debug::kMaxTextBytes) {
        say("the path from the record to the tree is longer than a script's text can be");
        return false;
    }
    return record_.open(record_path_, header);
}

std::string DebugRun::prepare() {
    std::error_code ec;
    if (has_tree() && !std::filesystem::is_directory(tree_, ec))
        return "the tree is no directory: " + header_.tree->directory;
    // Where the system refuses the desktop the run goes on in view: it is the same run. The desktop comes
    // before the hook: a thread with a hook cannot leave its desktop.
    const char* const where = show_              ? "shown"
                              : desktop_.enter() ? "on its own desktop"
                                                 : "on the user's desktop, as the system gives no other";
    if (!no_loops_.refuse()) return "the system refuses the hook that keeps its message loops away";
    say(std::string("the script starts at tick ") + std::to_string(header_.start_tick) + ", " + where);
    return {};
}

int DebugRun::loop() {
    debug::LoopLimits limits;
    limits.start_tick = header_.start_tick;
    limits.ms = header_.limit_ms;
    limits.frames = header_.limit_frames;
    limits.stuck_ms = header_.stuck_ms;
    real_due_ = g.system.clock.now();
    return finish(debug::run_loop(*this, clock_, source_, limits,
                                  [this](const debug::Event& e, std::uint32_t now) { record_.event(e, now); }));
}

void DebugRun::stop(debug::Outcome outcome, const std::string& why) {
    if (!stopped_) stopped_ = result_now(outcome, on_one_line(why));
}

debug::RunResult DebugRun::result_now(debug::Outcome outcome, const std::string& why) const {
    return debug::result_at(outcome, why, header_.start_tick, clock_.now(), g.frames_run);
}

int DebugRun::end_outside_loop() {
    if (exit_code_) return *exit_code_;
    return finish(stopped_ ? *stopped_ : result_now(debug::Outcome::kRefused, "the program did not start"));
}

int DebugRun::finish(const debug::RunResult& r) {
    if (exit_code_) return *exit_code_;
    exit_code_ = debug::exit_code(r.outcome);
    if (g.state_log) {
        g.state_log->end(debug::outcome_word(r.outcome), {r.tick, r.frames, g.game.state()});
        if (g.state_log->failed()) say("the state log could not be written to its end");
    }
    if (record_.failed()) say("the record could not be written to its end");
    for (const debug::Answer* const a : book_.unused())
        say("line " + std::to_string(a->line) + "'s answer was not asked for");
    log(debug::result_line(r));
    return *exit_code_;
}

// ---- where a player's run asks the system

// The windows that take the keys are the main window and, while it is open, Navigation.
HWND DebugRun::active_window() const {
    if (away_) return nullptr;
    const HWND navigation = g.nav->window();
    return navigation != nullptr ? navigation : g.main;
}

// Away, it is the desktop, and never null: the timer's focus test compares with the Navigation window,
// which is null while it is closed.
HWND DebugRun::foreground_window() const { return away_ ? GetDesktopWindow() : active_window(); }

bool DebugRun::window_fits() {
    RECT client{};
    GetClientRect(g.main, &client);
    const std::string size = size_text(client.right, client.bottom);
    client_ = size;
    if (g.keys.full == 0 || g.keys.menu != 0) {
        say("the INI's Full or Menu leaves the client's size to the system: " + size);
        return true;
    }
    if (client.right == header_.screen_w && client.bottom == header_.screen_h) return true;
    stop(debug::Outcome::kRefused, "the window is " + size + ", not " + size_text(header_.screen_w, header_.screen_h));
    return false;
}

void DebugRun::client_sized(int width, int height) {
    const std::string size = size_text(width, height);
    if (!client_ || size == *client_) return;
    client_ = size;
    say(width == header_.screen_w && height == header_.screen_h
            ? "the window is the script's screen again"
            : "the window's client is " + size + " from here on, as the system's menu bar and frame leave it");
}

void DebugRun::map_tree(nav::Win32Fs& fs) const {
    if (header_.tree) fs.map_drive(header_.tree->letter, tree_.wstring());
}

void DebugRun::note_drive(char letter) const {
    if (is_tree(letter)) return;
    say(std::string("the INI's Drive is ") + letter + ", which is no tree of the script: the waves come from a disk of this machine");
}

// ---- the loop's side

bool DebugRun::drain() {
    MSG m{};
    for (int i = 0; i < kMostMessagesPerTurn; ++i) {
        if (!PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            // As the system's WM_PAINT, which comes when nothing else waits.
            if (paints_.deliver(g.main)) continue;
            return false;
        }
        if (m.message == WM_QUIT) return true;
        if (!is_real_input(m)) dispatch(m);
    }
    stop(debug::Outcome::kStuck, "the window's messages do not end");
    return false;
}

void DebugRun::timer() {
    if (g.main != nullptr) hand_to_main(WM_TIMER, kTimerId, 0);
}

bool DebugRun::sound() { return g.sound->advance(); }

std::uint32_t DebugRun::idle() {
    const std::uint32_t wait = idle_wait();
    note_state();
    check_invariants();
    return wait;
}

void DebugRun::note_state() {
    const int state = g.game.state();
    if (state == state_) return;
    const world::World& w = world::current();
    const world::WaveSummary wave = world::summary(w);
    say("state " + std::to_string(state_) + " -> " + std::to_string(state) + " at tick " +
        std::to_string(clock_.now()) + ", wave " + std::to_string(wave.wave) + ", kind " + std::to_string(w.kind) +
        ", " + std::to_string(wave.seconds) + " s, score " + std::to_string(wave.score) + ", " +
        std::to_string(wave.icons_captured) + " captured");
    state_ = state;
}

void DebugRun::check_invariants() {
    if (!header_.invariants || stopped_ || g.frames_run == checked_frames_) return;
    checked_frames_ = g.frames_run;
    const int state = g.game.state();
    const std::optional<world::Breach> breach = world::first_breach(world::current(), shell::within_a_wave(state));
    if (!breach) return;
    if (g.state_log) g.state_log->broken(*breach, {clock_.now(), g.frames_run, state});
    stop(debug::Outcome::kBroken, world::breach_text(*breach));
}

bool DebugRun::playing() const { return g.running; }

std::vector<debug::NavigationRow> DebugRun::navigation_list() {
    std::vector<debug::NavigationRow> list;
    const nav::Tree* const tree = g.nav->tree();
    if (tree == nullptr) return list;
    for (std::size_t i = 0; i < tree->rows().size(); ++i) {
        const nav::RowDigits digits = nav::parse_row(tree->rows()[i]);
        debug::NavigationRow row;
        row.state = digits.state;
        row.more = i > 0 && digits.sub == nav::kSubCollapsed;  // the root's list is always shown
        row.kind = nav::classify(digits.name + "\\", g.nav->strings());
        list.push_back(row);
    }
    return list;
}

debug::StateView DebugRun::view() const {
    const world::World& w = world::current();
    const world::WaveSummary wave = world::summary(w);
    debug::StateView v;
    v.tick = clock_.now();
    v.frames = g.frames_run;
    v.state = g.game.state();
    v.wave = wave.wave;
    v.seconds = wave.seconds;
    v.score = wave.score;
    v.credit = wave.credit;
    v.ships = wave.ships_alive;
    v.icons = wave.icons_left;
    v.playing = g.running;
    v.navigation = g.nav->window() != nullptr;
    v.joystick = world::flight_globals().joystick != 0;
    v.edition = g.edition.edition;
    v.trial_day = g.edition.day;
    v.navigation_list = navigation_list();
    const world::CommandWords& commands = world::command_words(w);
    v.asked_order = commands.req_order;
    v.asked_pool = commands.req_pool;
    v.asked_rec = commands.req_rec;
    v.asked_at = commands.req_time;
    v.world = &w;
    return v;
}

void DebugRun::moved(std::uint32_t ms) {
    if (!show_) return;
    const std::uint32_t clock_ms = unpassed_ + ms;
    unpassed_ = clock_ms % pace_;
    real_due_ += clock_ms / pace_;
    // Against the time that the program itself took. What a slow stretch lost is not made up in a rush.
    const std::uint32_t real_now = g.system.clock.now();
    const std::int32_t ahead = to_i32(real_due_ - real_now);
    if (ahead > 0) g.system.clock.rest(Rest::kShow, static_cast<std::uint32_t>(ahead));
    else if (ahead < -kMostLagMs) real_due_ = real_now;
}

std::string DebugRun::deliver(const debug::Event& e) {
    return std::visit([this](const auto& what) { return hand(what); }, e.what);
}

HWND DebugRun::key_window() const {
    const HWND navigation = g.nav->window();
    if (navigation == nullptr) return g.main;
    const HWND focus = GetFocus();
    return focus != nullptr && IsChild(navigation, focus) ? focus : navigation;
}

std::string DebugRun::hand(const debug::KeyEvent& e) {
    const bool was_down = input_.set_key(e);
    const auto& keys = input_.message_state();
    platform::set_message_keys(keys);
    if (away_) return {};  // the message goes to the program in the foreground
    const HWND window = key_window();
    if (window == nullptr) return "the program's window is closed";
    const debug::KeyMessage k = debug::key_message(e.vk, e.down, was_down, keys[debug::kKeyCtrl], keys[debug::kKeyAlt]);
    MSG m{window, k.msg, k.wparam, static_cast<LPARAM>(static_cast<LONG>(k.lparam)), clock_.now(), {}};
    dispatch(m);
    return {};
}

std::string DebugRun::hand(const debug::PointerEvent& e) {
    input_.move_pointer(e.x, e.y);
    return {};
}

std::string DebugRun::hand(const debug::ButtonEvent& e) {
    input_.move_pointer(e.x, e.y);
    if (g.main == nullptr) return "the program's window is closed";
    // Where a player's click would not reach the client either, the program gets none.
    const auto lost = [&](const char* why) {
        say("the button at " + std::to_string(e.x) + ", " + std::to_string(e.y) + " reaches nothing: " + why);
        return std::string();
    };
    if (!IsWindowEnabled(g.main)) return lost("the Navigation window is open");
    POINT at{e.x, e.y};
    ScreenToClient(g.main, &at);
    RECT client{};
    GetClientRect(g.main, &client);
    if (!PtInRect(&client, at)) return lost("it is outside the window's client");
    const LPARAM point = MAKELPARAM(static_cast<WORD>(at.x), static_cast<WORD>(at.y));
    const bool right = e.button == debug::Button::kRight;
    const WPARAM held = right ? MK_RBUTTON : MK_LBUTTON;
    switch (e.press) {
    case debug::Press::kDown: return hand_to_main(right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, held, point);
    case debug::Press::kDouble: return hand_to_main(right ? WM_RBUTTONDBLCLK : WM_LBUTTONDBLCLK, held, point);
    case debug::Press::kUp: return hand_to_main(right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, point);
    }
    return {};
}

std::string DebugRun::hand(const debug::JoystickEvent& e) {
    input_.set_joystick(e.reading);
    return {};
}

std::string DebugRun::hand(const debug::KeyMessageEvent& e) {
    return hand_to_main(e.alt ? kMsgAltKey : kMsgCtrlKey, e.vk, 0);
}

std::string DebugRun::hand(const debug::CommandEvent& e) { return hand_to_main(WM_COMMAND, e.id, 0); }

std::string DebugRun::hand(const debug::SystemEvent& e) { return hand_to_main(WM_SYSCOMMAND, e.code, 0); }

std::string DebugRun::hand(const debug::CloseEvent& e) {
    return e.ask ? hand_to_main(WM_SYSCOMMAND, shell::kScClose, 0) : hand_to_main(WM_CLOSE, 0, 0);
}

std::string DebugRun::hand(const debug::FocusEvent& e) {
    away_ = !e.here;
    // The activation that brings the program back gives its window the focus.
    if (e.here && g.main != nullptr) SendMessageW(g.main, WM_SETFOCUS, 0, 0);
    return {};
}

std::string DebugRun::hand(const debug::NavigationEvent& e) {
    const HWND navigation = g.nav->window();
    return navigation != nullptr ? platform::act_on(navigation, e.act) : "the Navigation window is not open";
}

std::string DebugRun::hand(const debug::StartEvent&) {
    if (!g.calibrated) return "a wave cannot start before the intro has measured the speed";
    // What New Game would have set: without it Navigation, after the wave, opens on the machine's C:.
    dialogs::take_drive_from_ini();
    request_state(shell::kWave);
    return {};
}

std::string DebugRun::hand(const debug::NoteEvent& e) {
    say("note: " + e.text);
    return {};
}

std::string DebugRun::hand(const debug::DriverEvent& e) {
    say(debug::words_of(e));
    return {};
}

// ---- the start

std::optional<int> begin_debug_run(const shell::OptionsResult& line) {
    platform::end_without_crash_boxes();
    if (std::signal(SIGABRT, tell_abort) == SIG_ERR) say("an abort will not tell where it was");
    // A run that has no script to begin with has no clock and no answers either: its line alone.
    const auto no_run = [](debug::Outcome outcome, std::string why) {
        debug::RunResult r;
        r.outcome = outcome;
        r.detail = std::move(why);
        log(debug::result_line(r));
        return debug::exit_code(outcome);
    };
    if (!line.error.empty()) return no_run(debug::Outcome::kRefused, line.error);
    if (!line.options.script) return no_run(debug::Outcome::kRefused, "there is no script");
    debug::ScriptResult read = debug::load_script(*line.options.script);
    if (!read.script) {
        const std::string where = read.line > 0 ? "line " + std::to_string(read.line) + ": " : std::string();
        return no_run(debug::Outcome::kBadScript, where + read.reason);
    }
    g.debug_run = std::make_unique<DebugRun>(std::move(*read.script), line.options);
    // The script's answers come through the door that every box and dialog passes, as the system's do.
    g.doors = g.debug_run->doors();
    g.closing_door.lead_to(*g.doors.dialogs);
    g.doors.dialogs = &g.closing_door;
    g.sound->play_by_clock();
    if (g.debug_run->header().seed) g.rng.force_seed(*g.debug_run->header().seed);
    g.trial_day = g.debug_run->header().trial_day;
    if (const std::string why = g.debug_run->prepare(); !why.empty()) {
        g.debug_run->stop(debug::Outcome::kRefused, why);
        return g.debug_run->end_outside_loop();
    }
    return std::nullopt;
}

}  // namespace is::app
