#ifdef _WIN32
#include "platform/own_desktop_win32.h"

#include <string>
#include <utility>

namespace is::platform {

OwnDesktop::~OwnDesktop() {
    if (desktop_ && before_ != nullptr) SetThreadDesktop(before_);
}

bool OwnDesktop::enter() {
    if (desktop_) return true;
    before_ = GetThreadDesktop(GetCurrentThreadId());
    const std::wstring name = L"OpenSpaceDebug." + std::to_wstring(GetCurrentProcessId());
    UniqueDesktop made(CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr));
    if (!made || !SetThreadDesktop(made.get())) return false;
    desktop_ = std::move(made);
    return true;
}

}  // namespace is::platform
#endif
