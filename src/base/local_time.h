// The local date and time. Portable; includes the standard library only.
#pragma once

#include <ctime>

namespace is {

// localtime(time()), all zero when the library gives none.
inline std::tm local_now() {
    const std::time_t t = std::time(nullptr);
    const std::tm* tm = std::localtime(&t);
    return tm ? *tm : std::tm{};
}

}  // namespace is
