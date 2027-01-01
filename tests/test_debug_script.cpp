// A debug run's script: the grammar, its bounds and its faults (src/debug/script.h).
#include "debug/script.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <variant>
#include <vector>

#include "debug_temp_file.h"
#include "doctest.h"

using is::debug::Answer;
using is::debug::Asked;
using is::debug::Button;
using is::debug::ButtonEvent;
using is::debug::CheckEvent;
using is::debug::CloseEvent;
using is::debug::CommandEvent;
using is::debug::Compare;
using is::debug::ControlAct;
using is::debug::DriverEvent;
using is::debug::EndEvent;
using is::debug::Event;
using is::debug::FocusEvent;
using is::debug::JoystickEvent;
using is::debug::KeyEvent;
using is::debug::KeyMessageEvent;
using is::debug::load_script;
using is::debug::NavigationEvent;
using is::debug::NoteEvent;
using is::debug::parse_script;
using is::debug::PointerEvent;
using is::debug::Press;
using is::debug::Script;
using is::debug::ScriptHeader;
using is::debug::ScriptResult;
using is::debug::StartEvent;
using is::debug::SystemEvent;
using is::debug::Unanswered;
using is::debug::ValueName;

namespace {

const std::string kFirst = "open-space script 1\n";

// The script of these lines below the first one, which must parse.
Script parsed(const std::string& lines) {
    const ScriptResult r = parse_script(kFirst + lines);
    CAPTURE(lines);
    REQUIRE_MESSAGE(r.script, r.line << ": " << r.reason);
    CHECK(r.reason.empty());
    return *r.script;
}

// The fault of a whole text as the program prints it.
std::string fault_of_text(const std::string& text) {
    const ScriptResult r = parse_script(text);
    CHECK_FALSE(r.script);
    return r.line == 0 ? r.reason : "line " + std::to_string(r.line) + ": " + r.reason;
}
// The fault of these lines below the first one.
std::string fault(const std::string& lines) { return fault_of_text(kFirst + lines); }

// The first event of a script, which is of the kind T.
template <typename T>
T first(const std::string& lines) {
    const Script s = parsed(lines);
    CAPTURE(lines);
    REQUIRE_FALSE(s.events.empty());
    const T* const what = std::get_if<T>(&s.events.front().what);
    REQUIRE(what != nullptr);
    return *what;
}

ControlAct act(const std::string& words) { return first<NavigationEvent>("+0 navigate " + words).act; }

Answer answer(const std::string& words) {
    const Script s = parsed("+0 answer " + words);
    REQUIRE(s.answers.size() == 1);
    return s.answers.front();
}

// The keys of a script and their ticks: "11+@0 41+@0 41-@60 11-@60".
std::string keys_of(const Script& s) {
    std::string all;
    for (const Event& e : s.events) {
        const auto* const key = std::get_if<KeyEvent>(&e.what);
        if (key == nullptr) continue;
        all += (all.empty() ? "" : " ") + std::to_string(key->vk) + (key->down ? "+@" : "-@") + std::to_string(e.at);
    }
    return all;
}

}  // namespace

// ---- the text

TEST_CASE("debug script: the first line alone is a script, with every setting at its default") {
    const ScriptResult r = parse_script("open-space script 1");
    REQUIRE(r.script);
    const ScriptHeader& h = r.script->header;
    CHECK(h.start_tick == 0);
    CHECK(h.date.year == 2001);
    CHECK(h.date.month == 1);
    CHECK(h.date.day == 3);
    CHECK(h.date.hour == 12);
    CHECK(h.date.minute == 30);
    CHECK(h.date.second == 0);
    CHECK(h.screen_w == 1024);
    CHECK(h.screen_h == 768);
    CHECK_FALSE(h.limit_ms);
    CHECK_FALSE(h.limit_frames);
    CHECK(h.stuck_ms == 60000);
    CHECK_FALSE(h.seed);
    CHECK_FALSE(h.trial_day);
    CHECK_FALSE(h.tree);
    CHECK(h.unanswered == Unanswered::kLeast);
    CHECK_FALSE(h.invariants);
    // The end stands a minute behind the check for a hang.
    REQUIRE(r.script->events.size() == 1);
    CHECK(std::holds_alternative<EndEvent>(r.script->events[0].what));
    CHECK(r.script->events[0].at == 120000);
    CHECK(r.script->events[0].line == 0);
}

