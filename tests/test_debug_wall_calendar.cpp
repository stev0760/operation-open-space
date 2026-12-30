// The date of a script as the program's calendar (src/debug/wall_calendar.h).
#include "debug/wall_calendar.h"

#include <ctime>

#include "doctest.h"

using is::debug::calendar_of;
using is::debug::WallTime;

namespace {

WallTime at(int year, int month, int day, int hour = 0, int minute = 0, int second = 0) {
    WallTime t;
    t.year = year;
    t.month = month;
    t.day = day;
    t.hour = hour;
    t.minute = minute;
    t.second = second;
    return t;
}

}  // namespace

TEST_CASE("debug calendar: the default date") {
    const is::FixedCalendar calendar = calendar_of(WallTime{});  // 2001-01-03 12:30:00
    CHECK(calendar.now() == 978525000);
    const std::tm t = calendar.local_now();
    CHECK(t.tm_year == 101);
    CHECK(t.tm_mon == 0);
    CHECK(t.tm_mday == 3);
    CHECK(t.tm_hour == 12);
    CHECK(t.tm_min == 30);
    CHECK(t.tm_sec == 0);
    CHECK(t.tm_wday == 3);  // a Wednesday
    CHECK(t.tm_yday == 2);
    CHECK(t.tm_isdst == 0);
}

TEST_CASE("debug calendar: leap days, the turn of a year and the ends of the range") {
    CHECK(calendar_of(at(1980, 1, 1)).now() == 315532800);
    CHECK(calendar_of(at(2000, 2, 29)).now() == 951782400);
    CHECK(calendar_of(at(2000, 2, 29)).local_now().tm_wday == 2);  // a Tuesday
    CHECK(calendar_of(at(2000, 3, 1)).local_now().tm_yday == 60);
    CHECK(calendar_of(at(2001, 3, 1)).local_now().tm_yday == 59);
    CHECK(calendar_of(at(2000, 12, 31)).local_now().tm_yday == 365);
    CHECK(calendar_of(at(1999, 12, 31, 23, 59, 59)).now() + 1 == calendar_of(at(2000, 1, 1)).now());
    CHECK(static_cast<long long>(calendar_of(at(2099, 12, 31, 23, 59, 59)).now()) == 4102444799LL);
}

TEST_CASE("debug calendar: every day follows the one before") {
    // The weekday and the seconds go on by one day over 120 years, and the day of the year starts anew.
    std::time_t before = calendar_of(at(1980, 1, 1)).now() - 86400;
    int weekday = calendar_of(at(1980, 1, 1)).local_now().tm_wday, day_of_year = -1;
    bool holds = true;
    for (int year = 1980; year <= 2099; ++year) {
        day_of_year = -1;
        for (int month = 1; month <= 12; ++month) {
            const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
            const int days = month == 2 ? (leap ? 29 : 28) : month == 4 || month == 6 || month == 9 || month == 11 ? 30
                                                                                                                   : 31;
            for (int day = 1; day <= days; ++day) {
                const is::FixedCalendar calendar = calendar_of(at(year, month, day));
                const std::tm t = calendar.local_now();
                holds = holds && calendar.now() == before + 86400 && t.tm_wday == weekday && t.tm_yday == ++day_of_year;
                before = calendar.now();
                weekday = (weekday + 1) % 7;
            }
        }
    }
    CHECK(holds);
}
