// The port's sound system (ADR 0011, docs/re/sound.md): the effects engine of ISPACE.DLL
// (ordinals 7, 8 and 9), INSPACE's sound wrappers and the music requests, over one software
// mixer that writes to waveOut. The parts call only this header.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include "audio/settings.h"
#include "audio/wave_view.h"

namespace is {
class Clock;
class DialogDoor;
}
namespace is::assets {
class AssetStore;
}

namespace is::audio {

struct World;  // engine.h

// The sound system of a program (App::sound). start() makes the session (the engine, the mixer,
// the output and the music) and shutdown() ends it; without a session a call does nothing and
// returns 0 or false. What a setter keeps "across start" is kept here, not in the session.
class SoundSystem {
public:
    SoundSystem();
    ~SoundSystem();
    SoundSystem(const SoundSystem&) = delete;  // the session's functions hold `this`
    SoundSystem& operator=(const SoundSystem&) = delete;

    // Ordinal 7 command 0 with INSPACE's argument DGROUP:0x5a0 (3200, 3200); hwnd_notify is the
    // main window (HWND) for the music notifications; `clock` times the priority and music holds, and
    // `dialogs` shows the Midi Mapper question; both outlive the session.
    bool start(const Settings&, is::assets::AssetStore&, void* hwnd_notify, const Clock& clock,
               DialogDoor& dialogs);
    void shutdown();                                                            // command 1
    void reset_slots();                                                         // command 2
    void focus(bool gained);                                                    // commands 3 and 4
    void reread_settings(const Settings&);  // command 10 and the dialogs' reloads
    int play(int id);  // INSPACE seg10:0x744c(id): the 0x69 reset then the id
    // INSPACE seg10:0x754a(id, x, y, mode): the modes, p/q derivation and the two-step sequences.
    int play_at(int id, int x, int y, int mode, std::uint32_t now);
    // INSPACE seg10:0x7b48: the per-frame ordinal 8 update and the pending second sound. The
    // caller's (x, y), the play-area centre, are not read: the player's points come from
    // set_wave_view (M4 s8) [DESIGN].
    void frame(int x, int y, std::uint32_t now);
    // INSPACE seg10:0x7480(track, flag): tracks and control codes -1, -2, -3, -5.
    void music(int track, int wait);
    void mci_notify(unsigned wparam, unsigned long lparam);  // MM_MCINOTIFY from the main window
    // [DESIGN] test hook: also write the mixed output stream to this WAV file (the IS_AUDIO_DUMP
    // environment variable sets it at start).
    void dump_to(const std::filesystem::path& wav);

    // ---- M7 stage 1 fixer additions to the contract (one writer; listed in the stage report).
    // The play area seg10:0x754a and seg10:0x7b48 pass to ordinals 9 and 8: DGROUP:0x90ea (w) and
    // DGROUP:0x90ec (the play height) [BYTES seg10:0x7838 seg10:0x783b]. Kept across start.
    void set_area(int w, int play_h);
    // INSPACE's own MixChannels read DGROUP:0x920a (seg6:0xc9c, default 1), which seg10:0x7b48's
    // follow-up rule tests [BYTES seg6:0xc9c seg6:0xcac]. Kept across start.
    void set_inspace_mix_channels(int n);
    // ISPACE.DLL seg9:0x3906(DGROUP:0xaa4, 1): the stored track, as seg9:0x220a restarts it after
    // Options closes, outside INSPACE's wrapper seg10:0x7480 [BYTES ISPACE.DLL seg9:0x220a
    // seg9:0x2225].
    void music_restart_stored();
    // ISPACE.DLL DGROUP:0x227e, the capability level command 0 found (0 before command 0).
    int capability() const;

    // ---- M7 stage 3 fixer additions to the contract.
    // Audio OK (ISPACE.DLL seg9:0x331a steps 2-4): the settings re-read, the module loads and
    // unloads, and the session reopen when the channel count differs from the session's
    // DGROUP:0x219e [BYTES ISPACE.DLL seg9:0x34e4 seg9:0x3547 seg9:0x3582 seg9:0x3599].
    void audio_ok(const Settings&);
    // ISPACE.DLL DGROUP:0x219e, the session's channel count: 0 when command 0 opened no session
    // (sound system 0), which Audio init selects as count - 1 [BYTES ISPACE.DLL seg9:0x2fdf].
    int channels() const;

    // ---- M4 stage 1 fixer additions to the contract.
    // seg10:0x754a's sources in a wave (sound.md "INSPACE wrappers" steps 3 and 4): `source` gives
    // the world point of mode 1 (pool a, record b: object words +4, +6) or mode 3 (the dword
    // DGROUP:0x5144), false for none; `to_view` is seg8:0x29ea, a world point to the play area;
    // `pool_count` is DGROUP:0x9324 (a mode-1 pool above it plays nothing). Empty functions unbind
    // (the screens outside a wave play every source from the stand-in point). Kept across start.
    void set_world_source(std::function<bool(int mode, int a, int b, int& x, int& y)> source,
                          std::function<void(int& x, int& y)> to_view, int pool_count);

    // ---- M4 stage 8 sound track additions to the contract.
    // The rest of what seg10:0x754a, seg10:0x7944 and seg10:0x7b48 read in a wave (wave_view.h):
    // the player's world point, which seg10:0x7896's distance seg8:0x285a measures from, its screen
    // point and Size for the Size wrap, and the activity rectangles seg10:0x7896 tests the source
    // point against. `view` fills the struct and returns true while a wave runs; an empty function
    // or false makes every point near and leaves points unwrapped. Kept across start.
    void set_wave_view(std::function<bool(WaveView&)> view);
    // The last play_at call for the log: seg10:0x7896's q (-2 when the call returned before it) and
    // whether ordinal 9 played (its result is 1 only for a priority play) [DESIGN]. False before start.
    bool last_call(int& q, bool& played) const;

private:
    struct Session;  // audio.cpp

    void apply_world_source(World& w);
    void reread(const Settings& in, bool audio_ok);

    // The INSPACE globals the setters keep while no session exists (M7 fixer).
    int area_w_ = 640, area_h_ = 480;  // DGROUP:0x90ea, DGROUP:0x90ec until the first set_area
    int mix_channels_ = 1;             // DGROUP:0x920a, default 1 [BYTES seg6:0xc9c]
    // The wave's sources (set_world_source), kept across start (M4 s1 fixer).
    int pool_count_ = -1;
    std::function<bool(int, int, int, int&, int&)> source_;
    std::function<void(int&, int&)> to_view_;
    std::function<bool(WaveView&)> view_;  // set_wave_view, kept across start (M4 s8)

    std::unique_ptr<Session> session_;  // last: its engine calls the functions above
};

}  // namespace is::audio
