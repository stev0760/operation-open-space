#include "base/clock.h"

namespace is {

void hold_since(Clock& clock, std::uint32_t start, std::uint32_t ms, Rest how, std::uint32_t slice) {
    for (std::uint32_t t = clock.now(); t - start < ms; t = clock.now())
        clock.rest(how, slice != 0 ? slice : ms - (t - start));
}

void hold_until(Clock& clock, std::uint32_t due, Rest how, std::uint32_t slice) {
    for (std::uint32_t t = clock.now(); static_cast<std::int32_t>(due - t) > 0; t = clock.now())
        clock.rest(how, slice != 0 ? slice : due - t);
}

}  // namespace is
