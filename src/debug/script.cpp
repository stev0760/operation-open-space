#include "debug/script.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <ios>
#include <utility>

#include "base/arith16.h"
#include "debug/event_source.h"
#include "debug/keys.h"
#include "debug/script_line.h"
#include "debug/words.h"
#include "shell/edition.h"
#include "shell/seed_word.h"

namespace is::debug {

namespace {

constexpr std::int64_t kMost16 = 0xffff, kMost32 = 0xffffffff;
constexpr std::uint32_t kHeldMs = 60;       // a tap or a click without "for"
constexpr std::uint32_t kMostHeldMs = 60'000;
constexpr std::size_t kMostChordKeys = 4;
constexpr std::size_t kMostNameBytes = 40;  // of a box, a picker or a popup menu

// ---- parts that several lines share

bool all_digits(std::string_view s) {
    return std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// The three numbers of "YYYY-MM-DD" (`first` 4) or "HH:MM:SS" (`first` 2), with `mark` between them;
// nothing for a word of another form.
std::optional<std::array<int, 3>> three_numbers(std::string_view word, std::size_t first, char mark) {
    if (word.size() != first + 6 || word[first] != mark || word[first + 3] != mark) return std::nullopt;
    std::array<int, 3> numbers{};
    const std::array<std::string_view, 3> parts = {word.substr(0, first), word.substr(first + 1, 2),
                                                   word.substr(first + 4, 2)};
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (!all_digits(parts[i])) return std::nullopt;
        for (const char c : parts[i]) numbers[i] = numbers[i] * 10 + (c - '0');
    }
    return numbers;
}

int days_of_month(int year, int month) {
    constexpr std::array<int, 12> kDays = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return kDays[static_cast<std::size_t>(month - 1)] + (month == 2 && leap ? 1 : 0);
}

std::uint16_t read_key_name(std::string_view name) {
    const std::optional<std::uint16_t> vk = key_of(name);
    if (!vk) throw LineFault(shown_quoted(name) + " is no key");
    return *vk;
}

// NAME[+NAME...]
std::vector<std::uint16_t> read_chord(std::string_view chord) {
    std::vector<std::uint16_t> keys;
    for (std::size_t at = 0; at <= chord.size();) {
        const std::size_t end = std::min(chord.find('+', at), chord.size());
        const std::uint16_t vk = read_key_name(chord.substr(at, end - at));
        if (keys.size() == kMostChordKeys) throw LineFault("a chord has more than 4 keys");
        if (std::find(keys.begin(), keys.end(), vk) != keys.end()) throw LineFault("a chord names a key twice");
        keys.push_back(vk);
        at = end + 1;
    }
    return keys;
}

// [for MS]
std::uint32_t read_held(LineReader& line) {
    return line.take("for") ? static_cast<std::uint32_t>(line.number("the time", 1, kMostHeldMs)) : kHeldMs;
}

struct ScreenPoint {
    int x = 0, y = 0;
};
ScreenPoint read_point(LineReader& line) {
    ScreenPoint p;
    p.x = static_cast<int>(line.number("x", -0x8000, 0x7fff));
    p.y = static_cast<int>(line.number("y", -0x8000, 0x7fff));
    return p;
}

ControlAct read_act(LineReader& line) {
    ControlAct act;
    act.kind = line.one_of(kActWords, "the act");
    act.id = static_cast<int>(line.number("the control's number", 1, kMost16));
    switch (act.kind) {
    case ControlAct::Kind::kPress:
    case ControlAct::Kind::kDouble: break;
    case ControlAct::Kind::kRow:
    case ControlAct::Kind::kAny: act.number = static_cast<int>(line.number("the row", 0, kMost16)); break;
    case ControlAct::Kind::kSlide: act.number = static_cast<int>(line.number("the position", 0, kMost16)); break;
    case ControlAct::Kind::kCheck: act.number = line.one_of(kCheckWords, "the word \"on\" or \"off\""); break;
    case ControlAct::Kind::kText:
    case ControlAct::Kind::kWrite: act.text = line.text("the text"); break;
    }
    return act;
}

// The name of a box, a picker or a popup menu.
std::string read_question(LineReader& line) {
    std::string name = line.word("the name");
    const bool known_letters = std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
    });
    if (!known_letters || name.size() > kMostNameBytes)
        throw LineFault("the name is not 1 to 40 of a-z, 0-9 and -");
    return name;
}

// ---- the script

class ScriptParser {
public:
    ScriptResult parse(std::string_view text);

private:
    void read_lines(std::string_view text);
    void read_line(std::string_view line);
    void read_setting(LineReader& line);
    void read_stamped(LineReader& line);
    void close_script();