TEST_CASE("debug script: line ends, blank lines, comments and tabs") {
    const std::string body = "\n# a comment, with \"quotes\nset tick 5   # five\n\t \n+1\tstart# at once\n+0 note \"# is text\"\n+2 end";
    const Script s = parsed(body);
    CHECK(s.header.start_tick == 5);
    REQUIRE(s.events.size() == 3);
    CHECK(s.events[0].at == 6);
    CHECK(s.events[0].line == 6);
    CHECK(std::get<NoteEvent>(s.events[1].what).text == "# is text");
    CHECK(s.events[2].line == 8);

    std::string dos = kFirst + body;
    for (std::size_t at = dos.find('\n'); at != std::string::npos; at = dos.find('\n', at + 2)) dos.insert(at, "\r");
    const ScriptResult r = parse_script(dos);
    REQUIRE(r.script);
    CHECK(r.script->events.size() == 3);
    CHECK(r.script->events[2].line == 8);
}

TEST_CASE("debug script: every setting takes its value and its bounds") {
    const ScriptHeader h = parsed(
                               "set unanswered stop\nset tree D \"a \\\"b\\\" \\\\ \xc3\xa4\"\nset seed 0Fe\n"
                               "set stuck 1000\nset frames 4294967295\nset limit 0x10\nset screen 640 4320\n"
                               "set date 2096-02-29 23:59:58\nset tick 0xffffffff\nset invariants on\n")
                               .header;
    CHECK(h.unanswered == Unanswered::kStop);
    CHECK(h.invariants);
    CHECK_FALSE(parsed("set invariants off\n").header.invariants);
    REQUIRE(h.tree);
    CHECK(h.tree->letter == 'D');
    CHECK(h.tree->directory == "a \"b\" \\ \xc3\xa4");
    CHECK(h.seed == 0x0fe);
    CHECK(h.stuck_ms == 1000);
    CHECK(h.limit_frames == 4294967295u);
    CHECK(h.limit_ms == 16);
    CHECK(h.screen_w == 640);
    CHECK(h.screen_h == 4320);
    CHECK(h.date.year == 2096);
    CHECK(h.date.month == 2);
    CHECK(h.date.day == 29);
    CHECK(h.date.hour == 23);
    CHECK(h.date.minute == 59);
    CHECK(h.date.second == 58);
    CHECK(h.start_tick == 0xffffffffu);
    CHECK(parsed("set limit 0\nset frames 0\nset seed ffff").header.limit_ms == 0);
    CHECK(parsed("set trial-day 1").header.trial_day == 1);
    CHECK(parsed("set trial-day 32767").header.trial_day == 32767);
    CHECK(fault("set trial-day 0") == "line 2: the day is outside 1 ... 32767: 0");
    CHECK(fault("set trial-day 32768") == "line 2: the day is outside 1 ... 32767: 32768");
    CHECK(parsed("set date 2000-02-29 00:00:00").header.date.day == 29);
    CHECK(parsed("set date 1980-12-31 00:00:00").header.date.month == 12);
}

// ---- the verbs

TEST_CASE("debug script: keys go down and up, alone and as a chord") {
    CHECK(keys_of(parsed("+10 key down a\n+5 key up A\n+0 key down vk5B")) == "65+@10 65-@15 91+@15");
    CHECK(keys_of(parsed("+0 tap esc")) == "27+@0 27-@60");
    CHECK(keys_of(parsed("+100 tap ctrl+Alt+plus+X for 7")) ==
          "17+@100 18+@100 107+@100 88+@100 88-@107 107-@107 18-@107 17-@107");
    // The release takes its place among the lines that follow, before those of its own tick.
    CHECK(keys_of(parsed("+0 tap a for 20\n+10 tap b for 5\n+10 key down c")) ==
          "65+@0 66+@10 66-@15 65-@20 67+@20");
}

