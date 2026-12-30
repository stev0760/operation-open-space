// One line of a script: its words, and the reader that takes them in turn. A line comes as any bytes;
// what cannot be read is thrown as a LineFault, which parse_script (script.cpp) turns into the reason
// beside the line's number. Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "debug/words.h"

namespace is::debug {

// Why a line cannot be read.
struct LineFault : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct Word {
    enum class Kind : std::uint8_t {
        kPlain,      // a word of the grammar, a number, a name
        kText,       // a quoted text, without its quotes and escapes
        kSemicolon,  // between the acts of an answer
    };
    Kind kind = Kind::kPlain;
    std::string text;
};

// The words of a line without its line end; a comment gives none.
std::vector<Word> split_line(std::string_view line);

// What stood in the script, for a reason: cut at 40 bytes, and what is not printable as '?'.
std::string shown(std::string_view text);
// The same in double quotes.
std::string shown_quoted(std::string_view text);

// "`what` is missing".
[[noreturn]] void fault_missing(std::string_view what);
// The number of a word, decimal or 0x and hex digits, with a minus only where `lo` is below 0.
std::int64_t number_of(std::string_view word, std::string_view what, std::int64_t lo, std::int64_t hi);

// Takes the words of one line in turn. `what` names in a reason what should stand there.
class LineReader {
public:
    explicit LineReader(std::vector<Word> words) : words_(std::move(words)) {}

    bool at_end() const { return next_ == words_.size(); }
    // Takes the next word when it is the plain word `word`.
    bool take(std::string_view word);
    // Takes a semicolon when one is next.
    bool take_semicolon();
    // Takes the next word when it is a plain one; empty when it is not.
    std::string word_if_plain();
    // The next word, which must be the plain word `word`.
    void need(std::string_view word);
    // The next word, which must be a plain one.
    std::string word(std::string_view what);
    // The next word, which must be a quoted text.
    std::string text(std::string_view what);
    std::int64_t number(std::string_view what, std::int64_t lo, std::int64_t hi) {
        return number_of(word(what), what, lo, hi);
    }
    // The value of the next word in a table; the reason lists the table's words.
    template <typename T, std::size_t N>
    T one_of(const std::array<Term<T>, N>& terms, std::string_view what) {
        const std::string found = word(what);
        if (const std::optional<T> value = value_of_word(terms, found)) return *value;
        std::string known;
        for (const Term<T>& term : terms) known += (known.empty() ? "" : ", ") + std::string(term.word);
        throw LineFault(shown_quoted(found) + " is not one of " + known);
    }
    // The same for a table too long to list; the reason is that the word is no `kind`.
    template <typename T, std::size_t N>
    T kind_of(const std::array<Term<T>, N>& terms, std::string_view what, std::string_view kind) {
        const std::string found = word(what);
        if (const std::optional<T> value = value_of_word(terms, found)) return *value;
        throw LineFault(shown_quoted(found) + " is no " + std::string(kind));
    }
    // Nothing may follow.
    void finish() const;

private:
    // The next word when it is of this kind, else null; it is not taken.
    const Word* peek(Word::Kind kind) const;

    std::vector<Word> words_;
    std::size_t next_ = 0;
};

}  // namespace is::debug
