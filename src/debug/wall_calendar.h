// The date of a script as the program's calendar (ADR 0018 decision 2). Portable.
#pragma once

#include "base/calendar.h"
#include "debug/script.h"

namespace is::debug {

// A calendar that stands at `t`: the local time is `t` itself and time() the seconds since 1970 as if
// it were UTC, worked out without the machine's time zone. `t` is a date a script may name.
FixedCalendar calendar_of(const WallTime& t);

}  // namespace is::debug
