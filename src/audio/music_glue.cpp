// The music player behind audio.cpp (music_glue.h): one Player per session, driven as
// music_tracks.h describes, over the backend music_select.h picks.
#include "audio/music_glue.h"
#include "formats/bytes.h"  // path_utf8 for the log lines (M7 s3 fixer)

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
}  // namespace

// A MIDI player over the synth of `kind`, its stream in the mixer and its notify posted to the
// main window as MM_MCINOTIFY (wParam MCI_NOTIFY_SUCCESSFUL, lParam kSynthNotify | the notify's
// sequence number), so notify() takes both backends' notifies [DESIGN]. MCI's own notifies
// carry the device id in lParam, a small number (M7 s2 fixer).
std::unique_ptr<music::Backend> MusicSession::make_synth_backend(music::Kind kind,
                                                                 const std::filesystem::path& sf2,
                                                                 void* hwnd, std::uint32_t rate,
                                                                 int initial_volume) {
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
    auto player = std::make_shared<music::MidiPlayer>(
        std::move(synth), [hwnd](unsigned wparam, std::uint32_t seq) {
            post_synth_notify(hwnd, wparam, kSynthNotify | seq);
        });
    player->set_volume(initial_volume);  // M7 s2 fixer: see init()
    if (mixer_) mixer_->set_music(player);
    midi_ = player;
    return music::backend_of(player);
}

void MusicSession::init(const Settings& s, int sound_system, void* hwnd_notify, const char* question,
                        Mixer* mixer, std::uint32_t rate, DialogDoor& dialogs) {
    mixer_ = mixer;
    player_ = std::make_unique<music::Player>();
    player_->configure(config(s, sound_system));
    music::SelectEnv env;
    env.wine = music::under_wine();
    env.make_mci = [hwnd_notify, &dialogs, question] {
        return music::make_mci(hwnd_notify, dialogs, question ? question : "");
    };
    // The synth starts at the session's music volume when Player::refresh_volume would send
    // one: its cache DGROUP:0xd06 starts at 0, so a volume of 0 at start is never sent, and the
    // mapper then keeps its own volume, where the port's synth has none to keep and would play
    // at 100 %. Below sound system 2 nothing is ever sent and the synth stays at 100 %
    // [DESIGN] (M7 s2 fixer).
    const int v0 = sound_system > 1 ? music::music_volume(player_->config().level) : 100;
    env.make_synth = [this, hwnd_notify, rate, v0](music::Kind k, const std::filesystem::path& sf2) {
        return make_synth_backend(k, sf2, hwnd_notify, rate, v0);
    };
    env.log = log;
    player_->set_backend(music::select_backend(s.port_music, s.port_soundfont, env));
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
    // [DESIGN] (M7 s2 fixer).
    if (lparam & kSynthNotify) {
        if (!midi_ || !midi_->accept_notify(static_cast<std::uint32_t>(lparam & ~kSynthNotify)))
            return;
    }
    player_->notify(wparam);
}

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
// seg9:0x2225] (M7 fixer).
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
