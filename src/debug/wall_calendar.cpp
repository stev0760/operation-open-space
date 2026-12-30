#include "debug/wall_calendar.h"

#include <ctime>

namespace is::debug {

namespace {

// The days from 1970-01-01 to a day of the Gregorian calendar, for years from 1970 on. The year counts
// from March, so that a leap day is its last day.
int days_since_epoch(int year, int month, int day) {
    const int y = month > 2 ? year : year - 1;
    const int months = (month + 9) % 12;  // since March
    const int day_of_year = (153 * months + 2) / 5 + day - 1;
    const int days = 365 * y + y / 4 - y / 100 + y / 400 + day_of_year;
    constexpr int kDaysToEpoch = 719468;  // the same sum for 1970-01-01
    return days - kDaysToEpoch;
}

}  // namespace

FixedCalendar calendar_of(const WallTime& t) {
    const int days = days_since_epoch(t.year, t.month, t.day);
    std::tm local{};
    local.tm_year = t.year - 1900;
    local.tm_mon = t.month - 1;
    local.tm_mday = t.day;
    local.tm_hour = t.hour;
    local.tm_min = t.minute;
    local.tm_sec = t.second;
    local.tm_wday = (days + 4) % 7;  // 1970-01-01 was a Thursday
    local.tm_yday = days - days_since_epoch(t.year, 1, 1);
    const std::time_t time = std::time_t{days} * 86400 + t.hour * 3600 + t.minute * 60 + t.second;
    return FixedCalendar(time, local);
}

}  // namespace is::debug
