#include "debug/record.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string_view>
#include <utility>
#include <variant>

#include "debug/keys.h"
#include "debug/words.h"

namespace is::debug {

namespace {

// What follows a line's tick, one function per kind of event. A value that no word of the grammar
// stands for is written as its number, which the reader refuses with the line: such a record does not
// replay as another run.

template <typename T, std::size_t N>
std::string word_or_number(const std::array<Term<T>, N>& terms, T value) {
    const std::string_view word = word_of(terms, value);
    return word.empty() ? std::to_string(static_cast<int>(value)) : std::string(word);
}

// A text in quotes. A control character, which no script holds, becomes '?'.
std::string in_quotes(std::string_view text) {
    std::string s = "\"";
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') s += '\\';
        s += byte < 0x20 || byte == 0x7f ? '?' : c;
    }
    return s + "\"";
}

std::string numbers(std::int64_t a, std::int64_t b) { return std::to_string(a) + " " + std::to_string(b); }

std::string words_of(const ControlAct& act) {
    std::string head = word_or_number(kActWords, act.kind) + " " + std::to_string(act.id);
    switch (act.kind) {
    case ControlAct::Kind::kPress:
    case ControlAct::Kind::kDouble: return head;
    case ControlAct::Kind::kRow:
    case ControlAct::Kind::kAny:
    case ControlAct::Kind::kSlide: return head + " " + std::to_string(act.number);
    case ControlAct::Kind::kCheck: return head + " " + word_or_number(kCheckWords, act.number);
    case ControlAct::Kind::kText:
    case ControlAct::Kind::kWrite: return head + " " + in_quotes(act.text);
    }
    return head;
}

std::string words_of(const KeyEvent& e) { return "key " + word_or_number(kKeyWords, e.down) + " " + key_name(e.vk); }
std::string words_of(const PointerEvent& e) { return "pointer " + numbers(e.x, e.y); }
std::string words_of(const ButtonEvent& e) {
    return "button " + word_or_number(kMouseWords, e.button) + " " + word_or_number(kPressWords, e.press) + " " +
           numbers(e.x, e.y);
}
std::string words_of(const JoystickEvent& e) {
    if (!e.reading) return "joystick none";
    return "joystick " + numbers(e.reading->x, e.reading->y) + " " + std::to_string(e.reading->buttons);
}
std::string words_of(const KeyMessageEvent& e) {
    return "message " + word_or_number(kMessageWords, e.alt) + " " + key_name(e.vk);
}
std::string words_of(const CommandEvent& e) { return "command " + std::to_string(e.id); }
std::string words_of(const SystemEvent& e) { return "system " + word_or_number(kSystemWords, e.code); }
std::string words_of(const CloseEvent& e) { return "close " + word_or_number(kCloseWords, e.ask); }
std::string words_of(const FocusEvent& e) { return "focus " + word_or_number(kFocusWords, e.here); }
std::string words_of(const NavigationEvent& e) { return "navigate " + words_of(e.act); }
std::string words_of(const StartEvent&) { return "start"; }
std::string words_of(const CheckEvent& e) {
    return "check " + word_or_number(kValueWords, e.value) + " " + word_or_number(kCompareWords, e.compare) + " " +
           std::to_string(e.number);
}
std::string words_of(const NoteEvent& e) { return "note " + in_quotes(e.text); }
std::string words_of(const EndEvent& e) { return e.closed ? "end closed" : "end"; }

std::string stamp(std::uint32_t at) { return "@" + std::to_string(at) + " "; }

// The number with zeros before it, at least `width` digits.
std::string padded(int number, std::size_t width) {
    const std::string digits = std::to_string(number);
    return std::string(width - std::min(width, digits.size()), '0') + digits;
}

std::string setting(std::string_view name, const std::string& values) {
    return "set " + std::string(name) + " " + values + "\n";
}

}  // namespace

std::string words_of(const DriverEvent& e) {
    return e.name.empty() ? "driver off" : "driver " + e.name + " " + std::to_string(e.seed);
}

std::string to_line(const Event& e, std::uint32_t at) {
    return stamp(at) + std::visit([](const auto& what) { return words_of(what); }, e.what);
}

std::string to_line(const Answer& a, std::uint32_t at) {
    std::string line = stamp(at) + "answer " + word_or_number(kAskedWords, a.asked) + " " +
                       (a.asked == Asked::kDialog ? std::to_string(a.dialog) : a.name);
    if (a.standing) line += " always";
    if (a.takes != 0) line += " after " + std::to_string(a.takes);
    line += " with ";
    switch (a.asked) {
    case Asked::kBox: line += word_or_number(kBoxButtonWords, a.button); break;
    case Asked::kDialog:
        for (std::size_t i = 0; i < a.acts.size(); ++i) line += (i == 0 ? "" : "; ") + words_of(a.acts[i]);
        break;
    case Asked::kPick: line += a.file ? in_quotes(*a.file) : "cancel"; break;
    case Asked::kPopup: line += a.command != 0 ? std::to_string(a.command) : "none"; break;
    }
    return line;
}

std::string to_text(const ScriptHeader& header) {
    const WallTime& t = header.date;
    std::string text = std::string(kScriptMagic) + "\n";
    text += setting("tick", std::to_string(header.start_tick));
    text += setting("date", padded(t.year, 4) + "-" + padded(t.month, 2) + "-" + padded(t.day, 2) + " " +
                                padded(t.hour, 2) + ":" + padded(t.minute, 2) + ":" + padded(t.second, 2));
    text += setting("screen", numbers(header.screen_w, header.screen_h));
    if (header.limit_ms) text += setting("limit", std::to_string(*header.limit_ms));
    if (header.limit_frames) text += setting("frames", std::to_string(*header.limit_frames));
    text += setting("stuck", std::to_string(header.stuck_ms));
    if (header.seed) text += setting("seed", hex_digits(*header.seed));
    if (header.trial_day) text += setting("trial-day", std::to_string(*header.trial_day));
    if (header.tree) text += setting("tree", std::string(1, header.tree->letter) + " " + in_quotes(header.tree->directory));
    text += setting("unanswered", word_or_number(kUnansweredWords, header.unanswered));
    text += setting("invariants", word_or_number(kOnOffWords, header.invariants));
    return text;
}

bool RecordWriter::open(const std::filesystem::path& path, const ScriptHeader& header) {
    failed_ = false;
    ended_ = false;
    file_ = platform::create_file(path);
    write(to_text(header));
    return is_open() && !failed_;
}

void RecordWriter::event(const Event& e, std::uint32_t now) {
    const auto* const driver = std::get_if<DriverEvent>(&e.what);
    write((driver != nullptr ? to_line({now, NoteEvent{words_of(*driver)}, 0}, now) : to_line(e, now)) + "\n");
    ended_ = ended_ || std::holds_alternative<EndEvent>(e.what);
}

void RecordWriter::answer(const Answer& a, std::uint32_t now) {
    Answer once = a;
    once.standing = false;
    write(to_line(once, now) + "\n");
}

void RecordWriter::write(const std::string& text) {
    if (!file_ || failed_ || ended_) return;
    const bool written = std::fwrite(text.data(), 1, text.size(), file_.get()) == text.size();
    failed_ = std::fflush(file_.get()) != 0 || !written;
}

}  // namespace is::debug
