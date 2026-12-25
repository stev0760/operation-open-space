// Sound systems and their sessions (src/audio/audio.h, src/audio/music_glue.h) side by side and one
// after the other: what a setter keeps belongs to its own system and outlives the session, a new
// session starts as the first did, and a session's music plays into its own mixer. Portable, on
// files made here. The effects are one step above silence, so a real output device plays nothing
// that can be heard; the music is rendered by hand and reaches no device.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "audio/audio.h"
#include "audio/mixer.h"
#include "audio/music_glue.h"
#include "audio/music_opl3.h"
#include "audio/music_tracks.h"
#include "base/clock.h"
#include "doctest.h"
#include "door_fakes.h"
#include "formats/bytes.h"
#include "formats/wav.h"
#include "ne_builder.h"
#include "platform/process_env.h"
#include "platform/unique_file.h"

namespace a = is::audio;
namespace m = is::audio::music;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr int kFirst = 0x20, kSecond = 0x21;  // the two sounds of 0x6a, of SND_FX.DLL, no hold
constexpr int kPair = 0x6a, kPairMs = 1000;
constexpr int kStop = 0x6e;  // stops every channel
constexpr int kMiddle = 400;  // cells: the distance that gives q = 0 (engine.h cell_distance)

void write(const fs::path& to, const Bytes& b) {
    const is::platform::UniqueFile f = is::platform::create_file(to);
    REQUIRE(f);
    REQUIRE(std::fwrite(b.data(), 1, b.size(), f.get()) == b.size());
}

// Ten seconds of 8-bit, 11,025 Hz, mono, every sample one step above silence.
Bytes quiet_wav() {
    constexpr std::uint32_t kSamples = 10 * a::kEffectRate;
    Bytes b(44);
    const auto text = [&](std::size_t at, const char* s) { std::copy_n(s, 4, b.begin() + static_cast<std::ptrdiff_t>(at)); };
    text(0, "RIFF");
    is::fmt::put_le32(b.data() + 4, 36 + kSamples);
    text(8, "WAVE");
    text(12, "fmt ");
    is::fmt::put_le32(b.data() + 16, 16);
    is::fmt::put_le16(b.data() + 20, 1);
    is::fmt::put_le16(b.data() + 22, 1);
    is::fmt::put_le32(b.data() + 24, a::kEffectRate);
    is::fmt::put_le32(b.data() + 28, a::kEffectRate);
    is::fmt::put_le16(b.data() + 32, 1);
    is::fmt::put_le16(b.data() + 34, 8);
    text(36, "data");
    is::fmt::put_le32(b.data() + 40, kSamples);
    b.resize(44 + kSamples, 129);
    return b;
}

// RACE.MID's stand-in: an organ note held for eight seconds (format 0, 96 ticks a quarter, 500 ms).
Bytes organ_smf() {
    return {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,  //
            'M', 'T', 'r', 'k', 0, 0, 0, 16,                    //
            0x00, 0xc0, 0x10,                                   // program 16
            0x00, 0x90, 0x3c, 0x7f,                             // note on
            0x8c, 0x00, 0x80, 0x3c, 0x00,                       // delta 1536: note off
            0x00, 0xff, 0x2f, 0x00};
}

void set_dump_variable(const fs::path& to) {
#ifdef _WIN32
    _wputenv_s(L"IS_AUDIO_DUMP", to.c_str());
#else
    setenv("IS_AUDIO_DUMP", to.c_str(), 1);
#endif
}

