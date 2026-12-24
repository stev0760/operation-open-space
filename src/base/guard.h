// The ADR 0016 guard log: a read past a table, a buffer or a record logs once per site through
// the program's todo facility. Unbound, nothing is logged [DESIGN ADR 0016 decisions 2 and 7].
// One sink serves every module; world/world.h and gfx/guard.h give their modules the names.
// Portable; includes the standard library only.
#pragma once

#include <functional>
#include <map>
#include <string>
#include <utility>

namespace is::base {

using GuardTodo = std::function<void(const std::string& what, const char* address)>;

// The sink's one slot; callers use set_guard_todo and guard_todo.
inline GuardTodo& guard_sink() {
    static GuardTodo f;
    return f;
}
inline void set_guard_todo(GuardTodo f) { guard_sink() = std::move(f); }

// Logs (what, address) the first time `once` is false, then sets it.
inline void guard_todo(bool& once, const char* what, const char* address) {
    if (once) return;
    once = true;
    if (guard_sink()) guard_sink()(what, address);
}

// The same with the flag kept here, one per (address, what), for a helper that serves many
// addresses.
inline void guard_todo_site(const char* what, const char* address) {
    static std::map<std::string, bool> once;
    guard_todo(once[std::string(address) + what], what, address);
}

}  // namespace is::base