TEST_CASE("debug script: the pointer, the buttons and the joystick") {
    const auto p = first<PointerEvent>("+0 pointer -32768 32767");
    CHECK(p.x == -32768);
    CHECK(p.y == 32767);
    const auto b = first<ButtonEvent>("+0 button right double 3 -4");
    CHECK(b.button == Button::kRight);
    CHECK(b.press == Press::kDouble);
    CHECK(b.x == 3);
    CHECK(b.y == -4);
    CHECK(first<ButtonEvent>("+0 button left down 0 0").press == Press::kDown);
    CHECK(first<ButtonEvent>("+0 button left up 0 0").press == Press::kUp);

    const Script click = parsed("+0 click left 300 200 for 90");
    REQUIRE(click.events.size() == 3);
    const auto& down = std::get<ButtonEvent>(click.events[0].what);
    const auto& up = std::get<ButtonEvent>(click.events[1].what);
    CHECK(down.press == Press::kDown);
    CHECK(up.press == Press::kUp);
    CHECK(up.button == Button::kLeft);
    CHECK(up.x == 300);
    CHECK(up.y == 200);
    CHECK(click.events[1].at == 90);
    CHECK(parsed("+0 click right 0 0").events[1].at == 60);

    const auto stick = first<JoystickEvent>("+0 joystick 0 65535 0x80000001");
    REQUIRE(stick.reading);
    CHECK(stick.reading->x == 0);
    CHECK(stick.reading->y == 65535);
    CHECK(stick.reading->buttons == 0x80000001u);
    CHECK_FALSE(first<JoystickEvent>("+0 joystick none").reading);
}

TEST_CASE("debug script: messages, commands, the window and the wave") {
    CHECK(first<KeyMessageEvent>("+0 message alt i").alt);
    CHECK(first<KeyMessageEvent>("+0 message alt i").vk == 'I');
    CHECK_FALSE(first<KeyMessageEvent>("+0 message ctrl minus").alt);
    CHECK(first<CommandEvent>("+0 command 65535").id == 65535);
    CHECK(first<SystemEvent>("+0 system minimize").code == 0xf020);
    CHECK(first<SystemEvent>("+0 system maximize").code == 0xf030);
    CHECK(first<SystemEvent>("+0 system restore").code == 0xf120);
    CHECK(first<SystemEvent>("+0 system menus").code == 0x60);
    CHECK(first<SystemEvent>("+0 system options").code == 0xc0);
    CHECK(first<CloseEvent>("+0 close ask").ask);
    CHECK_FALSE(first<CloseEvent>("+0 close now").ask);
    CHECK_FALSE(first<FocusEvent>("+0 focus away").here);
    CHECK(first<FocusEvent>("+0 focus here").here);
    first<StartEvent>("+0 start");
    CHECK(first<NoteEvent>("+0 note \"say \\\\ \\\"it\\\"\"").text == "say \\ \"it\"");
}

TEST_CASE("debug script: the acts on a window's controls") {
    CHECK(act("press 1").kind == ControlAct::Kind::kPress);
    CHECK(act("press 65535").id == 65535);
    CHECK(act("double 107").kind == ControlAct::Kind::kDouble);
    CHECK(act("row 101 65535").kind == ControlAct::Kind::kRow);
    CHECK(act("row 101 65535").number == 65535);
    CHECK(act("any 101 65535").kind == ControlAct::Kind::kAny);
    CHECK(act("any 101 65535").number == 65535);
    CHECK(act("slide 7 40").kind == ControlAct::Kind::kSlide);
    CHECK(act("slide 7 40").number == 40);
    CHECK(act("check 8 on").kind == ControlAct::Kind::kCheck);
    CHECK(act("check 8 on").number == 1);
    CHECK(act("check 8 off").number == 0);
    CHECK(act("text 9 \"Ab\"").kind == ControlAct::Kind::kText);
    CHECK(act("write 9 \"\xe2\x82\xac 5\"").kind == ControlAct::Kind::kWrite);
    CHECK(act("write 9 \"\xe2\x82\xac 5\"").text == "\xe2\x82\xac 5");
    CHECK(act("write 9 \"\"").text.empty());
}

TEST_CASE("debug script: the driver, the checks and the end") {
    CHECK(first<DriverEvent>("+0 driver keys 4294967295").name == "keys");
    CHECK(first<DriverEvent>("+0 driver keys 4294967295").seed == 4294967295u);
    CHECK(first<DriverEvent>("+0 driver off").name.empty());

    const auto check = first<CheckEvent>("+0 check score above -5");
    CHECK(check.value == ValueName::kScore);
    CHECK(check.compare == Compare::kAbove);
    CHECK(check.number == -5);
    CHECK(first<CheckEvent>("+0 check frames below 4294967295").number == 4294967295);
    CHECK(first<CheckEvent>("+0 check frames below 1").compare == Compare::kBelow);
    const std::vector<std::string> values = {"state", "wave", "frames", "seconds", "score", "credit",
                                             "ships", "icons", "playing", "navigation", "edition", "trial-day", "kind", "race", "laps", "flag", "place", "opponents"};
    for (std::size_t i = 0; i < values.size(); ++i)
        CHECK(static_cast<std::size_t>(first<CheckEvent>("+0 check " + values[i] + " is 1").value) == i);

    CHECK_FALSE(first<EndEvent>("+0 end").closed);
    CHECK(first<EndEvent>("+0 end closed").closed);
}

