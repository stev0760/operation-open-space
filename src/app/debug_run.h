// A debug run (ADR 0018): the program played by a script, with nobody at the keyboard and without
// waiting. App::debug_run holds it, from before the program's start-up to its end; it is null in a
// player's run, which asks nothing of this file. It gives the program its doors (a clock that the loop
// moves, a fixed date, the script's keys and answers), runs the loop of src/debug/run_loop.h over the
// window, and ends the run with one line and an exit code (src/debug/result.h). Win32 only.
#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "base/calendar.h"
#include "base/clock.h"
#include "base/doors.h"
#include "debug/answers.h"
#include "debug/event.h"
#include "debug/event_source.h"
#include "debug/record.h"
#include "debug/result.h"
#include "debug/run_loop.h"
#include "debug/script.h"
#include "debug/scripted_input.h"
#include "platform/asked_paints_win32.h"
#include "platform/own_desktop_win32.h"
#include "platform/scripted_dialogs_win32.h"
#include "platform/system_loops_win32.h"
#include "shell/options.h"

namespace is::nav {
class Win32Fs;  // nav/fs_win32.h
}  // namespace is::nav

namespace is::app {

class DebugRun final : public debug::LoopHost {
public:
    // `line` names the script it was read from (--script) and the INI (--ini).
    DebugRun(debug::Script script, const shell::Options& line);
    ~DebugRun() override = default;
    DebugRun(const DebugRun&) = delete;
    DebugRun& operator=(const DebugRun&) = delete;

    Doors doors() { return {&clock_, &calendar_, &input_, &dialogs_}; }
    // Finds the script's tree, leaves the user's desktop unless the run is watched, and keeps the
    // system's own loops away. The calling thread must hold no window yet. Returns why the run cannot
    // start; empty when it can.
    std::string prepare();
    // Opens the record that the command line asks for. False when it does not open.
    bool open_record();
    // Runs the program to the run's end; the exit code.
    int loop();
    // Ends the run at the next turn of the loop, or refuses it before the loop: for a part of the
    // program that cannot go on. The first call counts.
    void stop(debug::Outcome outcome, const std::string& why);
    // The run's end for a program that left its loop by an exception, or never reached it. After an
    // end it only gives the exit code.
    int end_outside_loop();

    // ---- what the program asks where a player's run asks the system
    // The program's frames are shown (--window).
    bool shows() const { return show_; }
    // The script has the program in the background (`focus away`).
    bool focus_away() const { return away_; }
    HWND active_window() const;
    HWND foreground_window() const;
    const debug::ScriptHeader& header() const { return header_; }
    // Whether the main window is the script's screen, where the INI asks for the full screen without a
    // menu; stops the run when it is not. Another INI gives a client of the system's own sizes: logged.
    bool window_fits();
    // The main window's client has another size. Logged when it is not the script's screen: the system's
    // menu bar and frame then have their part in the run, and another system's are another run's.
    void client_sized(int width, int height);
    // The windows' paints, which come when the program asks (app.h ask_paint).
    platform::AskedPaints& paints() { return paints_; }
    bool has_tree() const { return header_.tree.has_value(); }
    // The drive is the script's directory tree.
    bool is_tree(char letter) const { return header_.tree && header_.tree->letter == letter; }
    // Puts the script's directory tree into the file system as its drive; nothing without one.
    void map_tree(nav::Win32Fs& fs) const;
    // The drive the waves come from, by the INI: a line of the log when it is not the script's tree, as
    // the run then walks a disk of the machine.
    void note_drive(char letter) const;

    // ---- LoopHost
    bool drain() override;
    void timer() override;
    bool sound() override;
    std::string deliver(const debug::Event& e) override;
    std::uint32_t idle() override;
    bool playing() const override;
    debug::StateView view() const override;
    const std::optional<debug::RunResult>& stopped() const override { return stopped_; }
    void moved(std::uint32_t ms) override;

private:
    platform::ScriptedDialogs::Host dialog_host();
    // A line of the log when the screen has changed: the soak reads its screens and waves there.
    void note_state();
    // After a frame: ends the run when an invariant of the World does not hold (`set invariants on`).
    void check_invariants();
    // The rows of the Navigation window; none while it is closed.
    static std::vector<debug::NavigationRow> navigation_list();
    // The tick, the time and the frames of this moment.
    debug::RunResult result_now(debug::Outcome outcome, const std::string& why) const;
    // Writes the run's last lines, the first time; the exit code of that time.
    int finish(const debug::RunResult& r);

    // ---- deliver(), by the kind of the event
    std::string hand(const debug::KeyEvent& e);
    std::string hand(const debug::PointerEvent& e);
    std::string hand(const debug::ButtonEvent& e);
    std::string hand(const debug::JoystickEvent& e);
    std::string hand(const debug::KeyMessageEvent& e);
    std::string hand(const debug::CommandEvent& e);
    std::string hand(const debug::SystemEvent& e);
    std::string hand(const debug::CloseEvent& e);
    std::string hand(const debug::FocusEvent& e);
    std::string hand(const debug::NavigationEvent& e);
    std::string hand(const debug::StartEvent& e);
    std::string hand(const debug::NoteEvent& e);
    std::string hand(const debug::DriverEvent& e);
    // The loop's own, which it never hands over.
    std::string hand(const debug::CheckEvent&) { return {}; }
    std::string hand(const debug::EndEvent&) { return {}; }
    // The window a key goes to.
    HWND key_window() const;

    debug::ScriptHeader header_;
    std::filesystem::path tree_;    // the directory of header_.tree
    std::filesystem::path record_path_;  // empty: no record
    ManualClock clock_;
    FixedCalendar calendar_;
    debug::ScriptedInput input_;
    debug::AnswerBook book_;
    debug::RecordWriter record_;
    platform::ScriptedDialogs dialogs_;  // refers to book_ and clock_
    debug::ScriptSource source_;
    platform::OwnDesktop desktop_;
    platform::NoSystemLoops no_loops_;
    platform::AskedPaints paints_;

    bool show_ = false;
    std::uint32_t pace_ = 1;       // --pace
    std::uint32_t real_due_ = 0;   // of a watched run: the system clock's tick of the clock's moment
    std::uint32_t unpassed_ = 0;   // the clock's ms of a watched run that are no whole real one yet
    bool away_ = false;
    int state_ = 0;  // the screen of the last note_state()
    std::uint64_t checked_frames_ = 0;  // App::frames_run at the last check_invariants()
    std::optional<std::string> client_;  // the size window_fits() saw, or client_sized() since
    std::optional<debug::RunResult> stopped_;
    std::optional<int> exit_code_;  // of finish()
};

// Starts the debug run that a command line with --script asks for: App::debug_run and App::doors. The
// calling thread must hold no window yet. Returns the exit code when there is no run, with its line in
// the log: the command line or the script cannot be read, or a file it names is missing.
std::optional<int> begin_debug_run(const shell::OptionsResult& line);

}  // namespace is::app
