// The contract (audio.h) over the engine, the mixer, the output and the music player.
#include "audio/audio.h"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <system_error>
#include <string>

#include "assets/asset_store.h"
#include "audio/engine.h"
#include "audio/mixer.h"
#include "audio/music_glue.h"
#include "audio/wav_source.h"
#include "audio/wave_out.h"
#include "base/clock.h"
#include "platform/process_env.h"

namespace is::audio {

struct SoundSystem::Session {
    Session(assets::AssetStore& store, const Clock& clock)
        : store(store), clock(clock), out(mixer), source(store),
          engine(mixer, source, [this] { return elapsed(); }) {}
    Session(const Session&) = delete;  // the engine's clock holds `this`
    Session& operator=(const Session&) = delete;
    assets::AssetStore& store;
    const Clock& clock;
    std::optional<std::uint32_t> first;  // the clock at the first elapsed()
    Mixer mixer;
    WaveOut out;
    StoreWaveSource source;
    Engine engine;
    MusicWrapper wrapper;
    // DGROUP:0x1e50 for the calls that carry no time: the last `now` a caller gave, moved on by
    // the clock [DESIGN].
    std::int64_t offset = 0;
    glue::MusicSession music;  // the last member: the player goes before the mixer it plays into
    // A debug run's stream up to the clock's tick, before a call that changes what plays: a hold
    // moves the clock within one step of the loop, and what starts after it starts at its own tick.
    // A player's session has the output's thread for that.
    void catch_up() {
        if (out.by_clock()) out.render_to(clock.now());
    }
    // The milliseconds since the first call.
    std::uint32_t elapsed() {
        const std::uint32_t t = clock.now();
        if (!first) first = t;
        return t - *first;
    }
    std::uint32_t now() {
        return static_cast<std::uint32_t>(static_cast<std::int64_t>(elapsed()) + offset);
    }
    void sync(std::uint32_t game_now) {
        offset = static_cast<std::int64_t>(game_now) - static_cast<std::int64_t>(elapsed());
    }
};

SoundSystem::SoundSystem() = default;
SoundSystem::~SoundSystem() = default;

void SoundSystem::apply_world_source(World& w) {
    w.pool_count = pool_count_;
    w.view = view_;
    if (source_) {
        w.source = [this](int mode, int a, int b, Point& p) { return source_(mode, a, b, p.x, p.y); };
    } else {
        w.source = nullptr;
    }
    if (to_view_) {
        w.to_view = [this](Point p) {
            to_view_(p.x, p.y);
            return p;
        };
    } else {
        w.to_view = nullptr;
    }
}

namespace {

// ISPACE.DLL seg9:0xba opens SndPath + the module name (with a `\` appended, seg9:0x162)
// [BYTES ISPACE.DLL seg9:0x152 seg9:0x162 seg9:0x1fe]: the asset store's sound directory.
// An empty SndPath, which the original resolves at the root of the current drive, keeps the
// game directory for the modules, the custom WAVs and the MIDI files alike [DESIGN] ADR 0011
// decision 5. A SndPath that becomes empty on a reread goes back to the game directory. The
// result carries the directory the music opens its files in.
// A SndPath that names a subdirectory which does not exist (a flat distribution directory's
// SOUNDS\) reads from the game directory instead, ADR 0004 decision 4 [DESIGN].
Settings use_snd_path(assets::AssetStore& store, const Settings& in) {
    Settings s = in;
    std::error_code ec;
    if (!s.snd_path.empty() && !std::filesystem::is_directory(s.snd_path, ec)) s.snd_path.clear();
    if (store.sound_dir() != s.snd_path) store.set_sound_dir(s.snd_path);
    if (s.snd_path.empty()) s.snd_path = store.files().dir();
    return s;
}

}  // namespace

bool SoundSystem::start(const Settings& in, assets::AssetStore& store, void* hwnd_notify,
                        const Clock& clock, DialogDoor& dialogs) {
    if (session_) return true;
    const Settings s = use_snd_path(store, in);
    session_ = std::make_unique<Session>(store, clock);
    const std::filesystem::path dump = platform::env_path("IS_AUDIO_DUMP");
    if (by_clock_) session_->out.open_by_clock(clock.now());
    const bool device = !by_clock_ && session_->out.open();
    // A run with a dump and no device still counts one device, so the engine plays into the
    // dump [DESIGN] test hook. A debug run counts one whatever the machine has, so that the
    // capability level is the same everywhere [DESIGN ADR 0018 decision 5].
    int devices = by_clock_ ? 1 : WaveOut::device_count();
    if (devices == 0 && !dump.empty()) devices = 1;
    {
        const std::string output = by_clock_ ? "the clock's output, no thread"
                                   : device  ? "waveOut opened"
                                             : "waveOut did not open";
        const std::string line = "inspace: audio: " + output + ", " + std::to_string(devices) +
                                 " device(s)" + (dump.empty() ? "" : ", dump on") + "\n";
        std::fputs(line.c_str(), stderr);
        std::fflush(stderr);
    }
    if (!dump.empty()) session_->out.dump_to(dump);

    session_->engine.on_music_volume = [this](int) { session_->music.refresh_volume(); };
    session_->engine.on_music_focus = [this](bool gained) { session_->music.focus(gained); };
    session_->engine.world().mix_channels = mix_channels_;
    session_->engine.world().area_w = area_w_;
    session_->engine.world().area_h = area_h_;
    apply_world_source(session_->engine.world());
    // INSPACE's argument DGROUP:0x5a0 (3200, 3200) [BYTES ISPACE.DLL seg9:0x455] (ispace.md).
    const bool ok = session_->engine.command0(s, devices, 3200, 3200);

    if (by_clock_) {
        session_->music.init_by_clock(s, session_->engine.sound_system(), hwnd_notify, &session_->mixer,
                                      session_->out.rate(), !dump.empty());
        return ok;
    }
    const auto question = store.find_string(2219);  // [BYTES ENG_LANG.DLL STRING 139] id 2219
    session_->music.init(s, session_->engine.sound_system(), hwnd_notify,
                         question ? question->c_str() : nullptr, &session_->mixer,
                         session_->out.rate(), dialogs);
    return ok;
}

void SoundSystem::shutdown() {
    if (!session_) return;
    session_->catch_up();
    session_->engine.command1();
    session_->music.shutdown();
    session_->out.close();
    session_.reset();
}

void SoundSystem::reset_slots() {
    if (!session_) return;
    session_->catch_up();
    session_->engine.command2();
}

void SoundSystem::focus(bool gained) {
    if (!session_) return;
    session_->catch_up();
    if (gained)
        session_->engine.command4();
    else
        session_->engine.command3();
}

void SoundSystem::reread(const Settings& in, bool audio_ok) {
    if (!session_) return;
    session_->catch_up();
    const Settings s = use_snd_path(session_->store, in);  // seg9:0xba re-reads SndPath at each load
    session_->engine.reread(s, audio_ok);
    // A plain reconfigure: the music restart of seg9:0x220a runs once, from Options' close,
    // through music_restart_stored().
    session_->music.reconfigure(s, session_->engine.sound_system(), false);
}

void SoundSystem::reread_settings(const Settings& s) { reread(s, false); }

void SoundSystem::audio_ok(const Settings& s) { reread(s, true); }

int SoundSystem::channels() const { return session_ ? session_->engine.channels() : 0; }

void SoundSystem::set_area(int w, int play_h) {
    area_w_ = w;
    area_h_ = play_h;
    if (!session_) return;
    session_->engine.world().area_w = w;
    session_->engine.world().area_h = play_h;
}

void SoundSystem::set_world_source(std::function<bool(int mode, int a, int b, int& x, int& y)> source,
                                   std::function<void(int& x, int& y)> to_view, int pool_count) {
    source_ = std::move(source);
    to_view_ = std::move(to_view);
    pool_count_ = pool_count;
    if (session_) apply_world_source(session_->engine.world());
}

void SoundSystem::set_wave_view(std::function<bool(WaveView&)> view) {
    view_ = std::move(view);
    if (session_) session_->engine.world().view = view_;
}

bool SoundSystem::last_call(int& q, bool& played) const {
    if (!session_) return false;
    q = session_->engine.last_call_q();
    played = session_->engine.last_played();
    return true;
}

void SoundSystem::set_inspace_mix_channels(int n) {
    mix_channels_ = n;
    if (session_) session_->engine.world().mix_channels = n;
}

void SoundSystem::music_restart_stored() {
    if (!session_) return;
    session_->catch_up();
    session_->music.restart_stored();
}

void SoundSystem::play_by_clock() { by_clock_ = true; }

// The session's own output is asked, not by_clock_: one that began before play_by_clock() has its
// device and its thread to the end.
bool SoundSystem::advance() {
    if (!session_ || !session_->out.by_clock()) return false;
    const std::uint32_t before = session_->music.last_notice();
    session_->catch_up();
    return session_->music.last_notice() != before;
}

bool SoundSystem::has_output_thread() const { return session_ && session_->out.has_thread(); }

int SoundSystem::capability() const { return session_ ? session_->engine.capability() : 0; }

int SoundSystem::play(int id) {
    if (!session_) return 0;
    session_->catch_up();
    return session_->engine.play(id, session_->now());
}

int SoundSystem::play_at(int id, int x, int y, int mode, std::uint32_t now) {
    if (!session_) return 0;
    session_->catch_up();
    session_->sync(now);
    return session_->engine.play_at(id, x, y, mode, now);
}

void SoundSystem::frame(int, int, std::uint32_t now) {
    if (!session_) return;
    session_->catch_up();
    session_->sync(now);
    session_->engine.frame(now);
}

void SoundSystem::music(int track, int wait) {
    if (!session_) return;
    session_->catch_up();
    int code = track;
    if (!session_->wrapper.filter(code, session_->now())) return;
    session_->music.request(code, wait);
}

void SoundSystem::mci_notify(unsigned wparam, unsigned long lparam) {
    if (!session_) return;
    session_->catch_up();
    session_->music.notify(wparam, lparam);
}

void SoundSystem::dump_to(const std::filesystem::path& wav) {
    if (!session_) return;
    session_->catch_up();
    session_->out.dump_to(wav);
}

}  // namespace is::audio