    // ---- the settings
    void set_tick(LineReader& line);
    void set_date(LineReader& line);
    void set_screen(LineReader& line);
    void set_limit(LineReader& line);
    void set_frames(LineReader& line);
    void set_stuck(LineReader& line);
    void set_seed(LineReader& line);
    void set_trial_day(LineReader& line);
    void set_tree(LineReader& line);
    void set_unanswered(LineReader& line);
    void set_invariants(LineReader& line);

    // ---- the verbs
    void read_key(LineReader& line);
    void read_tap(LineReader& line);
    void read_pointer(LineReader& line);
    void read_button(LineReader& line);
    void read_click(LineReader& line);
    void read_joystick(LineReader& line);
    void read_message(LineReader& line);
    void read_command(LineReader& line);
    void read_system(LineReader& line);
    void read_close(LineReader& line);
    void read_focus(LineReader& line);
    void read_navigate(LineReader& line);
    void read_start(LineReader& line);
    void read_driver(LineReader& line);
    void read_check(LineReader& line);
    void read_note(LineReader& line);
    void read_answer(LineReader& line);
    void read_end(LineReader& line);

    // A setting or a verb, and what reads the rest of its line.
    struct Part {
        std::string_view name;
        void (ScriptParser::*read)(LineReader& line) = nullptr;
    };
    // The part of a name in one of the two tables, null for a name it does not have.
    template <std::size_t N>
    static const Part* find(const std::array<Part, N>& parts, std::string_view name) {
        const auto part = std::find_if(parts.begin(), parts.end(), [&](const Part& p) { return p.name == name; });
        return part == parts.end() ? nullptr : &*part;
    }

    // The line's tick, in milliseconds after the start tick.
    std::uint32_t read_stamp(std::string_view stamp) const;
    // An event `after` milliseconds after the line's tick.
    void add(What what, std::uint32_t after = 0);
    void count_events(std::size_t n);

    Script script_;
    int line_ = 0;
    std::uint32_t since_start_ = 0;  // of the last stamped line, in ms after the start tick
    bool stamped_ = false;           // a stamped line was read
    bool ended_ = false;             // the end line was read
    std::size_t count_ = 0;          // of kMaxEvents
    std::vector<std::string> given_;  // the settings that were read
};

ScriptResult ScriptParser::parse(std::string_view text) {
    ScriptResult r;
    if (text.size() > kMaxScriptBytes) {
        r.reason = "the script is longer than " + std::to_string(kMaxScriptBytes) + " bytes";
        return r;
    }
    if (text.empty()) {
        r.reason = "the script is empty";
        return r;
    }
    try {
        read_lines(text);
        close_script();
        r.script = std::move(script_);
    } catch (const LineFault& fault) {
        r.line = line_;
        r.reason = fault.what();
    }
    return r;
}

void ScriptParser::read_lines(std::string_view text) {
    while (!text.empty()) {
        ++line_;
        const std::size_t feed = text.find('\n');
        std::string_view line = text.substr(0, feed);
        text.remove_prefix(feed == std::string_view::npos ? text.size() : feed + 1);
        if (feed != std::string_view::npos && !line.empty() && line.back() == '\r') line.remove_suffix(1);
        read_line(line);
    }
}

void ScriptParser::read_line(std::string_view text) {
    if (text.size() > kMaxLineBytes)
        throw LineFault("the line is longer than " + std::to_string(kMaxLineBytes) + " bytes");
    if (line_ == 1) {
        if (text != kScriptMagic) throw LineFault("the first line is not \"" + std::string(kScriptMagic) + "\"");
        return;
    }
    LineReader line(split_line(text));
    if (line.at_end()) return;
    if (ended_) throw LineFault("a line follows the end");
    if (line.take("set")) read_setting(line);
    else read_stamped(line);
    line.finish();
}

void ScriptParser::read_setting(LineReader& line) {
    static constexpr std::array<Part, 11> kSettings = {{{"tick", &ScriptParser::set_tick},
                                                        {"date", &ScriptParser::set_date},
                                                        {"screen", &ScriptParser::set_screen},
                                                        {"limit", &ScriptParser::set_limit},
                                                        {"frames", &ScriptParser::set_frames},
                                                        {"stuck", &ScriptParser::set_stuck},
                                                        {"seed", &ScriptParser::set_seed},
                                                        {"trial-day", &ScriptParser::set_trial_day},
                                                        {"tree", &ScriptParser::set_tree},
                                                        {"unanswered", &ScriptParser::set_unanswered},
                                                        {"invariants", &ScriptParser::set_invariants}}};
    const std::string name = line.word("the setting");
    const Part* const setting = find(kSettings, name);
    if (setting == nullptr) throw LineFault(shown_quoted(name) + " is no setting");
    if (stamped_) throw LineFault("a setting stands after the first event");
    if (std::find(given_.begin(), given_.end(), name) != given_.end())
        throw LineFault("the setting " + name + " is given twice");
    given_.push_back(name);
    (this->*setting->read)(line);
}

