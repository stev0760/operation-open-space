// The music player behind audio.cpp (music_glue.h): one Player per session, driven as
// music_tracks.h describes, over the backend music_select.h picks.
#include "audio/music_glue.h"
#include "formats/bytes.h"  // path_utf8 for the log lines

#include <cstdio>
#include <memory>
#include <string>

#include "audio/midi_player.h"
#include "audio/mixer.h"
#include "audio/music.h"
#include "audio/music_host.h"
#include "audio/music_select.h"
#include "audio/music_tracks.h"
#include "audio/synth.h"

namespace is::audio::glue {

namespace {
constexpr std::uint32_t kSynthNotify = 0x80000000u;  // lParam tag of the port player's notifies

void log(const std::string& s) {
    const std::string line = "inspace: " + s + "\n";
    std::fputs(line.c_str(), stderr);
    std::fflush(stderr);
    debug_output(line);
}

music::Config config(const Settings& s, int sound_system) {
    return music::config_from(s.music, sound_system, s.sound_volume, s.fx_music, s.snd_path);
}

// The synth of `kind` (kSoundFont with that file, or kOpl3), open at `rate`; empty, with a log line,
// when it is not built in or does not open.
std::unique_ptr<music::Synth> open_synth(music::Kind kind, const std::filesystem::path& sf2,
                                         std::uint32_t rate) {
    std::unique_ptr<music::Synth> synth =
        kind == music::Kind::kOpl3 ? music::make_opl3() : music::make_soundfont();
    if (!synth) {
        log(std::string("music: synth ") + music::kind_name(kind) + " is not built in");
        return nullptr;
    }
    music::SynthConfig cfg;
    cfg.soundfont = sf2;
    cfg.rate = rate;
    if (!synth->open(cfg)) {
        log(std::string("music: synth ") + music::kind_name(kind) + " did not open" +
            (sf2.empty() ? std::string(" (no SoundFont)") : " (" + fmt::path_utf8(sf2) + ")"));
        return nullptr;
    }
    return synth;
}

// The synth a debug run's dump carries; empty when none opens.
std::unique_ptr<music::Synth> synth_for_dump(const Settings& s, std::uint32_t rate) {
    if (music::parse_kind(s.port_music) == music::Kind::kSoundFont) {
        const std::filesystem::path sf2 = music::resolve_soundfont(s.port_soundfont, music::under_wine());
        std::unique_ptr<music::Synth> synth = open_synth(music::Kind::kSoundFont, sf2, rate);
        if (synth) return synth;
    }
    return open_synth(music::Kind::kOpl3, {}, rate);
}
}  // namespace

// A MIDI player over `synth`, its stream in the mixer and its notify posted to the main window as
// MM_MCINOTIFY (wParam MCI_NOTIFY_SUCCESSFUL, lParam kSynthNotify | the notify's sequence number),
// so notify() takes both backends' notifies [DESIGN]. MCI's own notifies carry the device id in
// lParam, a small number.
std::unique_ptr<music::Backend> MusicSession::play_through(std::unique_ptr<music::Synth> synth, void* hwnd,
                                                           int initial_volume) {
    auto player = std::make_shared<music::MidiPlayer>(
        std::move(synth), [hwnd](unsigned wparam, std::uint32_t seq) {
            post_synth_notify(hwnd, wparam, kSynthNotify | seq);
        });
    player->set_volume(initial_volume);  // see first_volume()
    if (mixer_) mixer_->set_music(player);
    midi_ = player;
    return music::backend_of(player);
}

std::unique_ptr<music::Backend> MusicSession::make_synth_backend(music::Kind kind,
                                                                 const std::filesystem::path& sf2,
                                                                 void* hwnd, std::uint32_t rate,
                                                                 int initial_volume) {
    std::unique_ptr<music::Synth> synth = open_synth(kind, sf2, rate);
    if (!synth) return nullptr;
    return play_through(std::move(synth), hwnd, initial_volume);
}

void MusicSession::begin(const Settings& s, int sound_system, Mixer* mixer) {
    mixer_ = mixer;
    player_ = std::make_unique<music::Player>();
    player_->configure(config(s, sound_system));
}

// The synth starts at the session's music volume when Player::refresh_volume would send
// one: its cache DGROUP:0xd06 starts at 0, so a volume of 0 at start is never sent, and the
// mapper then keeps its own volume, where the port's synth has none to keep and would play
// at 100 %. Below sound system 2 nothing is ever sent and the synth stays at 100 %
// [DESIGN].
int MusicSession::first_volume(int sound_system) const {
    return sound_system > 1 ? music::music_volume(player_->config().level) : 100;
}

void MusicSession::init(const Settings& s, int sound_system, void* hwnd_notify, const char* question,
                        Mixer* mixer, std::uint32_t rate, DialogDoor& dialogs) {
    begin(s, sound_system, mixer);
    music::SelectEnv env;
    env.wine = music::under_wine();
    env.make_mci = [hwnd_notify, &dialogs, question] {
        return music::make_mci(hwnd_notify, dialogs, question ? question : "");
    };
    const int v0 = first_volume(sound_system);
    env.make_synth = [this, hwnd_notify, rate, v0](music::Kind k, const std::filesystem::path& sf2) {
        return make_synth_backend(k, sf2, hwnd_notify, rate, v0);
    };
    env.log = log;
    player_->set_backend(music::select_backend(s.port_music, s.port_soundfont, env));
}

void MusicSession::init_by_clock(const Settings& s, int sound_system, void* hwnd_notify, Mixer* mixer,
                                 std::uint32_t rate, bool heard) {
    begin(s, sound_system, mixer);
    std::unique_ptr<music::Synth> synth = heard ? synth_for_dump(s, rate) : nullptr;
    if (!synth) synth = music::make_silent();
    log("music: the port's player by the clock, synth " + synth->name());
    player_->set_backend(play_through(std::move(synth), hwnd_notify, first_volume(sound_system)));
}

void MusicSession::shutdown() {
    player_.reset();
    if (mixer_) mixer_->set_music(nullptr);
    midi_.reset();
    mixer_ = nullptr;
}

void MusicSession::request(int code, int flag) {
    if (player_) player_->request(code, flag);
}

void MusicSession::notify(unsigned wparam, unsigned long lparam) {
    if (!player_) return;
    // The port's player posts kSynthNotify | its sequence number; one a later command
    // superseded is dropped, as MCI would have sent it as superseded or aborted (midi_player.h)
    // [DESIGN].
    if (lparam & kSynthNotify) {
        if (!midi_ || !midi_->accept_notify(static_cast<std::uint32_t>(lparam & ~kSynthNotify)))
            return;
    }
    player_->notify(wparam);
}

std::uint32_t MusicSession::last_notice() const { return midi_ ? midi_->last_notify() : 0; }

void MusicSession::focus(bool gained) {
    if (!player_) return;
    if (gained)
        player_->focus_gained();
    else
        player_->focus_lost();
}

void MusicSession::refresh_volume() {
    if (player_) player_->refresh_volume();
}

// seg9:0x220a's restart: seg9:0x3906(DGROUP:0xaa4, 1) [BYTES ISPACE.DLL seg9:0x220a
// seg9:0x2225].
void MusicSession::restart_stored() {
    if (player_) player_->request(player_->track(), 1);
}

void MusicSession::reconfigure(const Settings& s, int sound_system, bool options_restart) {
    if (!player_) return;
    const music::Config after = config(s, sound_system);
    if (options_restart)
        player_->restart_after_options(player_->config(), after);
    else
        player_->configure(after);
}

}  // namespace is::audio::glue
