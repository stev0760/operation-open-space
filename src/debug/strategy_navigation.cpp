#include "debug/strategy_navigation.h"

#include "nav/boxes.h"
#include "nav/files.h"
#include "nav/nav_rules.h"
#include "nav/tree.h"

namespace is::debug {

namespace {

constexpr std::uint32_t kRowToButtonMs = 300, kLookMs = 300;
// A visit in which Enter refuses so often takes a race where the list has one: a tree may show many
// directories without a program.
constexpr int kMostRefused = 40;
constexpr std::size_t kNewWeight = 3;  // a directory that no wave was in yet is drawn so much sooner
constexpr std::uint32_t kLevelOneIn = 30, kUnfoldOneIn = 5;
constexpr std::uint32_t kOtherOneIn = 5;      // the choices that are not for what is sought
constexpr std::uint32_t kRowToOptionsMs = 150, kAsSetOneIn = 4;

void press_row(ControlAct::Kind kind, std::size_t row, DriverHand& hand, std::uint32_t after, int list = nav::kDirListId) {
    ControlAct act;
    act.kind = kind;
    act.id = list;
    act.number = static_cast<int>(row);
    hand.act(NavigationEvent{act}, after);
}

}  // namespace

void NavigationPlayer::begin() { *this = NavigationPlayer(sought_); }

std::optional<NavigationPlayer::Choice> NavigationPlayer::choose(const std::vector<NavigationRow>& rows,
                                                                 DriverRandom& random) const {
    std::vector<std::size_t> open, folded, levels, sought;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const NavigationRow& row = rows[i];
        if (row.more) folded.push_back(i);
        if (i < left_out_.size() && left_out_[i]) continue;
        if (row.kind != nav::RowKind::kDirectory) {
            if (row.state == nav::kStateLocked) continue;
            levels.push_back(i);
            if (sought_ == row.kind) sought.push_back(i);
        } else if (row.state <= nav::kStateVisited) {
            open.insert(open.end(), row.state == nav::kStateNew ? kNewWeight : 1, i);
        }
    }
    const auto one_of = [&](const std::vector<std::size_t>& from) {
        return from[random.below(static_cast<std::uint32_t>(from.size()))];
    };
    if (!sought.empty() && !random.one_in(kOtherOneIn)) return Choice{one_of(sought), false};
    // The built-in levels are open in every visit, where a directory is done after a while, and Demon's Gate ends the
    // game: the driver leaves it by the exit box. So they are a rare choice, drawn once in a visit.
    const bool level = refused_ == 0 ? random.one_in(kLevelOneIn) : refused_ >= kMostRefused;
    if (!levels.empty() && level) return Choice{one_of(levels), false};
    if (!folded.empty() && (open.empty() || random.one_in(kUnfoldOneIn))) return Choice{one_of(folded), true};
    if (!open.empty()) return Choice{one_of(open), false};
    if (!levels.empty()) return Choice{one_of(levels), false};
    return std::nullopt;
}

void NavigationPlayer::draw_options(nav::RowKind kind, DriverHand& hand, DriverRandom& random) {
    const nav::BoxKind box = kind == nav::RowKind::kRace   ? nav::BoxKind::kRace
                             : kind == nav::RowKind::kDuel ? nav::BoxKind::kDuel
                                                           : nav::BoxKind::kNone;
    if (box == nav::BoxKind::kNone || random.one_in(kAsSetOneIn)) return;
    for (const nav::Combo& combo : nav::combos()) {
        if (combo.box != box) continue;
        press_row(ControlAct::Kind::kRow, random.below(static_cast<std::uint32_t>(combo.strings.size())), hand,
                  kRowToOptionsMs, combo.id);
    }
}

std::optional<std::uint32_t> NavigationPlayer::act(const StateView& view, DriverHand& hand, DriverRandom& random) {
    const std::vector<NavigationRow>& rows = view.navigation_list;
    if (step_ == Step::kEnter) {
        ControlAct press;
        press.id = nav::kEnterId;
        hand.act(NavigationEvent{press});
        step_ = Step::kLook;
        return kLookMs;
    }
    if (rows.size() != left_out_.size()) {  // an unfolded directory: every row has another number
        left_out_.assign(rows.size(), false);
    } else if (step_ == Step::kLook && choice_.row < left_out_.size()) {
        left_out_[choice_.row] = true;  // the window is still open
    }
    if (step_ == Step::kLook) ++refused_;
    step_ = Step::kChoose;
    const std::optional<Choice> choice = choose(rows, random);
    if (!choice) return std::nullopt;
    choice_ = *choice;
    press_row(ControlAct::Kind::kRow, choice_.row, hand, 0);
    if (choice_.unfold) {
        press_row(ControlAct::Kind::kDouble, choice_.row, hand, kRowToButtonMs);
        return kRowToButtonMs + kLookMs;
    }
    draw_options(rows[choice_.row].kind, hand, random);
    step_ = Step::kEnter;
    return kRowToButtonMs;
}

}  // namespace is::debug