void ScriptParser::read_stamped(LineReader& line) {
    static constexpr std::array<Part, 18> kVerbs = {{{"key", &ScriptParser::read_key},
                                                     {"tap", &ScriptParser::read_tap},
                                                     {"pointer", &ScriptParser::read_pointer},
                                                     {"button", &ScriptParser::read_button},
                                                     {"click", &ScriptParser::read_click},
                                                     {"joystick", &ScriptParser::read_joystick},
                                                     {"message", &ScriptParser::read_message},
                                                     {"command", &ScriptParser::read_command},
                                                     {"system", &ScriptParser::read_system},
                                                     {"close", &ScriptParser::read_close},
                                                     {"focus", &ScriptParser::read_focus},
                                                     {"navigate", &ScriptParser::read_navigate},
                                                     {"start", &ScriptParser::read_start},
                                                     {"driver", &ScriptParser::read_driver},
                                                     {"check", &ScriptParser::read_check},
                                                     {"note", &ScriptParser::read_note},
                                                     {"answer", &ScriptParser::read_answer},
                                                     {"end", &ScriptParser::read_end}}};
    const std::string stamp = line.word_if_plain();
    if (stamp.empty() || (stamp.front() != '@' && stamp.front() != '+'))
        throw LineFault("the line starts with neither a tick nor \"set\"");
    since_start_ = read_stamp(stamp);
    stamped_ = true;
    const std::string name = line.word("the verb");
    const Part* const verb = find(kVerbs, name);
    if (verb == nullptr) throw LineFault(shown_quoted(name) + " is no verb");
    (this->*verb->read)(line);
}

std::uint32_t ScriptParser::read_stamp(std::string_view stamp) const {
    const std::string_view digits = stamp.substr(1);
    if (digits.empty()) fault_missing("the tick");
    const auto number = static_cast<std::uint32_t>(number_of(digits, "the tick", 0, kMost32));
    std::uint32_t after = number;  // milliseconds after the line above
    if (stamp.front() == '@') {
        // The clock is compared as the program compares it: signed, across the wrap of its 32 bits.
        after = number - (script_.header.start_tick + since_start_);
        if (to_i32(after) < 0) throw LineFault("the tick lies before the line above");
    }
    if (after > kMaxScriptMs - since_start_)
        throw LineFault("the script is longer than " + std::to_string(kMaxScriptMs) + " ms");
    return since_start_ + after;
}

void ScriptParser::count_events(std::size_t n) {
    count_ += n;
    if (count_ > kMaxEvents) throw LineFault("the script has more than " + std::to_string(kMaxEvents) + " events");
}

void ScriptParser::add(What what, std::uint32_t after) {
    count_events(1);
    if (after > kMaxScriptMs - since_start_)
        throw LineFault("the script is longer than " + std::to_string(kMaxScriptMs) + " ms");
    Event e;
    e.at = script_.header.start_tick + since_start_ + after;
    e.what = std::move(what);
    e.line = line_;
    script_.events.push_back(std::move(e));
}

// Puts an end where the script has none, and every event in its place by its tick. What a tap or a
// click lets go after the end goes up at the end.
void ScriptParser::close_script() {
    const std::uint32_t start = script_.header.start_tick;
    if (!ended_) {
        // After the last event and the time that the answers take; each step stays inside the bound.
        std::uint32_t length = since_start_;
        for (const Event& e : script_.events) length = std::max(length, e.at - start);
        const auto extend = [&](std::uint32_t ms) { length += std::min(ms, kMaxScriptMs - length); };
        for (const Answer& a : script_.answers) extend(a.takes);
        extend(script_.header.stuck_ms);
        extend(kTailMs);
        Event end;
        end.at = start + length;
        end.what = EndEvent{};
        script_.events.push_back(std::move(end));
    }
    const std::uint32_t length = script_.events.back().at - start;
    for (Event& e : script_.events) e.at = start + std::min(e.at - start, length);
    std::stable_sort(script_.events.begin(), script_.events.end(),
                     [start](const Event& a, const Event& b) { return a.at - start < b.at - start; });
}

// ---- the settings

