#include "base/calendar.h"

namespace is {

std::time_t SystemCalendar::now() const { return std::time(nullptr); }

std::tm SystemCalendar::local_now() const {
    const std::time_t t = std::time(nullptr);
    const std::tm* tm = std::localtime(&t);
    return tm ? *tm : std::tm{};
}

}  // namespace is
