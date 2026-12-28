// The ADR 0016 guard log: a read past a table, a buffer or a record logs once per site through
// the program's todo facility. Unbound, nothing is logged [DESIGN ADR 0016 decisions 2 and 7].
// One sink serves every module; world/world.h and gfx/guard.h give their modules the names.
// Portable; includes the standard library only.
#pragma once

#include <functional>
#include <set>
#include <string>
#include <utility>

namespace is::base {

using GuardTodo = std::function<void(const std::string& what, const char* address)>;

// A log-once flag, one site's own or shared by several, of which the first to use it logs. It reaches
// nothing but a log call, so it may stay static.
class LogOnce {
public:
    // True on the first call only.
    bool first() { return !std::exchange(said_, true); }

private:
    bool said_ = false;
};

// The same for a helper that serves many texts: true on the first call for each key.
class LogOncePerText {
public:
    bool first(const std::string& key) { return said_.insert(key).second; }

private:
    std::set<std::string> said_;
};

// The sink's one slot; callers use set_guard_todo and guard_todo.
inline GuardTodo& guard_sink() {
    static GuardTodo g_guard_sink;
    return g_guard_sink;
}
inline void set_guard_todo(GuardTodo f) { guard_sink() = std::move(f); }

// Logs (what, address) the first time for `once` that a sink is there. Without a sink nothing is
// logged and the flag is kept, so a guard that fires before the program has bound its log is
// heard the next time it fires.
inline void guard_todo(LogOnce& once, const char* what, const char* address) {
    if (guard_sink() && once.first()) guard_sink()(what, address);
}

// The same with the memory kept here, by (address, what), for a helper that serves many
// addresses.
inline void guard_todo_site(const char* what, const char* address) {
    static LogOncePerText once;
    if (guard_sink() && once.first(std::string(address) + what)) guard_sink()(what, address);
}

}  // namespace is::base
