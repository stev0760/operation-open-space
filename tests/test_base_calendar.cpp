// The calendar (src/base/calendar.h): the date that stands still, and the system's own against
// the library's.
#include "base/calendar.h"

#include <ctime>

#include "doctest.h"

TEST_CASE("base calendar: the fixed date is the one given") {
    std::tm local{};
    local.tm_year = 126;
    local.tm_mon = 11;
    local.tm_mday = 24;
    local.tm_hour = 23;
    local.tm_yday = 357;
    const is::FixedCalendar c(1234567, local);
    const is::Calendar& door = c;
    for (int i = 0; i < 2; ++i) {
        CHECK(door.now() == 1234567);
        const std::tm t = door.local_now();
        CHECK(t.tm_year == 126);
        CHECK(t.tm_mon == 11);
        CHECK(t.tm_mday == 24);
        CHECK(t.tm_hour == 23);  // as given, whatever the machine's time zone
        CHECK(t.tm_yday == 357);
    }
}

TEST_CASE("base calendar: the system's calendar is time() and localtime()") {
    const is::SystemCalendar c;
    const std::time_t before = std::time(nullptr);
    const std::time_t t = c.now();
    std::tm local = c.local_now();
    const std::time_t after = std::time(nullptr);
    CHECK(before <= t);
    CHECK(t <= after);
    CHECK(local.tm_mday != 0);
    const std::time_t back = std::mktime(&local);
    CHECK(before <= back);
    CHECK(back <= after);
}