TEST_CASE("debug script: the answers and what they serve") {
    const Answer box = answer("box start-up always after 250 with retry");
    CHECK(box.asked == Asked::kBox);
    CHECK(box.name == "start-up");
    CHECK(box.standing);
    CHECK(box.takes == 250);
    CHECK(box.button == 4);
    CHECK(box.line == 2);
    const std::vector<std::string> buttons = {"ok", "cancel", "abort", "retry", "ignore", "yes", "no"};
    for (std::size_t i = 0; i < buttons.size(); ++i)
        CHECK(static_cast<std::size_t>(answer("box b with " + buttons[i]).button) == i + 1);

    const Answer dialog = answer("dialog 321 with row 324 2;check 5 on ; press 1");
    CHECK(dialog.asked == Asked::kDialog);
    CHECK(dialog.dialog == 321);
    CHECK(dialog.name.empty());
    CHECK_FALSE(dialog.standing);
    CHECK(dialog.takes == 0);
    REQUIRE(dialog.acts.size() == 3);
    CHECK(dialog.acts[0].number == 2);
    CHECK(dialog.acts[1].kind == ControlAct::Kind::kCheck);
    CHECK(dialog.acts[2].id == 1);

    const Answer pick = answer("pick manual with \"dir\\\\file; 1\"");
    CHECK(pick.asked == Asked::kPick);
    CHECK(pick.file == "dir\\file; 1");
    CHECK_FALSE(answer("pick manual with cancel").file);
    CHECK(answer("popup popup-menu with 104").command == 104);
    CHECK(answer("popup popup-menu with none").command == 0);

    const Script s = parsed("set tick 100\n+5 answer box a with ok\n+5 answer box a with no\n+1 end");
    REQUIRE(s.answers.size() == 2);
    CHECK(s.answers[0].from == 105);
    CHECK(s.answers[1].from == 110);
    CHECK(s.events.size() == 1);
}

// ---- the ticks

TEST_CASE("debug script: ticks count from the line above or from the clock's zero, across its wrap") {
    const Script s = parsed("set tick 0xfffffff0\n@0xfffffff8 start\n+4 start\n@4 start\n+0 start\n@0x7fffffef end");
    REQUIRE(s.events.size() == 5);
    CHECK(s.events[0].at == 0xfffffff8u);
    CHECK(s.events[1].at == 0xfffffffcu);
    CHECK(s.events[2].at == 4);
    CHECK(s.events[3].at == 4);
    CHECK(s.events[4].at == 0x7fffffefu);  // as far from the start as a script may go
    CHECK(keys_of(parsed("set tick 0xffffffff\n+0 tap a for 3\n+1 key down b")) == "65+@4294967295 66+@0 65-@2");
}

TEST_CASE("debug script: a script without an end line ends a minute after a hang would have ended it") {
    const Script s = parsed("+10 start\n+5 answer box a with ok");
    REQUIRE(s.events.size() == 2);
    CHECK(s.events[1].at == 120015);
    // Behind the last thing that the script lets happen: a key that goes up, an answer that takes its time.
    CHECK(parsed("set stuck 1000\n+0 tap a for 5000").events[2].at == 66000u);
    CHECK(parsed("set stuck 1000\n+0 start\n+0 answer box a after 700 with ok\n+0 answer box b after 50 with ok").events[1].at ==
          61750u);
    CHECK_FALSE(std::get<EndEvent>(s.events[1].what).closed);
    // The end stays inside the longest script.
    CHECK(parsed("+2147483600 start").events[1].at == 2147483647u);
}

TEST_CASE("debug script: a key still down at the end goes up there, before the end") {
    const Script s = parsed("+0 tap a+b for 60000\n+100 click left 1 2\n+10 end closed");
    CHECK(keys_of(s) == "65+@0 66+@0 66-@110 65-@110");
    REQUIRE(s.events.size() == 7);
    CHECK(std::holds_alternative<EndEvent>(s.events[6].what));
    CHECK(s.events[6].at == 110);
    CHECK(std::get<ButtonEvent>(s.events[5].what).press == Press::kUp);
    CHECK(s.events[5].at == 110);
}

// ---- the faults

