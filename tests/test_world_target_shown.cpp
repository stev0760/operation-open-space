// seg13:0x59e8, the "shown in a display" test (src/world/target_shown.h), against the listing
// [BYTES seg13:0x59e8-0x5a69]. M5 stage 5, track PICTURES.
#include "doctest.h"

#include "world/target_shown.h"

using is::world::target_shown;
using is::world::TargetShownWords;

TEST_CASE("seg13:0x59e8: nothing open shows nothing") {
    TargetShownWords s;
    s.info_mode = 1;  // DGROUP:0xa76's file value
    CHECK_FALSE(target_shown(s, 0, 0));
    CHECK_FALSE(target_shown(s, 9, 0));
    CHECK_FALSE(target_shown(s, 14, 0));
}

TEST_CASE("seg13:0x59e8: the icon column shows every icon, and only icons") {
    TargetShownWords s;
    s.icon_column = true;
    CHECK(target_shown(s, 0, 0));
    CHECK(target_shown(s, 0, 7));
    CHECK(target_shown(s, 0, -1));  // no record test on this branch [BYTES seg13:0x59f5-0x5a05]
    CHECK_FALSE(target_shown(s, 9, 0));
    CHECK_FALSE(target_shown(s, 14, 0));
}

TEST_CASE("seg13:0x59e8: the Smart window shows every ship of the ship pool word") {
    TargetShownWords s;
    s.smart_window = true;
    CHECK(target_shown(s, 14, 0));
    CHECK(target_shown(s, 14, 5));
    CHECK_FALSE(target_shown(s, 9, 0));
    // seg13:0x297 pushes the literal 14; with DGROUP:0x9324 = 20 (the seg18 layout) the branch fails.
    s.ship_pool = 20;
    CHECK_FALSE(target_shown(s, 14, 0));
    CHECK(target_shown(s, 20, 3));
}

TEST_CASE("seg13:0x59e8: mark 0 counts only in mode 2, mark 1 only in mode 3") {
    TargetShownWords s;
    s.mark_pool[0] = 9;
    s.mark_rec[0] = 3;
    s.mark_pool[1] = 9;
    s.mark_rec[1] = 4;
    s.info_mode = 2;
    CHECK(target_shown(s, 9, 3));
    CHECK_FALSE(target_shown(s, 9, 4));
    CHECK_FALSE(target_shown(s, 9, 2));
    CHECK_FALSE(target_shown(s, 8, 3));
    s.info_mode = 3;
    CHECK_FALSE(target_shown(s, 9, 3));
    CHECK(target_shown(s, 9, 4));
    s.info_mode = 4;  // the frame rate
    CHECK_FALSE(target_shown(s, 9, 3));
    CHECK_FALSE(target_shown(s, 9, 4));
}

TEST_CASE("seg13:0x59e8: mark 2 counts while its window DGROUP:0x95fc exists") {
    TargetShownWords s;
    s.mark_pool[2] = 0;
    s.mark_rec[2] = 5;
    CHECK_FALSE(target_shown(s, 0, 5));
    s.watch_window = true;
    CHECK(target_shown(s, 0, 5));
    CHECK_FALSE(target_shown(s, 0, 4));
}

TEST_CASE("seg13:0x59e8: the compares are 16-bit words") {
    TargetShownWords s;
    s.info_mode = 2;
    s.mark_pool[0] = 9;
    s.mark_rec[0] = 1;
    CHECK(target_shown(s, 9 + 0x10000, 1 + 0x10000));
}

TEST_CASE("seg13:0x59e8: the program's source") {
    is::world::set_target_shown_source(nullptr);
    CHECK_FALSE(is::world::target_shown(0, 0));  // no source: 0
    is::world::set_target_shown_source([] {
        TargetShownWords s;
        s.info_mode = 2;
        s.mark_pool[0] = 9;
        s.mark_rec[0] = 2;
        return s;
    });
    CHECK(is::world::target_shown(9, 2));
    CHECK_FALSE(is::world::target_shown(9, 1));
    is::world::set_target_shown_source(nullptr);
}
