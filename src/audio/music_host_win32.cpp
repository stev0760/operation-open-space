// The system calls of the music player (music_host.h) and the Wine test (music_select.h): Win32,
// and the host's twins after them.
#include "audio/music_host.h"
#include "audio/music_select.h"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>

namespace is::audio::glue {

void debug_output(const std::string& line) { OutputDebugStringA(line.c_str()); }

void post_synth_notify(void* hwnd, unsigned wparam, std::uint32_t lparam) {
    PostMessageW(static_cast<HWND>(hwnd), MM_MCINOTIFY, wparam, static_cast<LPARAM>(lparam));
}

}  // namespace is::audio::glue

namespace is::audio::music {

bool under_wine() {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version") != nullptr;
}

}  // namespace is::audio::music

#else  // the host

namespace is::audio::glue {

void debug_output(const std::string&) {}
void post_synth_notify(void*, unsigned, std::uint32_t) {}

}  // namespace is::audio::glue

namespace is::audio::music {

bool under_wine() { return false; }

}  // namespace is::audio::music
#endif
