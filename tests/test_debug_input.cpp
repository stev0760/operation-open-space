// A debug run's input devices, keys and answers (src/debug/scripted_input.h, keys.h, answers.h).
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "debug/answers.h"
#include "debug/keys.h"
#include "debug/scripted_input.h"
#include "doctest.h"

using is::debug::Answer;
using is::debug::AnswerBook;
using is::debug::Asked;
using is::debug::box_has_button;
using is::debug::key_message;
using is::debug::key_name;
using is::debug::key_of;
using is::debug::KeyMessage;
using is::debug::kKeyAlt;
using is::debug::kKeyCapsLock;
using is::debug::kKeyCtrl;
using is::debug::kKeyShift;
using is::debug::kKeySpace;
using is::debug::least_button;
using is::debug::ScriptedInput;

namespace {

Answer box_answer(std::uint32_t from, std::string name, int button, bool standing = false) {
    Answer a;
    a.from = from;
    a.name = std::move(name);
    a.button = button;
    a.standing = standing;
    return a;
}

Answer dialog_answer(std::uint32_t from, int dialog) {
    Answer a;
    a.from = from;
    a.asked = Asked::kDialog;
    a.dialog = dialog;
    return a;
}

// The button of the answer a box gets, 0 without one.
int button_for(AnswerBook& book, std::string_view name, std::uint32_t now) {
    const Answer* const a = book.take(Asked::kBox, name, 0, now);
    return a != nullptr ? a->button : 0;
}

}  // namespace

// ---- the keys

TEST_CASE("debug keys: every name gives its code, in any case") {
    CHECK(key_of("a") == 'A');
    CHECK(key_of("Z") == 'Z');
    CHECK(key_of("0") == '0');
    CHECK(key_of("9") == '9');
    CHECK(key_of("esc") == 0x1b);
    CHECK(key_of("ESC") == 0x1b);
    CHECK(key_of("CapsLock") == kKeyCapsLock);
    CHECK(key_of("shift") == kKeyShift);
    CHECK(key_of("ctrl") == kKeyCtrl);
    CHECK(key_of("alt") == kKeyAlt);
    CHECK(key_of("space") == kKeySpace);
    CHECK(key_of("num0") == 0x60);
    CHECK(key_of("num9") == 0x69);
    CHECK(key_of("plus") == 0x6b);
    CHECK(key_of("minus") == 0x6d);
    CHECK(key_of("f1") == 0x70);
    CHECK(key_of("F12") == 0x7b);
    CHECK(key_of("vk00") == 0);
    CHECK(key_of("VKfF") == 0xff);
    for (const char* const no_key : {"", "-", "+", "\xe9", "[", "@", "`", "escape", "f0", "f13", "f01", "num10", "vk", "vk1",
                                     "vk123", "vkg0", "vk0x", "vk-1", "vk+1", "vk 1", "ab"}) {
        CAPTURE(no_key);
        CHECK_FALSE(key_of(no_key));
    }
    CHECK_FALSE(key_of(std::string_view("a\0", 2)));
}

TEST_CASE("debug keys: the name of every code leads back to it") {
    for (std::uint16_t vk = 0; vk < 256; ++vk) {
        CAPTURE(vk);
        CHECK(key_of(key_name(vk)) == vk);
    }
    CHECK(key_name('Q') == "q");
    CHECK(key_name('7') == "7");
    CHECK(key_name(0x0d) == "enter");
    CHECK(key_name(0x07) == "vk07");
    CHECK(key_name(0xfe) == "vkfe");
    // No key has such a code: the reader refuses the name.
    CHECK_FALSE(key_of(key_name(0x141)));
}

