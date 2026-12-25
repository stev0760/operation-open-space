// The ADR 0016 guard log (base/guard.h) under the renderer's namespace.
#pragma once

#include "base/guard.h"

namespace is::gfx {

using base::guard_todo;
using base::GuardTodo;
using base::LogOnce;
using base::set_guard_todo;

}  // namespace is::gfx