void ScriptParser::set_tick(LineReader& line) {
    script_.header.start_tick = static_cast<std::uint32_t>(line.number("the tick", 0, kMost32));
}

void ScriptParser::set_date(LineReader& line) {
    const auto day = three_numbers(line.word("the date"), 4, '-');
    const auto time = three_numbers(line.word("the time of day"), 2, ':');
    if (!day || !time || (*time)[0] > 23 || (*time)[1] > 59 || (*time)[2] > 59)
        throw LineFault("the date is not YYYY-MM-DD HH:MM:SS");
    WallTime& t = script_.header.date;
    t.year = (*day)[0];
    t.month = (*day)[1];
    t.day = (*day)[2];
    t.hour = (*time)[0];
    t.minute = (*time)[1];
    t.second = (*time)[2];
    if (t.year < 1980 || t.year > 2099)
        throw LineFault("the year is outside 1980 ... 2099: " + std::to_string(t.year));
    if (t.month < 1 || t.month > 12 || t.day < 1 || t.day > days_of_month(t.year, t.month))
        throw LineFault("there is no such day");
}

void ScriptParser::set_screen(LineReader& line) {
    script_.header.screen_w = static_cast<int>(line.number("the width", 640, 7680));
    script_.header.screen_h = static_cast<int>(line.number("the height", 480, 4320));
}

void ScriptParser::set_limit(LineReader& line) {
    script_.header.limit_ms = static_cast<std::uint32_t>(line.number("the limit", 0, kMaxScriptMs));
}

void ScriptParser::set_frames(LineReader& line) {
    script_.header.limit_frames = static_cast<std::uint64_t>(line.number("the number of frames", 0, kMost32));
}

void ScriptParser::set_stuck(LineReader& line) {
    script_.header.stuck_ms = static_cast<std::uint32_t>(line.number("the time", 1000, kMaxScriptMs));
}

void ScriptParser::set_seed(LineReader& line) {
    const std::optional<std::uint16_t> seed = shell::seed_word(line.word("the seed"));
    if (!seed) throw LineFault("the seed is not one to four hex digits");
    script_.header.seed = seed;
}

void ScriptParser::set_trial_day(LineReader& line) {
    script_.header.trial_day = static_cast<int>(line.number("the day", shell::kLeastTrialDay, shell::kMostTrialDay));
}

void ScriptParser::set_tree(LineReader& line) {
    const std::string letter = line.word("the drive");
    if (letter.size() != 1 || letter.front() < 'C' || letter.front() > 'Z')
        throw LineFault("the drive is not a letter from C to Z");
    DriveTree tree;
    tree.letter = letter.front();
    tree.directory = line.text("the directory");
    script_.header.tree = std::move(tree);
}

void ScriptParser::set_unanswered(LineReader& line) {
    script_.header.unanswered = line.one_of(kUnansweredWords, "the word \"least\" or \"stop\"");
}

void ScriptParser::set_invariants(LineReader& line) {
    script_.header.invariants = line.one_of(kOnOffWords, "the word \"on\" or \"off\"");
}

// ---- the verbs

void ScriptParser::read_key(LineReader& line) {
    KeyEvent key;
    key.down = line.one_of(kKeyWords, "the word \"down\" or \"up\"");
    key.vk = read_key_name(line.word("the key"));
    add(key);
}

void ScriptParser::read_tap(LineReader& line) {
    const std::vector<std::uint16_t> keys = read_chord(line.word("the key"));
    const std::uint32_t held = read_held(line);
    for (const std::uint16_t vk : keys) add(KeyEvent{vk, true});
    for (auto vk = keys.rbegin(); vk != keys.rend(); ++vk) add(KeyEvent{*vk, false}, held);
}

void ScriptParser::read_pointer(LineReader& line) {
    const ScreenPoint p = read_point(line);
    add(PointerEvent{p.x, p.y});
}

void ScriptParser::read_button(LineReader& line) {
    ButtonEvent b;
    b.button = line.one_of(kMouseWords, "the button");
    b.press = line.one_of(kPressWords, "the word \"down\", \"up\" or \"double\"");
    const ScreenPoint p = read_point(line);
    b.x = p.x;
    b.y = p.y;
    add(b);
}

void ScriptParser::read_click(LineReader& line) {
    ButtonEvent b;
    b.button = line.one_of(kMouseWords, "the button");
    const ScreenPoint p = read_point(line);
    b.x = p.x;
    b.y = p.y;
    const std::uint32_t held = read_held(line);
    add(b);
    b.press = Press::kUp;
    add(b, held);
}