TEST_CASE("debug script: the faults of the whole file") {
    CHECK(fault_of_text("") == "the script is empty");
    CHECK(fault_of_text(std::string(is::debug::kMaxScriptBytes + 1, '\n')) == "the script is longer than 33554432 bytes");
    const std::string magic = "line 1: the first line is not \"open-space script 1\"";
    CHECK(fault_of_text("\n") == magic);
    CHECK(fault_of_text("open-space script 2\n") == magic);
    CHECK(fault_of_text("open-space script 1 \n") == magic);
    CHECK(fault_of_text("\xef\xbb\xbfopen-space script 1\n") == magic);
    CHECK(fault_of_text(std::string("open-space script 1\0", 20)) == magic);
    CHECK(fault_of_text("open-space script 1\r") == magic);
}

TEST_CASE("debug script: the faults of a line's bytes and texts") {
    const std::string no_text = "line 3: a byte is no text";
    CHECK(fault("\n+0 start\x01") == no_text);
    CHECK(fault("\n" + std::string("+0 st\0art", 9)) == no_text);
    CHECK(fault("\n+0 start # caf\xc3\xa9") == no_text);
    CHECK(fault("\n+0 start\x7f") == no_text);
    CHECK(fault("\n+0 start\r\r\n") == no_text);
    CHECK(fault("\n+0 start\r") == no_text);
    CHECK(fault("\n+0 note \"a\tb\"") == no_text);
    CHECK(fault("\n+0 note \"" + std::string(1, '\0') + "\"") == no_text);
    CHECK(fault("\n+0 note \"caf\xc3\xa9\"") == no_text);  // the log is ASCII
    for (const char* const broken : {"\xc3", "\xc3(", "\x80", "\xc0\xaf", "\xe0\x80\xaf", "\xed\xa0\x80", "\xf0\x8f\xbf\xbf",
                                     "\xf4\x90\x80\x80", "\xf5\x80\x80\x80", "\xe2\x82", "\xff"})
        CHECK(fault("\n+0 navigate text 1 \"" + std::string(broken) + "\"") == no_text);
    for (const char* const whole : {"\xc2\x80", "\xdf\xbf", "\xe0\xa0\x80", "\xed\x9f\xbf", "\xef\xbf\xbf",
                                    "\xf0\x90\x80\x80", "\xf4\x8f\xbf\xbf"})
        CHECK(act("text 1 \"" + std::string(whole) + "\"").text == whole);

    CHECK(fault("+0 note \"abc") == "line 2: a text has no closing quote");
    CHECK(fault("+0 note \"abc\\") == "line 2: a text has no closing quote");
    CHECK(fault("+0 note \"abc\\\"") == "line 2: a text has no closing quote");
    CHECK(fault("+0 note \"a\\n\"") == "line 2: a text has an escape other than \\\" and \\\\");
    CHECK(first<NoteEvent>("+0 note \"" + std::string(260, 'x') + "\"").text.size() == 260);
    CHECK(fault("+0 note \"" + std::string(261, 'x') + "\"") == "line 2: a text is longer than 260 bytes");

    CHECK(parsed("#" + std::string(999, 'x')).events.size() == 1);
    CHECK(fault("#" + std::string(1000, 'x')) == "line 2: the line is longer than 1000 bytes");
    CHECK(fault("+0 start\n" + std::string(1 << 20, 'a') + "\n+0 end") == "line 3: the line is longer than 1000 bytes");
}

