// How a part of the program that holds values is made (app/app.h, world/module_win32.h,
// hud/module_win32.h). Portable; includes the standard library only.
#pragma once

#include <memory>
#include <type_traits>

namespace is::base {

// A T on the heap, zeroed before its members' initialisers run, as a static object is.
// std::make_unique<T>() does that only for a type without a constructor written by hand; an aggregate
// has none, so one that is added later does not compile here.
template <typename T>
std::unique_ptr<T> make_zeroed() {
    static_assert(std::is_aggregate_v<T>, "a constructor written by hand ends the zeroing");
    return std::make_unique<T>();
}

}  // namespace is::base