TEST_CASE("debug keys: the message of a key with and without Alt and Ctrl") {
    const KeyMessage down = key_message('A', true, false, false, false);
    CHECK(down.msg == 0x100);
    CHECK(down.wparam == 'A');
    CHECK(down.lparam == 1);
    CHECK(key_message('A', true, true, false, false).lparam == 0x40000001u);
    const KeyMessage up = key_message('A', false, true, false, false);
    CHECK(up.msg == 0x101);
    CHECK(up.lparam == 0xc0000001u);

    CHECK(key_message('X', true, false, false, true).msg == 0x104);
    CHECK(key_message('X', true, false, false, true).lparam == 0x20000001u);
    CHECK(key_message('X', false, true, false, true).msg == 0x105);
    CHECK(key_message('X', false, true, false, true).lparam == 0xe0000001u);
    CHECK(key_message('X', true, false, true, true).msg == 0x100);
    CHECK(key_message('X', true, false, true, false).msg == 0x100);

    // Alt's own: down with Alt already set, up with it cleared.
    CHECK(key_message(kKeyAlt, true, false, false, true).msg == 0x104);
    CHECK(key_message(kKeyAlt, false, true, false, false).msg == 0x105);
    CHECK(key_message(kKeyAlt, false, true, false, false).lparam == 0xc0000001u);
    CHECK(key_message(kKeyAlt, true, false, true, true).msg == 0x100);
    CHECK(key_message(kKeyAlt, false, true, true, false).msg == 0x101);
    // F10 is a key of the menu.
    CHECK(key_message(0x79, true, false, false, false).msg == 0x104);
    CHECK(key_message(0x79, false, true, false, false).msg == 0x105);
}

// ---- the devices

TEST_CASE("debug input: at first no key is down, the pointer is at 0, 0 and there is no joystick") {
    const ScriptedInput input;
    for (std::uint16_t vk = 0; vk < 256; ++vk) {
        CHECK_FALSE(input.key_down(vk));
        CHECK_FALSE(input.key_down_in_message(vk));
    }
    CHECK(input.pointer().x == 0);
    CHECK(input.pointer().y == 0);
    CHECK_FALSE(input.joystick());
}

TEST_CASE("debug input: a key stands as its last event left it") {
    ScriptedInput input;
    CHECK_FALSE(input.set_key({'A', true}));
    CHECK(input.key_down('A'));
    CHECK(input.key_down_in_message('A'));
    CHECK_FALSE(input.key_down('B'));
    CHECK(input.set_key({'A', true}));
    CHECK(input.set_key({'A', false}));
    CHECK_FALSE(input.key_down('A'));
    CHECK_FALSE(input.key_down_in_message('A'));
    CHECK_FALSE(input.set_key({'A', false}));

    CHECK_FALSE(input.set_key({0xff, true}));
    CHECK(input.key_down(0xff));
    // No key has these codes.
    CHECK_FALSE(input.set_key({0x100, true}));
    CHECK_FALSE(input.set_key({0xffff, true}));
    CHECK_FALSE(input.key_down(0x100));
    CHECK_FALSE(input.key_down_in_message(0xffff));
    CHECK_FALSE(input.key_down(0));
}

TEST_CASE("debug input: lifted modifiers are up in the messages and stay held") {
    ScriptedInput input;
    const std::vector<std::uint16_t> lifted = {kKeyShift, kKeyCtrl, kKeyAlt, kKeyCapsLock, kKeySpace};
    for (const std::uint16_t vk : lifted) input.set_key({vk, true});
    input.set_key({'A', true});
    input.lift_modifiers();
    for (const std::uint16_t vk : lifted) {
        CAPTURE(vk);
        CHECK(input.key_down(vk));
        CHECK_FALSE(input.key_down_in_message(vk));
        CHECK_FALSE(input.message_state()[vk]);
    }
    CHECK(input.key_down_in_message('A'));
    CHECK(input.message_state()['A']);
    // Another key's event leaves them lifted, their own sets them again.
    input.set_key({'B', true});
    CHECK_FALSE(input.key_down_in_message(kKeyCtrl));
    CHECK(input.set_key({kKeyCtrl, true}));
    CHECK(input.key_down_in_message(kKeyCtrl));
}

TEST_CASE("debug input: the pointer and the joystick are where they were put") {
    ScriptedInput input;
    input.move_pointer(-3, 700);
    CHECK(input.pointer().x == -3);
    CHECK(input.pointer().y == 700);
    input.set_joystick(is::JoystickReading{1, 65535, 6});
    REQUIRE(input.joystick());
    CHECK(input.joystick()->y == 65535);
    CHECK(input.joystick()->buttons == 6);
    input.set_joystick(std::nullopt);
    CHECK_FALSE(input.joystick());
}