TEST_CASE("debug script: the faults of numbers") {
    CHECK(fault("+0 command 5x") == "line 2: the command is not a number: \"5x\"");
    CHECK(fault("+0 command 0x") == "line 2: the command is not a number: \"0x\"");
    CHECK(fault("+0 command -") == "line 2: the command is not a number: \"-\"");
    CHECK(fault("+0 command +5") == "line 2: the command is not a number: \"+5\"");
    CHECK(fault("+0 command 1.5") == "line 2: the command is not a number: \"1.5\"");
    CHECK(fault("+0 command 65536") == "line 2: the command is outside 0 ... 65535: 65536");
    CHECK(fault("+0 command -1") == "line 2: the command is outside 0 ... 65535: -1");
    CHECK(fault("+0 command -0") == "line 2: the command is outside 0 ... 65535: -0");
    CHECK(fault("+0 command 0x10000") == "line 2: the command is outside 0 ... 65535: 0x10000");
    // Past 32 bits, past 64 bits, and far past them.
    CHECK(fault("+0 driver keys 4294967296") == "line 2: the seed is outside 0 ... 4294967295: 4294967296");
    CHECK(fault("+0 driver keys 18446744073709551616") ==
          "line 2: the seed is outside 0 ... 4294967295: 18446744073709551616");
    CHECK(fault("+0 driver keys " + std::string(300, '9')) ==
          "line 2: the seed is outside 0 ... 4294967295: " + std::string(40, '9'));
    CHECK(fault("+0 check score is -4294967296") ==
          "line 2: the number is outside -4294967295 ... 4294967295: -4294967296");
    CHECK(fault("+0 check score is -9223372036854775808") ==
          "line 2: the number is outside -4294967295 ... 4294967295: -9223372036854775808");
    CHECK(fault("+0 pointer 32768 0") == "line 2: x is outside -32768 ... 32767: 32768");
    CHECK(fault("+0 pointer 0 -32769") == "line 2: y is outside -32768 ... 32767: -32769");
    CHECK(fault("+0 tap a for 0") == "line 2: the time is outside 1 ... 60000: 0");
    CHECK(fault("+0 tap a for 60001") == "line 2: the time is outside 1 ... 60000: 60001");
    CHECK(fault("+0 joystick 65536 0 0") == "line 2: x is outside 0 ... 65535: 65536");
    CHECK(fault("+0 navigate press 0") == "line 2: the control's number is outside 1 ... 65535: 0");
    CHECK(fault("+0 navigate row 1 65536") == "line 2: the row is outside 0 ... 65535: 65536");
    CHECK(fault("+0 navigate any 1 65536") == "line 2: the row is outside 0 ... 65535: 65536");
    CHECK(fault("+0 answer dialog 0 with press 1") == "line 2: the dialog's number is outside 1 ... 65535: 0");
    CHECK(fault("+0 answer popup p with 0") == "line 2: the command is outside 1 ... 65535: 0");
}

TEST_CASE("debug script: the faults of the settings") {
    CHECK(fault("set") == "line 2: the setting is missing");
    CHECK(fault("set speed 5") == "line 2: \"speed\" is no setting");
    CHECK(fault("set tick 5\n\nset tick 5") == "line 4: the setting tick is given twice");
    CHECK(fault("+0 start\nset tick 5") == "line 3: a setting stands after the first event");
    CHECK(fault("+0 answer box a with ok\nset tick 5") == "line 3: a setting stands after the first event");
    CHECK(fault("set tick") == "line 2: the tick is missing");
    CHECK(fault("set tick 5 6") == "line 2: \"6\" follows the end of the line");
    CHECK(fault("set tick \"5\"") == "line 2: the tick is missing");
    for (const char* const date : {"2001-1-3 12:30:00", "2001-01-03 12:30", "2001-01-03 24:00:00", "2001-01-03 12:60:00",
                                   "2001-01-03 12:30:60", "2001/01/03 12:30:00", "-001-01-03 12:30:00",
                                   "2001-01-03 12:30:0x"})
        CHECK(fault("set date " + std::string(date)) == "line 2: the date is not YYYY-MM-DD HH:MM:SS");
    for (const char* const day : {"2001-02-29", "2100-02-28", "1979-12-31", "2001-13-01", "2001-00-01", "2001-04-31",
                                  "2001-01-00", "2001-01-32"}) {
        const std::string year(day, 4);
        CHECK(fault("set date " + std::string(day) + " 00:00:00") ==
              (year == "2001" ? "line 2: there is no such day" : "line 2: the year is outside 1980 ... 2099: " + year));
    }
    CHECK(fault("set date 2001-01-03") == "line 2: the time of day is missing");
    CHECK(fault("set screen 639 480") == "line 2: the width is outside 640 ... 7680: 639");
    CHECK(fault("set screen 640 4321") == "line 2: the height is outside 480 ... 4320: 4321");
    CHECK(fault("set stuck 999") == "line 2: the time is outside 1000 ... 2147483647: 999");
    CHECK(fault("set limit 2147483648") == "line 2: the limit is outside 0 ... 2147483647: 2147483648");
    for (const char* const seed : {"12345", "00001", "0x1", "xyz", "-1", "1g"})
        CHECK(fault("set seed " + std::string(seed)) == "line 2: the seed is not one to four hex digits");
    for (const char* const drive : {"A", "B", "t", "T:", "5", "["})
        CHECK(fault("set tree " + std::string(drive) + " \"tree\"") == "line 2: the drive is not a letter from C to Z");
    CHECK(fault("set tree T tree") == "line 2: the directory is missing");
    CHECK(fault("set unanswered never") == "line 2: \"never\" is not one of least, stop");
    CHECK(fault("set invariants 1") == "line 2: \"1\" is not one of on, off");
    CHECK(fault("set invariants") == "line 2: the word \"on\" or \"off\" is missing");
}

