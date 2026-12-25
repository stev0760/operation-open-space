// A DialogDoor (src/base/dialog_door.h) that shows nothing: it records what it is asked for and
// answers from its members.
#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

#include "base/dialog_door.h"

namespace doortest {

struct FakeDialogDoor final : is::DialogDoor {
    int answer = 0;                             // the button of every box
    std::vector<int> results;                   // the results of the dialogs in order, then -1
    std::optional<std::filesystem::path> file;  // the picked file

    std::vector<is::BoxRequest> boxes;
    std::vector<int> dialogs;  // ModalDialog::dialog_id
    std::vector<is::PickRequest> picks;
    std::vector<is::PopupRequest> popups;

    int box(const is::BoxRequest& r) override {
        boxes.push_back(r);
        return answer;
    }
    int run(is::ModalDialog& d) override {
        const std::size_t i = dialogs.size();
        dialogs.push_back(d.dialog_id());
        return i < results.size() ? results[i] : -1;
    }
    std::optional<std::filesystem::path> pick_file(const is::PickRequest& r) override {
        picks.push_back(r);
        return file;
    }
    void popup(const is::PopupRequest& r) override { popups.push_back(r); }
};

}  // namespace doortest