void ScriptParser::read_joystick(LineReader& line) {
    JoystickEvent stick;
    if (!line.take("none")) {
        JoystickReading reading;
        reading.x = static_cast<std::uint32_t>(line.number("x", 0, kMost16));
        reading.y = static_cast<std::uint32_t>(line.number("y", 0, kMost16));
        reading.buttons = static_cast<std::uint32_t>(line.number("the number of the buttons", 0, kMost32));
        stick.reading = reading;
    }
    add(stick);
}

void ScriptParser::read_message(LineReader& line) {
    KeyMessageEvent message;
    message.alt = line.one_of(kMessageWords, "the word \"alt\" or \"ctrl\"");
    message.vk = read_key_name(line.word("the key"));
    add(message);
}

void ScriptParser::read_command(LineReader& line) {
    add(CommandEvent{static_cast<std::uint16_t>(line.number("the command", 0, kMost16))});
}

void ScriptParser::read_system(LineReader& line) {
    add(SystemEvent{line.one_of(kSystemWords, "the command")});
}

void ScriptParser::read_close(LineReader& line) {
    add(CloseEvent{line.one_of(kCloseWords, "the word \"ask\" or \"now\"")});
}

void ScriptParser::read_focus(LineReader& line) {
    add(FocusEvent{line.one_of(kFocusWords, "the word \"away\" or \"here\"")});
}

void ScriptParser::read_navigate(LineReader& line) { add(NavigationEvent{read_act(line)}); }

// The line has no more words.
void ScriptParser::read_start(LineReader&) { add(StartEvent{}); }

void ScriptParser::read_driver(LineReader& line) {
    DriverEvent driver;
    if (!line.take("off")) {
        driver.name = line.word("the driver");
        if (!is_driver(driver.name)) throw LineFault(shown_quoted(driver.name) + " is no driver");
        driver.seed = static_cast<std::uint32_t>(line.number("the seed", 0, kMost32));
    }
    add(std::move(driver));
}

void ScriptParser::read_check(LineReader& line) {
    CheckEvent check;
    check.value = line.kind_of(kValueWords, "the value", "value");
    check.compare = line.one_of(kCompareWords, "the word \"is\", \"below\" or \"above\"");
    check.number = line.number("the number", -kMost32, kMost32);
    add(check);
}

void ScriptParser::read_note(LineReader& line) {
    NoteEvent note;
    note.text = line.text("the text");
    // The log's lines are ASCII.
    if (std::any_of(note.text.begin(), note.text.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; }))
        throw LineFault("a byte is no text");
    add(std::move(note));
}

void ScriptParser::read_answer(LineReader& line) {
    Answer answer;
    answer.from = script_.header.start_tick + since_start_;
    answer.line = line_;
    answer.asked = line.one_of(kAskedWords, "the word \"box\", \"dialog\", \"pick\" or \"popup\"");
    if (answer.asked == Asked::kDialog)
        answer.dialog = static_cast<int>(line.number("the dialog's number", 1, kMost16));
    else
        answer.name = read_question(line);
    answer.standing = line.take("always");
    if (line.take("after")) answer.takes = static_cast<std::uint32_t>(line.number("the time", 0, kMostAnswerMs));
    line.need("with");
    switch (answer.asked) {
    case Asked::kBox: answer.button = line.kind_of(kBoxButtonWords, "the button", "button"); break;
    case Asked::kDialog:
        do {
            answer.acts.push_back(read_act(line));
        } while (line.take_semicolon());
        break;
    case Asked::kPick:
        if (!line.take("cancel")) answer.file = line.text("the text");
        break;
    case Asked::kPopup:
        if (!line.take("none")) answer.command = static_cast<std::uint16_t>(line.number("the command", 1, kMost16));
        break;
    }
    count_events(1 + answer.acts.size());
    script_.answers.push_back(std::move(answer));
}

void ScriptParser::read_end(LineReader& line) {
    add(EndEvent{line.take("closed")});
    ended_ = true;
}

}  // namespace

ScriptResult parse_script(std::string_view text) { return ScriptParser().parse(text); }

ScriptResult load_script(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::string text;
    std::string block(std::size_t{64} * 1024, '\0');
    while (file && text.size() <= kMaxScriptBytes) {
        file.read(block.data(), static_cast<std::streamsize>(block.size()));
        text.append(block, 0, static_cast<std::size_t>(file.gcount()));
    }
    // The end of the file sets eof; a file that did not open, and a directory, do not.
    if (text.size() <= kMaxScriptBytes && !file.eof()) {
        ScriptResult r;
        r.reason = "the script does not open";
        return r;
    }
    return parse_script(text);
}

}  // namespace is::debug