TEST_CASE("debug script: the faults of the stamped lines") {
    const std::string neither = "line 2: the line starts with neither a tick nor \"set\"";
    CHECK(fault("start") == neither);
    CHECK(fault("5 start") == neither);
    CHECK(fault("\"+5\" start") == neither);
    CHECK(fault("; start") == neither);
    CHECK(fault("+ 5 start") == "line 2: the tick is missing");
    CHECK(fault("@x start") == "line 2: the tick is not a number: \"x\"");
    CHECK(fault("@4294967296 start") == "line 2: the tick is outside 0 ... 4294967295: 4294967296");
    CHECK(fault("+-1 start") == "line 2: the tick is outside 0 ... 4294967295: -1");
    CHECK(fault("@10 start\n@9 start") == "line 3: the tick lies before the line above");
    CHECK(fault("set tick 10\n@9 start") == "line 3: the tick lies before the line above");
    CHECK(fault("set tick 2000000000\n@5 start") == "line 3: the tick lies before the line above");
    CHECK(fault("+2147483647 start\n+1 start") == "line 3: the script is longer than 2147483647 ms");
    CHECK(fault("+2147483648 start") == "line 2: the script is longer than 2147483647 ms");
    CHECK(fault("+5 start\n@2147483648 start") == "line 3: the script is longer than 2147483647 ms");
    CHECK(fault("+2147483647 tap a") == "line 2: the script is longer than 2147483647 ms");

    CHECK(fault("+0") == "line 2: the verb is missing");
    CHECK(fault("+0 jump") == "line 2: \"jump\" is no verb");
    CHECK(fault("+0 Start") == "line 2: \"Start\" is no verb");
    CHECK(fault("+0 " + std::string(50, 'j')) == "line 2: \"" + std::string(40, 'j') + "\" is no verb");
    CHECK(fault("+0 start now") == "line 2: \"now\" follows the end of the line");
    CHECK(fault("+0 start \"\xc3\xa9\"") == "line 2: \"??\" follows the end of the line");
    CHECK(fault("+0 start;") == "line 2: \";\" follows the end of the line");

    CHECK(fault("+0 key a") == "line 2: \"a\" is not one of down, up");
    CHECK(fault("+0 key") == "line 2: the word \"down\" or \"up\" is missing");
    CHECK(fault("+0 key down") == "line 2: the key is missing");
    CHECK(fault("+0 key down a+b") == "line 2: \"a+b\" is no key");
    CHECK(fault("+0 key down f13") == "line 2: \"f13\" is no key");
    CHECK(fault("+0 tap a+") == "line 2: \"\" is no key");
    CHECK(fault("+0 tap +") == "line 2: \"\" is no key");
    CHECK(fault("+0 tap a+b+c+d+e") == "line 2: a chord has more than 4 keys");
    CHECK(fault("+0 tap a+b+vk41") == "line 2: a chord names a key twice");
    CHECK(fault("+0 tap a 50") == "line 2: \"50\" follows the end of the line");
    CHECK(fault("+0 button middle down 0 0") == "line 2: \"middle\" is not one of left, right");
    CHECK(fault("+0 button left") == "line 2: the word \"down\", \"up\" or \"double\" is missing");
    CHECK(fault("+0 button left press 0 0") == "line 2: \"press\" is not one of down, up, double");
    CHECK(fault("+0 click left 5") == "line 2: y is missing");
    CHECK(fault("+0 joystick off") == "line 2: x is not a number: \"off\"");
    CHECK(fault("+0 message shift a") == "line 2: \"shift\" is not one of alt, ctrl");
    CHECK(fault("+0 system close") == "line 2: \"close\" is not one of minimize, maximize, restore, menus, options");
    CHECK(fault("+0 close") == "line 2: the word \"ask\" or \"now\" is missing");
    CHECK(fault("+0 focus back") == "line 2: \"back\" is not one of away, here");
    CHECK(fault("+0 navigate") == "line 2: the act is missing");
    CHECK(fault("+0 navigate click 1") ==
          "line 2: \"click\" is not one of press, row, any, text, double, check, write, slide");
    CHECK(fault("+0 navigate check 1 yes") == "line 2: \"yes\" is not one of on, off");
    CHECK(fault("+0 navigate write 1 x") == "line 2: the text is missing");
    CHECK(fault("+0 navigate press 1; press 2") == "line 2: \";\" follows the end of the line");
    CHECK(fault("+0 driver mouse 1") == "line 2: \"mouse\" is no driver");
    CHECK(fault("+0 driver keys") == "line 2: the seed is missing");
    CHECK(fault("+0 check speed is 1") == "line 2: \"speed\" is no value");
    CHECK(fault("+0 check state = 1") == "line 2: \"=\" is not one of is, below, above");
    CHECK(fault("+0 note text") == "line 2: the text is missing");
    CHECK(fault("+0 end open") == "line 2: \"open\" follows the end of the line");
    CHECK(fault("+0 end\n# nothing\n\n+0 start") == "line 5: a line follows the end");
    CHECK(fault("+0 end\nset tick 5") == "line 3: a line follows the end");
}

