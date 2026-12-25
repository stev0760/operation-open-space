// What the music player asks of the system: the debugger's log and the notify message to the main
// window. Portable declarations; music_host_win32.cpp has both builds' definitions. The window is
// a `void*` (an HWND), as everywhere in the portable half of src/audio.
#pragma once

#include <cstdint>
#include <string>

namespace is::audio::glue {

// OutputDebugString; nothing on the host.
void debug_output(const std::string& line);
// PostMessage(hwnd, MM_MCINOTIFY, wparam, lparam); nothing on the host.
void post_synth_notify(void* hwnd, unsigned wparam, std::uint32_t lparam);

}  // namespace is::audio::glue