// A game directory of this process's own, with what a session reads: the two sounds, the Midi
// Mapper question's string table and the MIDI file of track 3. Removed at the end.
class GameDir {
public:
    GameDir() : dir_(fs::temp_directory_path() / ("is_test_sessions_" + std::to_string(std::random_device{}()))) {
        fs::create_directories(dir_);
        const auto sound = [](int id) {
            return FakeRes{is::fmt::kWavResourceType, static_cast<std::uint16_t>(id + 100), "", quiet_wav()};
        };
        write(dir_ / "SND_FX.DLL", build_ne("ISND_FX", {sound(kFirst), sound(kSecond)}));
        write(dir_ / "ENG_LANG.DLL", build_ne("IENG_LANG", {{6, 139, "", string_block({})}}));
        write(m::midi_path(dir_ / "", 1), organ_smf());
        store = std::make_unique<is::assets::AssetStore>(dir_);
    }
    ~GameDir() {
        store.reset();
        std::error_code ec;
        fs::remove_all(dir_, ec);
    }
    GameDir(const GameDir&) = delete;
    GameDir& operator=(const GameDir&) = delete;

    // Starts a session with a dump, which counts as an output device where there is none (audio.cpp).
    bool start(a::SoundSystem& s, int mix_channels) {
        a::Settings in = settings();
        in.mix_channels = mix_channels;
        const fs::path before = is::platform::env_path("IS_AUDIO_DUMP");
        set_dump_variable(dir_ / ("dump" + std::to_string(++dumps_) + ".wav"));
        const bool ok = s.start(in, *store, nullptr, clock, door);
        set_dump_variable(before);
        return ok;
    }
    // The effects at full volume and the music at none, so no volume goes to a MIDI device.
    a::Settings settings() const {
        a::Settings s{};
        s.sound_fx = 1;
        s.sound_volume = 100;
        s.stereo_effect = 2;
        s.sound_system = 3;
        s.port_music = "mci";
        s.snd_path = dir_ / "";  // with its separator, which midi_path keeps
        return s;
    }

    is::ManualClock clock;
    doortest::FakeDialogDoor door;
    std::unique_ptr<is::assets::AssetStore> store;

private:
    fs::path dir_;
    int dumps_ = 0;
};

// The wave a sound system reads: the player and one source on the x axis, in cells of 8 world
// units. A source of mode 2 is always at kMiddle from the player.
struct Wave {
    int player = 0, source = 0, pool_count = 0;
    int asked = 0, converted = 0, viewed = 0;  // the calls of the three functions

    void bind(a::SoundSystem& s) {
        s.set_world_source(
            [this](int mode, int, int, int& x, int& y) {
                ++asked;
                x = 8 * (mode == 2 ? player + kMiddle : source);
                y = 0;
                return true;
            },
            [this](int&, int&) { ++converted; }, pool_count);
        s.set_wave_view([this](a::WaveView& v) {
            ++viewed;
            v = {};
            v.x = 8 * player;
            v.rect_count = 1;  // everything is inside: near gives q = 1, not 0
            v.rects[0][0] = v.rects[0][1] = -32000;
            v.rects[0][2] = v.rects[0][3] = 32000;
            return true;
        });
    }
};

int last_q(const a::SoundSystem& s) {
    int q = -3;
    bool played = false;
    CHECK(s.last_call(q, played));
    return q;
}
bool last_played(const a::SoundSystem& s) {
    int q = -3;
    bool played = false;
    CHECK(s.last_call(q, played));
    return played;
}

// What a running session answers, one member for each thing that a setter or start() gave it.
struct Answers {
    int channels = 0, capability = 0;
    int pool_q = 0;            // an object of pool 2: -2 when that is above the pool count
    int point_q = 0;           // the wave's point: 1 near the player, 0 in between, -1 far
    bool pair = false;         // the second sound of a pair comes: INSPACE's MixChannels above 1
    bool near_centre = false;  // (320, 240) is loud: near the play area's centre
};
Answers ask(a::SoundSystem& s, std::uint32_t now) {
    Answers r;
    r.channels = s.channels();
    r.capability = s.capability();
    s.play_at(kFirst, 2, 5, 1, now);
    r.pool_q = last_q(s);
    s.play_at(kFirst, 0, 0, 3, now);
    r.point_q = last_q(s);

    // The first sound of the pair is of a pool above every count: it plays nothing and arms the
    // second, which plays with q = 1.
    s.play_at(kStop, 0, 0, 0, now);
    s.play_at(kPair, 99, 0, 1, now);
    CHECK(last_q(s) == -2);
    now += kPairMs + 1;
    s.frame(0, 0, now);
    r.pair = last_q(s) == 1;

    // A sound with q = 0 is refused while the priority sound is a loud one with q = 1.
    s.play_at(kStop, 0, 0, 0, now);
    s.play_at(kFirst, 320, 240, 4, now);
    CHECK(last_played(s));
    s.play_at(kSecond, 0, 0, 2, now);
    CHECK(last_q(s) == 0);
    r.near_centre = !last_played(s);
    return r;
}
void check_same(const Answers& x, const Answers& y) {
    CHECK(x.channels == y.channels);
    CHECK(x.capability == y.capability);
    CHECK(x.pool_q == y.pool_q);
    CHECK(x.point_q == y.point_q);
    CHECK(x.pair == y.pair);
    CHECK(x.near_centre == y.near_centre);
}