TEST_CASE("debug script: the faults of the answers") {
    CHECK(fault("+0 answer") == "line 2: the word \"box\", \"dialog\", \"pick\" or \"popup\" is missing");
    CHECK(fault("+0 answer menu m with 1") == "line 2: \"menu\" is not one of box, dialog, pick, popup");
    const std::string name = "line 2: the name is not 1 to 40 of a-z, 0-9 and -";
    CHECK(fault("+0 answer box Box with ok") == name);
    CHECK(fault("+0 answer box a_b with ok") == name);
    CHECK(fault("+0 answer box " + std::string(41, 'a') + " with ok") == name);
    CHECK(answer("box " + std::string(40, 'a') + " with ok").name.size() == 40);
    CHECK(fault("+0 answer box") == "line 2: the name is missing");
    CHECK(fault("+0 answer box a ok") == "line 2: the word \"with\" is missing");
    CHECK(fault("+0 answer box a after 5 always with ok") == "line 2: the word \"with\" is missing");
    CHECK(fault("+0 answer box a with") == "line 2: the button is missing");
    CHECK(fault("+0 answer box a with maybe") == "line 2: \"maybe\" is no button");
    CHECK(fault("+0 answer dialog main with press 1") == "line 2: the dialog's number is not a number: \"main\"");
    CHECK(fault("+0 answer dialog 5 with press 1;") == "line 2: the act is missing");
    CHECK(fault("+0 answer dialog 5 with press 1 press 2") == "line 2: \"press\" follows the end of the line");
    CHECK(fault("+0 answer pick a with file") == "line 2: the text is missing");
    CHECK(answer("box a after 3600000 with ok").takes == 3600000);
    CHECK(fault("+0 answer box a after 3600001 with ok") == "line 2: the time is outside 0 ... 3600000: 3600001");
    CHECK(fault("+0 answer box a after with ok") == "line 2: the time is not a number: \"with\"");
}

TEST_CASE("debug script: more events than a script may have") {
    // Eight events a line: the last line that fits makes the million full.
    std::string lines;
    for (int i = 0; i < 125'000; ++i) lines += "+0 tap a+b+c+d\n";
    CHECK(parsed(lines).events.size() == 1'000'001);  // with the end that the script does not write
    CHECK(fault(lines + "+0 answer box a with ok") == "line 125002: the script has more than 1000000 events");
}

TEST_CASE("debug script: a file is read whole, and one that cannot be read says why") {
    const DebugTempFile file;
    const ScriptResult absent = load_script(file.path);
    CHECK_FALSE(absent.script);
    CHECK(absent.line == 0);
    CHECK(absent.reason == "the script does not open");
    CHECK(load_script(std::filesystem::temp_directory_path()).reason == "the script does not open");

    // Longer than a block of the reader, so that the blocks must join.
    std::string text = kFirst;
    while (text.size() < 200'000) text += "+1 tap a\n";
    std::ofstream(file.path, std::ios::binary) << text;
    const ScriptResult read = load_script(file.path);
    REQUIRE(read.script);
    CHECK(read.script->events.size() == parse_script(text).script->events.size());

    std::ofstream(file.path, std::ios::binary | std::ios::trunc).close();
    CHECK(load_script(file.path).reason == "the script is empty");
    std::filesystem::resize_file(file.path, is::debug::kMaxScriptBytes);
    CHECK(load_script(file.path).reason == "the line is longer than 1000 bytes");
    std::filesystem::resize_file(file.path, is::debug::kMaxScriptBytes + 1);
    const ScriptResult longer = load_script(file.path);
    CHECK(longer.line == 0);
    CHECK(longer.reason == "the script is longer than 33554432 bytes");
}
