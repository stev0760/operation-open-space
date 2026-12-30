#ifdef _WIN32
#include "platform/system_doors_win32.h"

#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>

namespace is::platform {

void SystemClock::start() {
    LARGE_INTEGER v{};
    QueryPerformanceFrequency(&v);
    frequency_ = v.QuadPart;
    v = {};
    QueryPerformanceCounter(&v);
    start_ = v.QuadPart;
}

std::uint32_t SystemClock::now() const {
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return counter_ms(c.QuadPart, start_, frequency_);
}

std::uint32_t SystemClock::since_boot() const { return GetTickCount(); }

void SystemClock::rest(Rest how, std::uint32_t ms) {
    static_assert(kRestForever == INFINITE);
    switch (how) {
    case Rest::kMessages: MsgWaitForMultipleObjectsEx(0, nullptr, ms, QS_ALLINPUT, MWMO_INPUTAVAILABLE); break;
    case Rest::kShow: MsgWaitForMultipleObjectsEx(0, nullptr, ms, 0, 0); break;
    case Rest::kSleep: Sleep(ms); break;
    case Rest::kSpin: break;
    }
}

bool SystemInput::key_down(std::uint16_t vk) const { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
bool SystemInput::key_down_in_message(std::uint16_t vk) const { return (GetKeyState(vk) & 0x8000) != 0; }

void SystemInput::lift_modifiers() {
    BYTE ks[256] = {};
    if (!GetKeyboardState(ks)) return;
    for (int vk : {VK_SHIFT, VK_CONTROL, VK_MENU, VK_CAPITAL, VK_SPACE}) ks[vk] &= 0x7f;
    SetKeyboardState(ks);
}

PointerPosition SystemInput::pointer() const {
    POINT p{};
    GetCursorPos(&p);
    return {static_cast<int>(p.x), static_cast<int>(p.y)};
}

void SystemInput::move_pointer(int x, int y) { SetCursorPos(x, y); }

std::optional<JoystickReading> SystemInput::joystick() const {
    JOYINFO ji{};
    if (joyGetPos(JOYSTICKID1, &ji) != JOYERR_NOERROR) return std::nullopt;
    return JoystickReading{ji.wXpos, ji.wYpos, ji.wButtons};
}

namespace {

// Counts one running loop for as long as it lives.
class OpenCount {
public:
    explicit OpenCount(int& n) : n_(n) { ++n_; }
    ~OpenCount() { --n_; }
    OpenCount(const OpenCount&) = delete;
    OpenCount& operator=(const OpenCount&) = delete;

private:
    int& n_;
};

}  // namespace

int SystemDialogs::box(const BoxRequest& r) {
    const OpenCount open(open_);
    return MessageBoxW(static_cast<HWND>(r.owner), r.text.c_str(), r.caption.c_str(), r.flags);
}

int SystemDialogs::run(ModalDialog& d) {
    const OpenCount open(open_);
    return d.run_modal();
}

std::optional<std::filesystem::path> SystemDialogs::pick_file(const PickRequest& r) {
    std::wstring file = r.file;
    file.resize(MAX_PATH, L'\0');
    OPENFILENAMEW of{};
    of.lStructSize = sizeof(of);
    of.hwndOwner = static_cast<HWND>(r.owner);
    of.lpstrFilter = r.filter.c_str();
    of.lpstrFile = file.data();
    of.nMaxFile = MAX_PATH;
    of.lpstrTitle = r.title.c_str();
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    const OpenCount open(open_);
    if (!GetOpenFileNameW(&of)) return std::nullopt;
    return std::filesystem::path(file.c_str());
}

void SystemDialogs::popup(const PopupRequest& r) {
    const OpenCount open(open_);
    TrackPopupMenu(static_cast<HMENU>(r.menu), 0, r.x, r.y, 0, static_cast<HWND>(r.owner), nullptr);
}

void set_message_keys(const std::array<bool, 256>& down) {
    std::array<BYTE, 256> states{};
    for (std::size_t vk = 0; vk < states.size(); ++vk) states[vk] = down[vk] ? 0x80 : 0;
    SetKeyboardState(states.data());
}

TimerGrain::TimerGrain() : on_(timeBeginPeriod(1) == TIMERR_NOERROR) {}
TimerGrain::~TimerGrain() {
    if (on_) timeEndPeriod(1);
}

}  // namespace is::platform
#endif