void check_silent(a::SoundSystem& s) {
    CHECK(s.play(kFirst) == 0);
    CHECK(s.play_at(kFirst, 320, 240, 4, 100) == 0);
    CHECK(s.channels() == 0);
    CHECK(s.capability() == 0);
    int q = 7;
    bool played = true;
    CHECK_FALSE(s.last_call(q, played));
    CHECK(q == 7);
    CHECK(played);
}

}  // namespace

TEST_CASE("audio sessions: without a session a call does nothing and returns 0") {
    GameDir game;
    a::SoundSystem s;
    Wave wave;
    check_silent(s);
    s.set_area(800, 600);
    s.set_inspace_mix_channels(4);
    wave.bind(s);
    s.reset_slots();
    s.focus(false);
    s.focus(true);
    s.reread_settings(game.settings());
    s.audio_ok(game.settings());
    s.frame(0, 0, 100);
    s.music(3, 1);
    s.music_restart_stored();
    s.mci_notify(1, 0);
    s.dump_to("no_session.wav");
    s.shutdown();
    check_silent(s);
    CHECK(s.play_at(kFirst, 2, 5, 1, 100) == 0);
    CHECK(wave.asked + wave.converted + wave.viewed == 0);
    CHECK_FALSE(fs::exists("no_session.wav"));
}

TEST_CASE("audio sessions: two sound systems keep their settings apart") {
    GameDir game;
    a::SoundSystem one, two;
    Wave near_wave{0, 100, 3}, far_wave{1000, 100, 1};
    one.set_inspace_mix_channels(4);  // its area stays the first value, 640 by 480
    near_wave.bind(one);
    two.set_area(3000, 480);  // its MixChannels stays the first value, 1
    far_wave.bind(two);
    REQUIRE(game.start(one, 4));
    check_silent(two);
    REQUIRE(game.start(two, 2));

    const Answers first = ask(one, 1000), second = ask(two, 1000);
    check_same(first, {4, 3, 1, 1, true, true});
    check_same(second, {2, 3, -2, -1, false, false});

    // A change in a running session takes hold there, and only there.
    Wave middle_wave{1000, 1000 + kMiddle, 1};
    one.set_area(3000, 480);
    one.set_inspace_mix_channels(1);
    middle_wave.bind(one);
    const int asked = near_wave.asked, viewed = near_wave.viewed;
    check_same(ask(one, 5000), {4, 3, -2, 0, false, false});
    CHECK(near_wave.asked == asked);
    CHECK(near_wave.viewed == viewed);
    CHECK(middle_wave.asked > 0);
    CHECK(middle_wave.converted > 0);
    CHECK(middle_wave.viewed > 0);
    check_same(ask(two, 5000), second);

    // Without a wave every point is near, and nothing of the last wave is called.
    const int calls = middle_wave.asked + middle_wave.converted + middle_wave.viewed;
    one.set_world_source(nullptr, nullptr, -1);
    one.set_wave_view(nullptr);
    one.play_at(kFirst, 0, 0, 3, 9000);
    CHECK(last_q(one) == 1);
    CHECK(middle_wave.asked + middle_wave.converted + middle_wave.viewed == calls);

    one.shutdown();
    check_silent(one);
    check_same(ask(two, 9000), second);
}

