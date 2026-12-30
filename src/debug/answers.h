// The answers a script holds ready for boxes, dialogs, file pickers and popup menus (event.h Answer).
// Portable.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "debug/event.h"

namespace is::debug {

class AnswerBook {
public:
    AnswerBook() = default;
    explicit AnswerBook(std::vector<Answer> answers) : answers_(std::move(answers)), used_(answers_.size(), false) {}

    // The answer to a question the program asks at the tick `now`: the first one of that kind and
    // name whose tick is reached and which has answered nothing yet; else the last standing one whose
    // tick is reached; else null. A dialog is known by its number alone, the others by their name
    // alone. The pointer is good until the book goes.
    const Answer* take(Asked asked, std::string_view name, int dialog, std::uint32_t now);
    // The answers that are not standing and that nothing has asked for, for the run's last lines.
    std::vector<const Answer*> unused() const;

private:
    std::vector<Answer> answers_;
    std::vector<bool> used_;
};

// The button of a message box that no answer names, from its MB_* flags: the one that changes least
// (Cancel, No, Abort, else OK) as ID*.
int least_button(unsigned box_flags);
// Whether a box of these flags has the button `id` (ID*).
bool box_has_button(unsigned box_flags, int id);

}  // namespace is::debug
