// The words of a script that stand for a value, for the reader (script.cpp) and the writer
// (record.cpp) alike. Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "debug/event.h"
#include "debug/script.h"
#include "shell/command_table.h"

namespace is::debug {

template <typename T>
struct Term {
    std::string_view word;
    T value{};
};

inline constexpr std::array<Term<bool>, 2> kKeyWords = {{{"down", true}, {"up", false}}};
inline constexpr std::array<Term<Button>, 2> kMouseWords = {{{"left", Button::kLeft}, {"right", Button::kRight}}};
inline constexpr std::array<Term<Press>, 3> kPressWords = {
    {{"down", Press::kDown}, {"up", Press::kUp}, {"double", Press::kDouble}}};
// KeyMessageEvent::alt.
inline constexpr std::array<Term<bool>, 2> kMessageWords = {{{"alt", true}, {"ctrl", false}}};
inline constexpr std::array<Term<std::uint16_t>, 5> kSystemWords = {{{"minimize", shell::kScMinimize},
                                                                     {"maximize", shell::kScMaximize},
                                                                     {"restore", shell::kScRestore},
                                                                     {"menus", shell::kScMainMenus},
                                                                     {"options", shell::kScGameOptions}}};
// CloseEvent::ask and FocusEvent::here.
inline constexpr std::array<Term<bool>, 2> kCloseWords = {{{"ask", true}, {"now", false}}};
inline constexpr std::array<Term<bool>, 2> kFocusWords = {{{"away", false}, {"here", true}}};

inline constexpr std::array<Term<ControlAct::Kind>, 8> kActWords = {{{"press", ControlAct::Kind::kPress},
                                                                     {"row", ControlAct::Kind::kRow},
                                                                     {"any", ControlAct::Kind::kAny},
                                                                     {"text", ControlAct::Kind::kText},
                                                                     {"double", ControlAct::Kind::kDouble},
                                                                     {"check", ControlAct::Kind::kCheck},
                                                                     {"write", ControlAct::Kind::kWrite},
                                                                     {"slide", ControlAct::Kind::kSlide}}};
// ControlAct::number of a kCheck.
inline constexpr std::array<Term<int>, 2> kCheckWords = {{{"on", 1}, {"off", 0}}};

inline constexpr std::array<Term<ValueName>, 18> kValueWords = {{{"state", ValueName::kState},
                                                                 {"wave", ValueName::kWave},
                                                                 {"frames", ValueName::kFrames},
                                                                 {"seconds", ValueName::kSeconds},
                                                                 {"score", ValueName::kScore},
                                                                 {"credit", ValueName::kCredit},
                                                                 {"ships", ValueName::kShips},
                                                                 {"icons", ValueName::kIcons},
                                                                 {"playing", ValueName::kPlaying},
                                                                 {"navigation", ValueName::kNavigation},
                                                                 {"edition", ValueName::kEdition},
                                                                 {"trial-day", ValueName::kTrialDay},
                                                                 {"kind", ValueName::kKind},
                                                                 {"race", ValueName::kRace},
                                                                 {"laps", ValueName::kLaps},
                                                                 {"flag", ValueName::kFlag},
                                                                 {"place", ValueName::kPlace},
                                                                 {"opponents", ValueName::kOpponents}}};
inline constexpr std::array<Term<Compare>, 3> kCompareWords = {
    {{"is", Compare::kEqual}, {"below", Compare::kBelow}, {"above", Compare::kAbove}}};

inline constexpr std::array<Term<Asked>, 4> kAskedWords = {
    {{"box", Asked::kBox}, {"dialog", Asked::kDialog}, {"pick", Asked::kPick}, {"popup", Asked::kPopup}}};
// The buttons of a message box, as ID*.
inline constexpr std::array<Term<int>, 7> kBoxButtonWords = {
    {{"ok", 1}, {"cancel", 2}, {"abort", 3}, {"retry", 4}, {"ignore", 5}, {"yes", 6}, {"no", 7}}};

inline constexpr std::array<Term<Unanswered>, 2> kUnansweredWords = {
    {{"least", Unanswered::kLeast}, {"stop", Unanswered::kStop}}};
// A setting that is on or off (ScriptHeader::invariants).
inline constexpr std::array<Term<bool>, 2> kOnOffWords = {{{"on", true}, {"off", false}}};

// The value of a word, nothing for one the table does not have.
template <typename T, std::size_t N>
constexpr std::optional<T> value_of_word(const std::array<Term<T>, N>& terms, std::string_view word) {
    for (const Term<T>& term : terms)
        if (term.word == word) return term.value;
    return std::nullopt;
}

// The word of a value, empty for one the table does not have.
template <typename T, std::size_t N>
constexpr std::string_view word_of(const std::array<Term<T>, N>& terms, T value) {
    for (const Term<T>& term : terms)
        if (term.value == value) return term.word;
    return {};
}

}  // namespace is::debug
