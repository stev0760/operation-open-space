// The Options/Setup and Audio Options dialogs (audio_options.h, docs/re/sound.md "Audio Options
// and Options"). The rules; the procedures are audio_options_win32.cpp. Portable.
#include "dialogs/audio_options.h"

#include <algorithm>
#include <cstdio>

#include "settings/settings.h"
#include "formats/bytes.h"

namespace is::dialogs {

// ---------------------------------------------------------------- portable rules

std::vector<int> sound_system_strings(int capability) {
    std::vector<int> out{2233};  // [BYTES ISPACE.DLL seg9:0x18ea]
    for (int level = 1; level <= 3; ++level)
        if (capability >= level) out.push_back(2233 + level);  // seg9:0x1919 0x194b 0x1981
    return out;
}

std::vector<int> options_disabled(int capability) {
    std::vector<int> out;
    if (capability < 2) out.push_back(opt::kVolumeBar);  // [BYTES ISPACE.DLL seg9:0x19b7]
    if (capability < 1) {                                // [BYTES ISPACE.DLL seg9:0x19d0]
        out.push_back(opt::kSoundSystem);
        out.push_back(opt::kAudio);
    }
    return out;
}

std::vector<int> audio_disabled(int capability) {
    std::vector<int> out;
    if (capability < 3) {
        out.push_back(aud::kSwap);
        out.push_back(aud::kStereoEffect);
    }
    if (capability < 2) out.push_back(aud::kBalanceBar);
    if (capability < 1)
        for (int id : {aud::kMusic, aud::kSoundFx, aud::kVoiceFx, aud::kMixChannels, aud::kKeep})
            out.push_back(id);
    return out;
}

std::vector<std::string> mix_channel_entries(bool wavemix) {
    const int n = wavemix ? 8 : 1;
    std::vector<std::string> out;
    for (int i = 1; i <= n; ++i) out.push_back(std::to_string(i));
    return out;
}

int mix_channels_of_index(int index) { return std::clamp(index + 1, 0, 8); }

int mix_channel_index(int channels, bool wavemix) {
    if (channels <= 0) return -1;
    return std::min(channels - 1, wavemix ? 7 : 0);
}

int sound_bar_step(int value, int code, int pos) {
    switch (code) {
    case 0:  // SB_LINEUP
    case 2:  // SB_PAGEUP
        --value;
        break;
    case 1:  // SB_LINEDOWN
    case 3:  // SB_PAGEDOWN
        ++value;
        break;
    case 4:  // SB_THUMBPOSITION
    case 5:  // SB_THUMBTRACK
        value = pos;
        break;
    default: break;
    }
    return std::clamp(value, 0, 100);
}

int speed_position(int r) {
    long p;
    if (r == 1200)
        p = 1000;
    else if (r <= 36)
        p = (static_cast<long>(r) - 4) * 500 / 32;
    else
        p = (static_cast<long>(r) - 36) * 500 / 70 + 500;
    return p < 0 ? 0 : static_cast<int>(p);
}

int speed_rate(int p) {
    // timing.md "Rate settings" [BYTES ISPACE.DLL seg9:0x2242].
    if (p >= 1000) return 1200;
    const int r = p <= 500 ? p * 32 / 500 + 4 : (p - 500) * 70 / 500 + 36;
    return r > 104 ? 1200 : r;
}

int speed_bar_step(int value, int code, int pos) {
    switch (code) {
    case 0:
    case 2: value -= 50; break;
    case 1:
    case 3: value += 50; break;
    case 4:
    case 5: value = pos; break;
    case 6: value = 1000; break;  // SB_TOP
    case 7: value = 0; break;     // SB_BOTTOM
    default: break;
    }
    return std::clamp(value, 0, 1000);
}

std::string speed_label(int position) {
    const int r = speed_rate(position);
    char rate[40];
    if (r == 1200)
        std::snprintf(rate, sizeof rate, "%s", "Full Out");
    else
        std::snprintf(rate, sizeof rate, "%d frames/sec", r);
    return std::string("Play Speed  ") + rate;
}

std::vector<IniWrite> options_ok_writes(const OptionsValues& v) {
    const auto s = [](int n) { return std::to_string(n); };
    const std::string size = s(2 - v.zoom_index);
    return {{"Complex", s(v.complex)},
            {"Braking", s(v.braking)},
            {"Enhance", s(v.enhance)},
            {"SoundVolume", s(v.sound_volume)},
            {"SoundSystem", s(v.sound_system)},
            {"Quick", s(v.quick)},
            {"Detail", s(3 - v.detail_index)},
            {"Size", size},
            {"SetSize", size},
            {"FrameRateSet", s(speed_rate(v.speed))}};
}

std::vector<IniWrite> audio_ok_writes(const AudioValues& v) {
    const auto s = [](int n) { return std::to_string(n); };
    return {{"StereoEffect", s(v.stereo_effect)},
            {"FXMusic", s(v.fx_music)},
            {"Music", s(v.music)},
            {"SoundFX", s(v.sound_fx)},
            {"VoiceFX", s(v.voice_fx)},
            {"MixChannels", s(mix_channels_of_index(v.mix_index))},
            {"PurgeSound", s(1 - v.keep)},
            {"StereoSwap", s(v.stereo_swap)}};
}

bool options_restarts_music(bool ok, int music_at_open, int music_now, int old_system,
                            int new_system) {
    if (music_now != 0 && music_at_open == 0) return true;
    // On Cancel the second test reads a local only OK writes [BYTES ISPACE.DLL seg9:0x1fc1
    // seg9:0x222b]; the port takes it as unchanged [OPEN ISPACE.DLL seg9:0x222b].
    return ok && old_system == 0 && new_system != 0;
}

audio::Settings audio_settings(const settings::IniFile& ini) {
    using settings::kGameSection;
    const auto i = [&](const char* key, int def) { return ini.get_int(kGameSection, key, def); };
    audio::Settings s{};
    s.sound_fx = i("SoundFX", 1);
    s.voice_fx = i("VoiceFX", 1);
    s.music = i("Music", 1);
    s.sound_volume = i("SoundVolume", 100);
    s.fx_music = i("FXMusic", 50);
    s.stereo_effect = i("StereoEffect", 2);
    s.purge_sound = i("PurgeSound", 1);
    s.stereo_swap = i("StereoSwap", 0);
    s.sound_system = i("SoundSystem", -1);
    s.mix_channels = i("MixChannels", 4);
    s.saver_volume = i("SaverVolume", 0);
    s.force_vol = i("ForceVol", 0);
    s.allow_sound = i("AllowSound", 0);
    // SndPath: cp1252 with backslashes; the audio module resolves it (ADR 0003) [DESIGN].
    // Decoded as cp1252, backslashes kept: a narrow std::filesystem::path throws on a non-UTF-8
    // byte under MinGW (M7 s2 fixer).
    s.snd_path = std::filesystem::path(fmt::cp1252_to_utf16(ini.get_string(kGameSection, "SndPath", "", 0x6d)));
    s.language = ini.get_string(kGameSection, "Language", "", 5);
    return s;
}

}  // namespace is::dialogs