// ---- the answers

TEST_CASE("debug answers: each serves one question, in the order of the lines and from its tick on") {
    AnswerBook none;
    CHECK(none.take(Asked::kBox, "usage", 0, 0) == nullptr);
    CHECK(none.unused().empty());

    AnswerBook book({box_answer(100, "manual", 1), box_answer(100, "usage", 6), box_answer(200, "manual", 2)});
    CHECK(button_for(book, "manual", 99) == 0);
    CHECK(book.unused().size() == 3);
    CHECK(button_for(book, "manual", 100) == 1);
    CHECK(button_for(book, "manual", 199) == 0);
    CHECK(button_for(book, "ambulance", 300) == 0);
    REQUIRE(book.unused().size() == 2);
    CHECK(book.unused()[0]->name == "usage");
    CHECK(button_for(book, "manual", 5000) == 2);
    CHECK(button_for(book, "manual", 5000) == 0);
    CHECK(button_for(book, "usage", 5000) == 6);
    CHECK(book.unused().empty());
}

TEST_CASE("debug answers: a standing one serves what no answer of its own does, the last one reached first") {
    AnswerBook book({box_answer(0, "manual", 1, true), box_answer(50, "manual", 2), box_answer(100, "manual", 3, true)});
    CHECK(button_for(book, "manual", 10) == 1);
    CHECK(button_for(book, "manual", 10) == 1);
    CHECK(button_for(book, "manual", 60) == 2);
    CHECK(button_for(book, "manual", 60) == 1);
    CHECK(button_for(book, "manual", 100) == 3);
    CHECK(button_for(book, "manual", 100) == 3);
    CHECK(book.unused().empty());
}

TEST_CASE("debug answers: a dialog is known by its number, and no kind serves another") {
    AnswerBook book({dialog_answer(0, 244), box_answer(0, "popup-menu", 1)});
    CHECK(book.take(Asked::kDialog, "", 245, 0) == nullptr);
    CHECK(book.take(Asked::kBox, "", 244, 0) == nullptr);
    CHECK(book.take(Asked::kPopup, "popup-menu", 0, 0) == nullptr);
    CHECK(book.take(Asked::kPick, "popup-menu", 0, 0) == nullptr);
    const Answer* const dialog = book.take(Asked::kDialog, "exit", 244, 0);
    REQUIRE(dialog != nullptr);
    CHECK(dialog->dialog == 244);
}

TEST_CASE("debug answers: a tick is reached across the wrap of the clock") {
    AnswerBook book({box_answer(0xfffffff0u, "manual", 1), box_answer(5, "manual", 2)});
    CHECK(button_for(book, "manual", 0xffffffefu) == 0);
    CHECK(button_for(book, "manual", 4) == 1);
    CHECK(button_for(book, "manual", 4) == 0);
    CHECK(button_for(book, "manual", 5) == 2);
}

TEST_CASE("debug answers: the buttons of every type of box, and the one that changes least") {
    struct Type {
        std::vector<int> buttons;
        int least = 0;
    };
    const std::vector<Type> types = {{{1}, 1}, {{1, 2}, 2}, {{3, 4, 5}, 3}, {{6, 7, 2}, 2}, {{6, 7}, 7}, {{4, 2}, 2}, {{2, 10, 11}, 2}, {{1}, 1}, {{1}, 1}};
    for (unsigned type = 0; type < types.size(); ++type) {
        // An icon and a default button beside the type change nothing.
        for (const unsigned flags : {type, type | 0x1130u}) {
            CAPTURE(flags);
            CHECK(least_button(flags) == types[type].least);
            for (int id = 0; id <= 12; ++id) {
                bool expected = false;
                for (const int button : types[type].buttons) expected = expected || button == id;
                CAPTURE(id);
                CHECK(box_has_button(flags, id) == expected);
            }
        }
    }
}
