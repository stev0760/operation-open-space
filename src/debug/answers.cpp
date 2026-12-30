#include "debug/answers.h"

#include "shell/frame_scheduler.h"

namespace is::debug {

namespace {

// The buttons of a message box, as ID*.
constexpr int kOk = 1, kCancel = 2, kAbort = 3, kRetry = 4, kIgnore = 5, kYes = 6, kNo = 7, kTryAgain = 10, kContinue = 11;

struct BoxButtons {
    std::vector<int> ids;
    int least = kOk;
};

// The buttons a box of these flags shows: its MB_* type is the low four bits.
BoxButtons buttons_of(unsigned box_flags) {
    switch (box_flags & 0xfu) {
    case 1: return {{kOk, kCancel}, kCancel};
    case 2: return {{kAbort, kRetry, kIgnore}, kAbort};
    case 3: return {{kYes, kNo, kCancel}, kCancel};
    case 4: return {{kYes, kNo}, kNo};
    case 5: return {{kRetry, kCancel}, kCancel};
    case 6: return {{kCancel, kTryAgain, kContinue}, kCancel};
    default: return {{kOk}, kOk};
    }
}

}  // namespace

const Answer* AnswerBook::take(Asked asked, std::string_view name, int dialog, std::uint32_t now) {
    const Answer* standing = nullptr;
    for (std::size_t i = 0; i < answers_.size(); ++i) {
        const Answer& a = answers_[i];
        const bool same_question = asked == Asked::kDialog ? a.dialog == dialog : a.name == name;
        if (a.asked != asked || !same_question || !shell::tick_reached(now, a.from)) continue;
        if (a.standing) {
            standing = &a;
        } else if (!used_[i]) {
            used_[i] = true;
            return &a;
        }
    }
    return standing;
}

std::vector<const Answer*> AnswerBook::unused() const {
    std::vector<const Answer*> rest;
    for (std::size_t i = 0; i < answers_.size(); ++i)
        if (!answers_[i].standing && !used_[i]) rest.push_back(&answers_[i]);
    return rest;
}

int least_button(unsigned box_flags) { return buttons_of(box_flags).least; }

bool box_has_button(unsigned box_flags, int id) {
    for (const int button : buttons_of(box_flags).ids)
        if (button == id) return true;
    return false;
}

}  // namespace is::debug