TEST_CASE("audio sessions: a second session starts as the first did") {
    GameDir game;
    a::SoundSystem s;
    Wave wave{0, 100, 1};
    s.set_area(3000, 480);
    s.set_inspace_mix_channels(4);
    wave.bind(s);
    REQUIRE(game.start(s, 4));
    CHECK(last_q(s) == -2);  // no sound yet
    CHECK_FALSE(last_played(s));
    const Answers first = ask(s, 1000);
    check_same(first, {4, 3, -2, 1, true, false});

    // A start of a running session leaves it as it is: its channels and its last call.
    CHECK(game.start(s, 2));
    CHECK(s.channels() == 4);
    CHECK(last_q(s) == 0);

    s.shutdown();
    check_silent(s);
    REQUIRE(game.start(s, 4));
    CHECK(last_q(s) == -2);
    CHECK_FALSE(last_played(s));
    const int converted = wave.converted;
    check_same(ask(s, 1000), first);
    CHECK(wave.converted > converted);

    // What is set between two sessions counts for the next.
    s.shutdown();
    s.set_area(640, 480);
    s.set_inspace_mix_channels(1);
    REQUIRE(game.start(s, 4));
    check_same(ask(s, 1000), {4, 3, -2, 1, false, true});
}

TEST_CASE("audio sessions: each session's music plays into its own mixer") {
    if (!m::kOpl3BuiltIn) {
        MESSAGE("no OPL3 synth in this build: skipped");
        return;
    }
    constexpr std::uint32_t kRate = 2 * a::kEffectRate;
    constexpr unsigned long kSynth = 0x80000000ul;  // the port player's notifies (music_glue.cpp)
    void* const window = reinterpret_cast<void*>(0x1234);  // no window: a posted notify goes nowhere
    GameDir game;
    a::Settings in = game.settings();
    in.music = 1;
    in.fx_music = 50;
    in.port_music = "opl3";
    // Half a second of the mixer's output: does its end carry a tone?
    const auto sounds = [](a::Mixer& mixer) {
        std::vector<std::int16_t> out(2 * 512);
        for (int block = 0; block < 22; ++block) mixer.render(out.data(), 512, kRate);
        return std::any_of(out.begin(), out.end(), [](std::int16_t v) { return v > 200 || v < -200; });
    };
    a::Mixer mixer_one, mixer_two;
    a::glue::MusicSession one, two;
    one.init(in, 3, window, nullptr, &mixer_one, kRate, game.door);
    two.request(3, 1);  // not started: nothing
    two.notify(1, kSynth | 1);
    one.request(3, 1);
    CHECK(sounds(mixer_one));
    CHECK_FALSE(sounds(mixer_two));

    two.init(in, 3, window, nullptr, &mixer_two, kRate, game.door);
    two.request(3, 1);
    CHECK(sounds(mixer_two));

    // A seek with the notify flag plays at its own player's notify, the first of that player. The
    // other player has given its first already and would refuse that number.
    two.request(3, 0);
    CHECK_FALSE(sounds(mixer_two));
    two.request(3, 1);
    one.request(3, 0);
    CHECK_FALSE(sounds(mixer_one));
    one.notify(1, kSynth);  // the number of no notify
    CHECK_FALSE(sounds(mixer_one));
    one.notify(1, kSynth | 1);
    CHECK(sounds(mixer_one));

    // The end of one leaves the other, and a second start plays again.
    one.shutdown();
    one.request(3, 1);
    one.refresh_volume();
    one.focus(false);
    CHECK_FALSE(sounds(mixer_one));
    CHECK(sounds(mixer_two));
    one.init(in, 3, window, nullptr, &mixer_one, kRate, game.door);
    CHECK_FALSE(sounds(mixer_one));
    one.request(3, 1);
    CHECK(sounds(mixer_one));
}
