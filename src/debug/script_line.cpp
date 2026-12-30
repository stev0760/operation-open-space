#include "debug/script_line.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <system_error>

namespace is::debug {

namespace {

constexpr std::size_t kShownBytes = 40;  // of the script's own text in a reason

bool is_blank(char c) { return c == ' ' || c == '\t'; }
bool is_printable(char c) { return c >= ' ' && c <= '~'; }
// The control characters of ASCII. A byte of 0x80 and above is none.
bool is_control(char c) {
    const auto b = static_cast<unsigned char>(c);
    return b < 0x20 || b == 0x7f;
}

// The bytes of the UTF-8 character that starts at `at`, 0 when none does: a stray or a missing
// continuation byte, a longer form than needed, a surrogate, a code above U+10FFFF.
std::size_t utf8_character(std::string_view s, std::size_t at) {
    const auto byte = [&](std::size_t i) { return i < s.size() ? static_cast<unsigned char>(s[i]) : 0u; };
    const unsigned lead = byte(at);
    if (lead < 0x80) return 1;
    std::size_t length = 0;
    unsigned lo = 0x80, hi = 0xbf;  // of the second byte
    if (lead >= 0xc2 && lead <= 0xdf) {
        length = 2;
    } else if (lead >= 0xe0 && lead <= 0xef) {
        length = 3;
        if (lead == 0xe0) lo = 0xa0;
        if (lead == 0xed) hi = 0x9f;
    } else if (lead >= 0xf0 && lead <= 0xf4) {
        length = 4;
        if (lead == 0xf0) lo = 0x90;
        if (lead == 0xf4) hi = 0x8f;
    }
    if (length == 0 || byte(at + 1) < lo || byte(at + 1) > hi) return 0;
    for (std::size_t i = 2; i < length; ++i)
        if (byte(at + i) < 0x80 || byte(at + i) > 0xbf) return 0;
    return length;
}

bool is_utf8(std::string_view s) {
    for (std::size_t at = 0; at < s.size();) {
        const std::size_t length = utf8_character(s, at);
        if (length == 0) return false;
        at += length;
    }
    return true;
}

[[noreturn]] void fault_no_text() { throw LineFault("a byte is no text"); }

// The quoted text that opens at `at`, which moves behind its closing quote.
std::string quoted_text(std::string_view line, std::size_t& at) {
    std::string text;
    for (++at; at < line.size(); ++at) {
        char c = line[at];
        if (c == '"') {
            ++at;
            if (!is_utf8(text)) fault_no_text();
            if (text.size() > kMaxTextBytes)
                throw LineFault("a text is longer than " + std::to_string(kMaxTextBytes) + " bytes");
            return text;
        }
        if (c == '\\') {
            if (++at == line.size()) break;
            c = line[at];
            if (c != '"' && c != '\\') throw LineFault("a text has an escape other than \\\" and \\\\");
        }
        if (is_control(c)) fault_no_text();
        text += c;
    }
    throw LineFault("a text has no closing quote");
}

}  // namespace

std::vector<Word> split_line(std::string_view line) {
    std::vector<Word> words;
    bool in_word = false;  // the character before belongs to the plain word words.back()
    for (std::size_t at = 0; at < line.size();) {
        const char c = line[at];
        if (c == '"') {
            words.push_back({Word::Kind::kText, quoted_text(line, at)});
            in_word = false;
            continue;
        }
        ++at;
        if (is_blank(c)) {
            in_word = false;
        } else if (c == '#') {
            for (const char rest : line.substr(at))
                if (!is_printable(rest) && !is_blank(rest)) fault_no_text();
            break;
        } else if (c == ';') {
            words.push_back({Word::Kind::kSemicolon, ";"});
            in_word = false;
        } else if (is_printable(c)) {
            if (!in_word) words.emplace_back();
            words.back().text += c;
            in_word = true;
        } else {
            fault_no_text();
        }
    }
    return words;
}

std::string shown(std::string_view text) {
    std::string s(text.substr(0, kShownBytes));
    std::replace_if(s.begin(), s.end(), [](char c) { return !is_printable(c); }, '?');
    return s;
}

std::string shown_quoted(std::string_view text) { return "\"" + shown(text) + "\""; }

void fault_missing(std::string_view what) { throw LineFault(std::string(what) + " is missing"); }

std::int64_t number_of(std::string_view word, std::string_view what, std::int64_t lo, std::int64_t hi) {
    std::string_view digits = word;
    const bool minus = !digits.empty() && digits.front() == '-';
    if (minus) digits.remove_prefix(1);
    const bool hex = digits.substr(0, 2) == "0x";
    if (hex) digits.remove_prefix(2);
    std::uint64_t magnitude = 0;
    const char* const first = digits.data();
    const char* const end = first + digits.size();
    const auto [stop, error] = std::from_chars(first, end, magnitude, hex ? 16 : 10);
    if (digits.empty() || stop != end || error == std::errc::invalid_argument)
        throw LineFault(std::string(what) + " is not a number: " + shown_quoted(word));
    // More digits than 64 bits hold is a number too, past every bound.
    const bool fits = error == std::errc() && (!minus || lo < 0) &&
                      magnitude <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    const std::int64_t value = fits ? static_cast<std::int64_t>(magnitude) * (minus ? -1 : 1) : 0;
    if (!fits || value < lo || value > hi)
        throw LineFault(std::string(what) + " is outside " + std::to_string(lo) + " ... " + std::to_string(hi) + ": " +
                        shown(word));
    return value;
}

const Word* LineReader::peek(Word::Kind kind) const {
    return !at_end() && words_[next_].kind == kind ? &words_[next_] : nullptr;
}

bool LineReader::take(std::string_view word) {
    const Word* const next = peek(Word::Kind::kPlain);
    if (next == nullptr || next->text != word) return false;
    ++next_;
    return true;
}

bool LineReader::take_semicolon() {
    if (peek(Word::Kind::kSemicolon) == nullptr) return false;
    ++next_;
    return true;
}

void LineReader::need(std::string_view word) {
    if (!take(word)) fault_missing("the word \"" + std::string(word) + "\"");
}

std::string LineReader::word_if_plain() {
    const Word* const next = peek(Word::Kind::kPlain);
    if (next == nullptr) return {};
    ++next_;
    return next->text;
}

std::string LineReader::word(std::string_view what) {
    std::string next = word_if_plain();  // a plain word is never empty
    if (next.empty()) fault_missing(what);
    return next;
}

std::string LineReader::text(std::string_view what) {
    const Word* const next = peek(Word::Kind::kText);
    if (next == nullptr) fault_missing(what);
    ++next_;
    return next->text;
}

void LineReader::finish() const {
    if (!at_end()) throw LineFault(shown_quoted(words_[next_].text) + " follows the end of the line");
}

}  // namespace is::debug
