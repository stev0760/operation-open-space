// The Options/Setup dialog ENG_LANG.DLL DIALOG 100 (ISPACE ordinal 10 command 0, procedure
// ordinal 11, ISPACE.DLL seg9:0x15cc) and the Audio Options dialog DIALOG 999 (ordinal 38,
// ISPACE.DLL seg9:0x2f30) of docs/re/sound.md "Audio Options and Options", with the INSPACE
// side seg10:0x7f18 that opens them (menu 0x68 "Options..", popup 0xc0 "Game Options..").
//
// Portable: the list entries per capability level, the enable rules, the scroll arithmetic, the
// INI writes of OK in their order and the sound keys read into audio::Settings; the tests check
// it on the host. audio_options_win32.h applies it to the controls.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "audio/audio.h"
#include "dialogs/rules.h"

namespace is::settings {
class IniFile;
}

namespace is::dialogs {

// The template ids [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ENG_LANG.DLL DIALOG 999].
constexpr std::uint16_t kDlgOptions = 100;
constexpr std::uint16_t kDlgAudio = 999;

// The capability level ISPACE.DLL DGROUP:0x227e the port reports to its settings code: 3 (left
// and right volume), so every mode is offered (ADR 0011 decisions 2 and 5) [DESIGN].
constexpr int kPortCapability = 3;

// ---- Options #100 control ids [BYTES ENG_LANG.DLL DIALOG 100]
namespace opt {
constexpr int kOk = 1, kCancel = 2, kHelp = 106, kSpeedBar = 107, kNormalSpeed = 110,
              kVolumeBar = 111, kZoom = 114, kSoundSystem = 118, kQuick = 119, kVersion = 122,
              kName = 123, kSpeedLabel = 124, kDetail = 126, kEnhance = 130, kDisplay = 132,
              kRelease = 136, kDifficulty = 137, kAudio = 139, kLanguage = 142, kFxKind = 144,
              kVoiceKind = 146, kJoystick = 147, kBraking = 148, kIcon = 591;
}  // namespace opt

// ---- Audio Options #999 control ids [BYTES ENG_LANG.DLL DIALOG 999]
namespace aud {
constexpr int kOk = 1, kCancel = 2, kMusic = 101, kSoundFx = 102, kVoiceFx = 103, kHelp = 106,
              kMixChannels = 128, kBalanceBar = 1001, kKeep = 1003, kSwap = 1004,
              kStereoEffect = 1008;
}  // namespace aud

// Combo 118's string ids: 2233 "No Sound" always, then 2234, 2235 and 2236 while the level is
// at least 1, 2 and 3; the index is the SoundSystem value [BYTES ISPACE.DLL seg9:0x18ea
// seg9:0x1919 seg9:0x194b seg9:0x1981].
std::vector<int> sound_system_strings(int capability);

// The controls the Options init disables for the level: 111 below 2, 118 and 139 below 1
// [BYTES ISPACE.DLL seg9:0x19b7 seg9:0x19d0].
std::vector<int> options_disabled(int capability);

// The controls the Audio init disables: 1004 and 1008 below 3, 1001 below 2, and 101, 102,
// 103, 128 and 1003 below 1 [BYTES ISPACE.DLL seg9:0x30d6 seg9:0x313c seg9:0x3169].
std::vector<int> audio_disabled(int capability);

// Combo 128's entries "1" to "n": n = 8 with WaveMix present, else 1 [BYTES ISPACE.DLL
// seg9:0x2fa1 seg9:0x2fc8]. The port's mixer stands for WaveMix (ADR 0011 decision 1), so its
// dialog passes true [DESIGN].
std::vector<std::string> mix_channel_entries(bool wavemix);
// MixChannels from the combo index: index + 1 [BYTES ISPACE.DLL seg9:0x3367 seg9:0x3493], so
// a combo with no selection (CB_ERR) writes 0, as the original does after a start at sound
// system 0 [ORACLE sound-0002] (M7 s3 fixer).
int mix_channels_of_index(int index);
// The combo selection for the session's channel count DGROUP:0x219e (not the INI's
// MixChannels): count - 1 [BYTES ISPACE.DLL seg9:0x2fdf] [ORACLE sound-0002], so a count of 0
// (no session: a start at sound system 0) selects nothing (-1) (M7 s3 fixer). A count above
// the list selects its last entry [DESIGN].
int mix_channel_index(int channels, bool wavemix);

// The scroll arithmetic of the two sound bars (Master Volume 111, Effects vs. Music 1001):
// line and page codes 0-3 move by 1, SB_THUMBPOSITION and SB_THUMBTRACK go to `pos`, every
// other code leaves the value; the result is clamped to 0-100 [BYTES ISPACE.DLL seg9:0x1d6f
// seg9:0x1d86 seg9:0x31c1 seg9:0x31e2].
int sound_bar_step(int value, int code, int pos);
// Bar 111 plays the test sound 0x23 on SB_ENDSCROLL (8) [BYTES ISPACE.DLL seg9:0x1d4a].
constexpr int kVolumeTestSound = 0x23;

// The Play Speed bar 107: the position of FrameRateSet (1200 gives 1000; up to 36 gives
// (r - 4) * 500 / 32; above, (r - 36) * 500 / 70 + 500; a negative result gives 0)
// [BYTES ISPACE.DLL seg9:0x1a34-0x1aaa], its rate (timing.md "Rate settings", ISPACE.DLL
// seg9:0x2242), and its scroll step (codes 0-3 by 50, 4 and 5 to pos, 6 to 1000, 7 to 0,
// clamped to 0-1000) [BYTES ISPACE.DLL seg9:0x1d01-0x1d2a].
int speed_position(int frame_rate_set);
int speed_rate(int position);
int speed_bar_step(int value, int code, int pos);
// Label 124: "Play Speed  %s" with "Full Out" for the rate 1200, else "%d frames/sec"
// [BYTES ISPACE.DLL seg9:0x1ea8 DGROUP:0x85d DGROUP:0x866 DGROUP:0x874].
std::string speed_label(int position);

// What Options OK writes, in its order: Complex, Braking, Enhance, SoundVolume, SoundSystem,
// Quick, Detail (3 - index), Size and SetSize (2 - index), FrameRateSet (speed_rate)
// [BYTES ISPACE.DLL seg9:0x20b3 seg9:0x20d8 seg9:0x20fe seg9:0x2124 seg9:0x214a seg9:0x2170
// seg9:0x2196 seg9:0x21bb seg9:0x21d0 seg9:0x21fb].
struct OptionsValues {
    int complex = 2;        // combo 137 index
    int braking = 0;        // check 148
    int enhance = 1;        // check 130
    int sound_volume = 100; // ISPACE.DLL DGROUP:0x69e
    int sound_system = 3;   // combo 118 index
    int quick = 1;          // combo 119 index
    int detail_index = 0;   // combo 126 index
    int zoom_index = 1;     // combo 114 index
    int speed = 500;        // ISPACE.DLL DGROUP:0xcfe
};
std::vector<IniWrite> options_ok_writes(const OptionsValues& v);

// What Audio OK writes, in its order: StereoEffect (combo index), FXMusic, Music, SoundFX,
// VoiceFX, MixChannels (index + 1), PurgeSound (1 - Keep), StereoSwap [BYTES ISPACE.DLL
// seg9:0x33d6 seg9:0x33fc seg9:0x3422 seg9:0x3448 seg9:0x346e seg9:0x3493 seg9:0x34b9
// seg9:0x34df].
struct AudioValues {
    int stereo_effect = 2;
    int fx_music = 50;
    int music = 1, sound_fx = 1, voice_fx = 1;
    int mix_index = 3;
    int keep = 0;  // check 1003: PurgeSound = 1 - keep
    int stereo_swap = 0;
};
std::vector<IniWrite> audio_ok_writes(const AudioValues& v);

// After Options OK or Cancel, ISPACE.DLL seg9:0x220a restarts the stored track with
// seg9:0x3906(DGROUP:0xaa4, 1) when Music was off as the dialog opened and is on now, or (OK
// only) when the sound system went from 0 to non-zero [BYTES ISPACE.DLL seg9:0x220a
// seg9:0x221f seg9:0x222b].
bool options_restarts_music(bool ok, int music_at_open, int music_now, int old_system,
                            int new_system);

// The sound keys of [Inner Space] as ISPACE.DLL seg9:0x22ca reads them, with its defaults
// (sound.md "Settings"): SoundFX 1, VoiceFX 1, Music 1, SoundVolume 100, FXMusic 50,
// StereoEffect 2, PurgeSound 1, StereoSwap 0, SoundSystem -1, MixChannels 4, SaverVolume 0,
// ForceVol 0, AllowSound 0, SndPath "" (0x6d bytes) and Language (5 bytes).
audio::Settings audio_settings(const settings::IniFile& ini);

}  // namespace is::dialogs
