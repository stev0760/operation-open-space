// The sound keys of INSPACE.INI [Inner Space] that the audio contract takes (audio.h). Separate
// from audio.h so that the engine and the music code can use them without the contract [DESIGN].
#pragma once

#include <filesystem>
#include <string>

namespace is::audio {

// The sound keys of INSPACE.INI [Inner Space] (docs/re/sound.md "Settings",
// [BYTES ISPACE.DLL seg9:0x22ca]); the caller reads the INI.
struct Settings {
    int sound_fx = 0, voice_fx = 0, music = 0, sound_volume = 0, fx_music = 0, stereo_effect = 0, purge_sound = 0,
        stereo_swap = 0, sound_system = 0, mix_channels = 0, saver_volume = 0, force_vol = 0, allow_sound = 0;
    std::filesystem::path snd_path;
    std::string language;
    // [Port] Music and [Port] SoundFont as written (settings::PortSettings), read at init only
    // (ADR 0011 decision 3) [DESIGN].
    std::string port_music;
    std::filesystem::path port_soundfont;
};

}  // namespace is::audio
