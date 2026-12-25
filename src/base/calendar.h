// The date and the time of day (ADR 0018 decision 2). Portable; includes the standard library only.
#pragma once

#include <ctime>

namespace is {

class Calendar {
public:
    virtual ~Calendar() = default;
    // time().
    virtual std::time_t now() const = 0;
    // localtime(time()), all zero when the library gives none.
    virtual std::tm local_now() const = 0;
};

// The system's calendar.
class SystemCalendar final : public Calendar {
public:
    std::time_t now() const override;
    std::tm local_now() const override;
};

// A date that stands still: `local` is given apart from `time`, so that a test does not depend on
// the machine's time zone.
class FixedCalendar final : public Calendar {
public:
    FixedCalendar(std::time_t time, const std::tm& local) : time_(time), local_(local) {}
    std::time_t now() const override { return time_; }
    std::tm local_now() const override { return local_; }

private:
    std::time_t time_ = 0;
    std::tm local_{};
};

}  // namespace is
