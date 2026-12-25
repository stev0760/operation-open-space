// The music of a sound session behind audio.cpp: music_tracks.h's Player over the backend that
// music_select.h picks.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>

#include "audio/music_select.h"
#include "audio/music_tracks.h"
#include "audio/settings.h"

namespace is {
class DialogDoor;
}
namespace is::audio {
class Mixer;
}
namespace is::audio::music {
class MidiPlayer;
}

namespace is::audio::glue {

// One session's music, from init() to shutdown(); outside them every call does nothing.
class MusicSession {
public:
    // `mixer` takes a synth backend's stream, rendered at `rate` (the output's rate).
    // `dialogs` shows the MCI backend's Midi Mapper question and outlives the player.
    void init(const Settings& s, int sound_system, void* hwnd_notify, const char* question,
              Mixer* mixer, std::uint32_t rate, DialogDoor& dialogs);
    void shutdown();
    void request(int code, int flag);
    // MM_MCINOTIFY: lParam is the MCI device id for the mci backend and 0 for the port's player.
    void notify(unsigned wparam, unsigned long lparam);
    void focus(bool gained);
    void refresh_volume();
    void restart_stored();  // seg9:0x3906(DGROUP:0xaa4, 1) (M7 fixer)
    void reconfigure(const Settings& s, int sound_system, bool options_restart);

private:
    std::unique_ptr<music::Backend> make_synth_backend(music::Kind kind,
                                                       const std::filesystem::path& sf2, void* hwnd,
                                                       std::uint32_t rate, int initial_volume);

    std::unique_ptr<music::Player> player_;
    Mixer* mixer_ = nullptr;
    // The port's player when a synth backend runs, for the stale-notify check.
    std::shared_ptr<music::MidiPlayer> midi_;
};

}  // namespace is::audio::glue
