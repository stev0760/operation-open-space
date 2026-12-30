// The sound of a debug run (src/audio/audio.h play_by_clock, advance; src/audio/wave_out.h
// open_by_clock): no device, no thread, and the clock's time. A wave ends, a section of music runs out,
// and a pause holds at ticks of a manual clock, whatever steps the clock takes, and two runs of the same
// calls give the same dump. Portable, on files made here.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <ostream>
#include <random>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "audio/audio.h"
#include "audio/mixer.h"
#include "audio/music_opl3.h"
#include "audio/music_tracks.h"
#include "audio/wave_out.h"
#include "base/clock.h"
#include "doctest.h"
#include "door_fakes.h"
#include "formats/bytes.h"
#include "formats/wav.h"
#include "ne_builder.h"
#include "platform/process_env.h"
#include "platform/unique_file.h"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

namespace a = is::audio;
namespace m = is::audio::music;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr std::uint32_t kRate = 2 * a::kEffectRate;
constexpr std::uint32_t kSteps[] = {1, 7, 27, 50, 1000};  // milliseconds of the clock
constexpr std::uint32_t kStarts[] = {1003, 0xfffffe00u};  // the second wraps on the way

constexpr int kTone = 0x20, kProbe = 0x21;  // sounds of SND_FX.DLL without a hold, a second long each
constexpr std::uint32_t kToneMs = 1000;
constexpr int kTrack = 3;  // the first track of RACE.MID, which asks for more than the file made here has
constexpr std::uint32_t kTrackMs = 8000;
constexpr unsigned long kSynth = 0x80000000ul;  // the port player's notices (music_glue.cpp)

// The frames of `ms` milliseconds from the stream's start.
std::uint64_t frames_in(std::uint64_t ms) { return ms * kRate / 1000; }
// The first tick on the grid `start` + k * `step` that is `after` or more milliseconds past the start.
std::uint32_t on_grid(std::uint32_t start, std::uint32_t step, std::uint32_t after) {
    return start + (after + step - 1) / step * step;
}

void write(const fs::path& to, const Bytes& b) {
    const is::platform::UniqueFile f = is::platform::create_file(to);
    REQUIRE(f);
    REQUIRE(std::fwrite(b.data(), 1, b.size(), f.get()) == b.size());
}
Bytes read(const fs::path& from) {
    std::ifstream in(from, std::ios::binary);
    REQUIRE(in);
    return Bytes(std::istreambuf_iterator<char>(in), {});
}

void put_text(Bytes& b, std::size_t at, const std::string& s) {
    std::copy(s.begin(), s.end(), b.begin() + static_cast<std::ptrdiff_t>(at));
}
// kToneMs of 8-bit, 11,025 Hz, mono, every sample one step above silence.
Bytes tone_wav() {
    constexpr std::uint32_t kSamples = kToneMs * a::kEffectRate / 1000;
    Bytes b(44 + kSamples, 129);
    put_text(b, 0, "RIFF");
    is::fmt::put_le32(b.data() + 4, 36 + kSamples);
    put_text(b, 8, "WAVEfmt ");
    is::fmt::put_le32(b.data() + 16, 16);
    is::fmt::put_le16(b.data() + 20, 1);
    is::fmt::put_le16(b.data() + 22, 1);
    is::fmt::put_le32(b.data() + 24, a::kEffectRate);
    is::fmt::put_le32(b.data() + 28, a::kEffectRate);
    is::fmt::put_le16(b.data() + 32, 1);
    is::fmt::put_le16(b.data() + 34, 8);
    put_text(b, 36, "data");
    is::fmt::put_le32(b.data() + 40, kSamples);
    return b;
}
// An organ note held for kTrackMs (format 0, 96 ticks a quarter of 500 ms).
Bytes organ_smf() {
    return {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,  //
            'M', 'T', 'r', 'k', 0, 0, 0, 16,                    //
            0x00, 0xc0, 0x10,                                   // program 16
            0x00, 0x90, 0x3c, 0x7f,                             // note on
            0x8c, 0x00, 0x80, 0x3c, 0x00,                       // delta 1536: note off
            0x00, 0xff, 0x2f, 0x00};
}

// IS_AUDIO_DUMP for the time of a start; an empty path unsets it.
class DumpVariable {
public:
    explicit DumpVariable(const fs::path& to) : before_(is::platform::env_path("IS_AUDIO_DUMP")) { set(to); }
    ~DumpVariable() { set(before_); }
    DumpVariable(const DumpVariable&) = delete;
    DumpVariable& operator=(const DumpVariable&) = delete;

private:
    static void set(const fs::path& to) {
#ifdef _WIN32
        _wputenv_s(L"IS_AUDIO_DUMP", to.c_str());
#else
        setenv("IS_AUDIO_DUMP", to.c_str(), 1);
#endif
    }
    fs::path before_;
};

// A directory of this process's own with the game's files that a session reads. Removed at the end.
class GameDir {
public:
    GameDir() : dir_(fs::temp_directory_path() / ("is_test_by_clock_" + std::to_string(std::random_device{}()))) {
        fs::create_directories(dir_);
        const auto sound = [](int id) {
            return FakeRes{is::fmt::kWavResourceType, static_cast<std::uint16_t>(id + 100), "", tone_wav()};
        };
        write(dir_ / "SND_FX.DLL", build_ne("ISND_FX", {sound(kTone), sound(kProbe)}));
        write(dir_ / "ENG_LANG.DLL", build_ne("IENG_LANG", {{6, 139, "", string_block({})}}));
        write(m::midi_path(dir_ / "", 1), organ_smf());
        store_ = std::make_unique<is::assets::AssetStore>(dir_);
    }
    ~GameDir() {
        store_.reset();
        std::error_code ec;
        fs::remove_all(dir_, ec);
    }
    GameDir(const GameDir&) = delete;
    GameDir& operator=(const GameDir&) = delete;

    is::assets::AssetStore& store() { return *store_; }
    fs::path file(const std::string& name) const { return dir_ / name; }
    // The effects at full volume, and no music. Without a wave's sources every sound is near.
    a::Settings settings() const {
        a::Settings s{};
        s.sound_fx = 1;
        s.sound_volume = 100;
        s.fx_music = 50;
        s.stereo_effect = 2;
        s.sound_system = 3;
        s.mix_channels = 4;
        s.port_music = "mci";  // which a debug run does not listen to
        s.snd_path = dir_ / "";
        return s;
    }
    a::Settings with_music() const {
        a::Settings s = settings();
        s.music = 1;
        return s;
    }

private:
    fs::path dir_;
    std::unique_ptr<is::assets::AssetStore> store_;
};

// A sound system by the clock, from `start` on, with the debug loop's step: the clock, then advance().
class ClockedRun {
public:
    ClockedRun(GameDir& game, const a::Settings& s, std::uint32_t start, const fs::path& dump = {},
               void* window = nullptr) : clock(start) {
        const DumpVariable variable(dump);
        sound.play_by_clock();
        started = sound.start(s, game.store(), window, clock, door);
        // A source of mode 2 lies between near and far (q = 0): the probe.
        sound.set_world_source(
            [](int, int, int, int& x, int& y) {
                x = 8 * 400;
                y = 0;
                return true;
            },
            nullptr, 0);
        sound.set_wave_view([](a::WaveView& v) {
            v = {};
            v.rect_count = 1;  // everything is inside
            v.rects[0][0] = v.rects[0][1] = -32000;
            v.rects[0][2] = v.rects[0][3] = 32000;
            return true;
        });
    }
    bool step(std::uint32_t ms) {
        clock.advance(ms);
        return sound.advance();
    }
    // Steps for `ms` in all; the notices on the way.
    int run(std::uint32_t ms, std::uint32_t step_ms) {
        int notices = 0;
        while (ms > 0) {
            const std::uint32_t n = std::min(ms, step_ms);
            if (step(n)) ++notices;
            ms -= n;
        }
        return notices;
    }
    // The tick of the next notice, looked for over at most a minute; 0 when none comes.
    std::uint32_t next_notice(std::uint32_t step_ms) {
        for (std::uint32_t passed = 0; passed < 60000; passed += step_ms)
            if (step(step_ms)) return clock.now();
        return 0;
    }
    void play_tone() { CHECK(sound.play_at(kTone, 0, 0, 0, clock.now()) == 1); }
    // The engine has heard that the tone ended: until then it is the priority sound, and a sound with
    // q = 0 is refused, which changes nothing. Once it has, the probe plays.
    bool tone_ended() {
        sound.play_at(kProbe, 0, 0, 2, clock.now());
        int q = -3;
        bool played = false;
        CHECK(sound.last_call(q, played));
        CHECK(q == 0);
        return played;
    }
    std::uint32_t tone_end(std::uint32_t step_ms) {
        for (int turns = 0; turns < 3000; ++turns) {
            step(step_ms);
            if (tone_ended()) return clock.now();
        }
        return 0;
    }

    is::ManualClock clock;
    doortest::FakeDialogDoor door;
    a::SoundSystem sound;
    bool started = false;
};

// Counts the frames a mixer asks for, and the longest block of them.
struct CountingSource final : a::MusicSource {
    std::uint64_t frames = 0;
    std::size_t longest = 0;
    void render_music(std::int16_t* out, std::size_t n, std::uint32_t rate) override {
        CHECK(rate == kRate);
        std::fill_n(out, 2 * n, std::int16_t{0});
        frames += n;
        longest = std::max(longest, n);
    }
};

// A dump's left channel.
std::vector<std::int16_t> left_of(const Bytes& wav) {
    REQUIRE(wav.size() >= 44);
    CHECK(is::fmt::le32(wav.data() + 40) == wav.size() - 44);  // the header counts every frame
    CHECK(is::fmt::le32(wav.data() + 24) == kRate);
    std::vector<std::int16_t> left;
    for (std::size_t at = 44; at + 4 <= wav.size(); at += 4)
        left.push_back(static_cast<std::int16_t>(is::fmt::le16(wav.data() + at)));
    return left;
}
// The stretches of a stream that are not silent, as frame numbers.
struct Stretch {
    std::uint64_t from = 0, to = 0;
    bool operator==(const Stretch& o) const { return from == o.from && to == o.to; }
    friend std::ostream& operator<<(std::ostream& out, const Stretch& s) { return out << s.from << " ... " << s.to; }
};
std::vector<Stretch> sounding(const std::vector<std::int16_t>& stream) {
    std::vector<Stretch> found;
    for (std::size_t i = 0; i < stream.size(); ++i) {
        if (stream[i] == 0) continue;
        if (found.empty() || found.back().to != i) found.push_back({i, i});
        found.back().to = i + 1;
    }
    return found;
}

// One run with a dump: the tone twice, a track with a pause in it, the focus lost and back.
Bytes dump_of_a_run(GameDir& game, const a::Settings& s, std::uint32_t step_ms) {
    const fs::path to = game.file("run.wav");
    ClockedRun run(game, s, 500, to);
    REQUIRE(run.started);
    run.run(200, step_ms);
    run.sound.music(kTrack, 1);
    run.run(400, step_ms);
    run.play_tone();
    run.run(1500, step_ms);
    run.sound.music(-2, 1);
    run.run(700, step_ms);
    run.sound.music(-3, 1);
    run.run(300, step_ms);
    run.play_tone();
    run.run(350, step_ms);
    run.sound.focus(false);
    run.run(1000, step_ms);
    run.sound.focus(true);
    run.run(550, step_ms);
    run.sound.shutdown();
    return read(to);
}

}  // namespace

TEST_CASE("audio by clock: without a session there is nothing to advance") {
    a::SoundSystem sound;
    sound.play_by_clock();
    CHECK_FALSE(sound.advance());
    CHECK_FALSE(sound.has_output_thread());
}

TEST_CASE("audio by clock: the stream holds the clock's whole frames, whatever the steps") {
    constexpr std::uint32_t kPassed = 9973;
    for (const std::uint32_t step : kSteps) {
        for (const std::uint32_t start : kStarts) {
            CAPTURE(step);
            CAPTURE(start);
            a::Mixer mixer;
            const auto counted = std::make_shared<CountingSource>();
            mixer.set_music(counted);
            a::WaveOut out(mixer);
            out.render_to(start);  // not open: nothing
            out.open_by_clock(start);
            CHECK(out.by_clock());
            CHECK_FALSE(out.has_thread());
            CHECK_FALSE(out.device_open());
            CHECK(out.rate() == kRate);
            bool exact = true;
            for (std::uint32_t passed = 0; passed < kPassed;) {
                passed = std::min(passed + step, kPassed);
                out.render_to(start + passed);
                exact = exact && counted->frames == frames_in(passed);
            }
            CHECK(exact);
            CHECK(counted->longest <= 512);
            out.render_to(start + kPassed);  // the clock stands: nothing
            CHECK(counted->frames == frames_in(kPassed));
            out.close();
            CHECK_FALSE(out.by_clock());
            out.render_to(start + kPassed + 1000);
            CHECK(counted->frames == frames_in(kPassed));
        }
    }
}

TEST_CASE("audio by clock: a session has no thread, and one device whatever the machine has") {
    GameDir game;
    a::Settings s = game.with_music();
    s.sound_system = -1;  // the capability level, which the program writes back to the INI
    ClockedRun run(game, s, 1000);
    CHECK(run.started);
    CHECK(run.sound.capability() == 3);
    CHECK(run.sound.channels() == 4);
    CHECK_FALSE(run.sound.has_output_thread());
    run.sound.music(kTrack, 1);
    run.run(1000, 50);
    CHECK_FALSE(run.sound.has_output_thread());
    CHECK(run.door.boxes.empty());  // the MCI backend's Midi Mapper question
    run.sound.shutdown();
    CHECK_FALSE(run.sound.advance());

    // A player's session has its thread, and the clock moves nothing in it.
    is::ManualClock clock;
    a::SoundSystem player;
    const DumpVariable none{fs::path()};
    player.start(game.settings(), game.store(), nullptr, clock, run.door);
    CHECK(player.has_output_thread());
    clock.advance(1000);
    CHECK_FALSE(player.advance());
    player.play_by_clock();  // for the next session, not for this one
    CHECK_FALSE(player.advance());
    CHECK(player.has_output_thread());
    player.shutdown();
    CHECK_FALSE(player.has_output_thread());
}

TEST_CASE("audio by clock: a channel ends a second after its wave of a second began, and not before") {
    const auto wave = std::make_shared<const a::Pcm>(a::kEffectRate, std::uint8_t{129});
    for (const std::uint32_t step : kSteps) {
        for (const std::uint32_t start : kStarts) {
            CAPTURE(step);
            CAPTURE(start);
            a::Mixer mixer;
            mixer.configure(4);
            a::WaveOut out(mixer);
            out.open_by_clock(start);
            std::uint32_t tick = start + 313;
            out.render_to(tick);
            const std::uint32_t due = on_grid(tick, step, 1000);
            REQUIRE(mixer.play(2, wave, 1));
            bool early = false;
            while (tick != due) {
                early = early || !mixer.take_completed().empty();
                tick += step;
                out.render_to(tick);
            }
            CHECK_FALSE(early);
            CHECK(mixer.take_completed() == std::vector<int>{2});
        }
    }
}

TEST_CASE("audio by clock: the engine hears of the end at that tick") {
    GameDir game;
    for (const std::uint32_t step : kSteps) {
        CAPTURE(step);
        ClockedRun run(game, game.settings(), 1003);
        run.run(313, 10);
        const std::uint32_t at = run.clock.now();
        run.play_tone();
        CHECK_FALSE(run.tone_ended());
        CHECK(run.tone_end(step) == on_grid(at, step, kToneMs));
    }
}

TEST_CASE("audio by clock: a wave after a hold starts at its own tick") {
    GameDir game;
    const fs::path dump = game.file("hold.wav");
    ClockedRun run(game, game.settings(), 1000, dump);
    run.step(200);
    run.play_tone();
    run.clock.rest(is::Rest::kShow, 4000);  // inside one step of the loop: no advance()
    run.play_tone();
    CHECK(run.tone_end(50) == 1000 + 200 + 4000 + kToneMs);
    run.sound.shutdown();
    const std::vector<Stretch> found = sounding(left_of(read(dump)));
    REQUIRE(found.size() == 2);
    CHECK(found[0] == Stretch{frames_in(200), frames_in(200 + kToneMs)});
    CHECK(found[1] == Stretch{frames_in(4200), frames_in(4200 + kToneMs)});
}

TEST_CASE("audio by clock: a section of music gives its notice when it has run out, and loops from it") {
    GameDir game;
    for (const std::uint32_t step : kSteps) {
        for (const std::uint32_t start : kStarts) {
            CAPTURE(step);
            CAPTURE(start);
            ClockedRun run(game, game.with_music(), start);
            run.run(313, 10);
            const std::uint32_t at = run.clock.now();
            run.sound.music(kTrack, 1);
            CHECK_FALSE(run.sound.advance());
            // The first call past the section's last frame.
            const std::uint32_t end = run.next_notice(step);
            CHECK(end == on_grid(at, step, kTrackMs + 1));
            CHECK_FALSE(run.sound.advance());

            // The notice winds the track back; the wound track's own notice, at the next step, plays it.
            run.sound.mci_notify(1, kSynth | 1);
            CHECK(run.next_notice(step) == end + step);
            run.sound.mci_notify(1, kSynth | 2);
            CHECK(run.next_notice(step) == on_grid(end + step, step, kTrackMs + 1));
        }
    }
}

TEST_CASE("audio by clock: a section that ends in a hold gives its notice in the next call") {
    GameDir game;
    ClockedRun run(game, game.with_music(), 1000);
    run.sound.music(kTrack, 1);
    run.step(50);
    run.clock.rest(is::Rest::kShow, 2 * kTrackMs);
    run.play_tone();
    CHECK_FALSE(run.sound.advance());  // the notice waits already
    run.sound.mci_notify(1, kSynth | 1);
    CHECK(run.step(50));  // it was the track's: the track winds back
}

TEST_CASE("audio by clock: a paused track gives its notice later by the length of the pause") {
    GameDir game;
    for (const std::uint32_t step : kSteps) {
        CAPTURE(step);
        ClockedRun run(game, game.with_music(), 1000);
        run.sound.music(kTrack, 1);
        CHECK(run.run(3000, step) == 0);
        run.sound.music(-2, 1);
        CHECK(run.run(20000, step) == 0);
        const std::uint32_t resumed = run.clock.now();
        run.sound.music(-3, 1);
        CHECK(run.next_notice(step) == on_grid(resumed, step, kTrackMs - 3000 + 1));
    }
}

TEST_CASE("audio by clock: a lost focus holds the music and ends the waves at its tick (ISPACE 7:3, 7:4)") {
    GameDir game;
    for (const std::uint32_t step : kSteps) {
        CAPTURE(step);
        ClockedRun run(game, game.with_music(), 1000);
        run.sound.music(kTrack, 1);
        CHECK(run.run(3000, step) == 0);
        run.sound.focus(false);
        CHECK(run.run(20000, step) == 0);
        const std::uint32_t back = run.clock.now();
        run.sound.focus(true);
        CHECK(run.next_notice(step) == on_grid(back, step, kTrackMs - 3000 + 1));
    }

    const fs::path dump = game.file("focus.wav");
    ClockedRun run(game, game.settings(), 1000, dump);
    run.step(200);
    run.play_tone();
    run.run(400, 27);
    run.sound.focus(false);
    run.run(600, 27);
    run.sound.play_at(kTone, 0, 0, 0, run.clock.now());  // away: nothing plays
    run.run(1000, 27);
    run.sound.focus(true);
    run.play_tone();
    run.run(1500, 27);
    run.sound.shutdown();
    const std::vector<Stretch> found = sounding(left_of(read(dump)));
    REQUIRE(found.size() == 2);
    CHECK(found[0] == Stretch{frames_in(200), frames_in(600)});
    CHECK(found[1] == Stretch{frames_in(2200), frames_in(2200 + kToneMs)});
}

TEST_CASE("audio by clock: two runs of the same calls give the same dump") {
    GameDir game;
    // The effects alone: the steps of the clock are not to be heard.
    const Bytes effects = dump_of_a_run(game, game.settings(), 27);
    CHECK(effects.size() == 44 + 4 * frames_in(5000));
    CHECK(sounding(left_of(effects)).size() == 2);
    for (const std::uint32_t step : {1u, 1000u}) {
        CAPTURE(step);
        CHECK((dump_of_a_run(game, game.settings(), step) == effects));
    }

    // With the music, which the dump carries whatever [Port] Music says.
    a::Settings s = game.with_music();
    const Bytes music = dump_of_a_run(game, s, 27);
    CHECK((dump_of_a_run(game, s, 27) == music));
    CHECK(music.size() == effects.size());
    CHECK(dump_of_a_run(game, s, 50).size() == effects.size());
    CHECK((music != effects) == m::kOpl3BuiltIn);
    // A SoundFont that is not there leaves the dump to OPL3.
    s.port_music = "soundfont";
    s.port_soundfont = game.file("none.sf2");
    CHECK((dump_of_a_run(game, s, 27) == music));
}

TEST_CASE("audio by clock: a dump's header is a second behind at most, and right at the end") {
    GameDir game;
    const fs::path to = game.file("header.wav");
    a::Mixer mixer;
    a::WaveOut out(mixer);
    out.open_by_clock(0);
    out.dump_to(to);
    for (std::uint32_t tick = 50; tick <= 2450; tick += 50) out.render_to(tick);
    CHECK(is::fmt::le32(read(to).data() + 40) == 4 * frames_in(2000));
    out.close();
    const Bytes whole = read(to);
    CHECK(whole.size() == 44 + 4 * frames_in(2450));
    CHECK(left_of(whole).size() == frames_in(2450));
}

#ifdef _WIN32
TEST_CASE("audio by clock: the notice waits in the window's queue when advance() says so") {
    GameDir game;
    const HWND window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
    REQUIRE(window);
    ClockedRun run(game, game.with_music(), 1000, {}, window);
    run.sound.music(kTrack, 1);
    MSG message{};
    const auto posted = [&] {
        return PeekMessageW(&message, window, MM_MCINOTIFY, MM_MCINOTIFY, PM_REMOVE) != FALSE;
    };
    CHECK(run.run(kTrackMs, 50) == 0);
    CHECK_FALSE(posted());
    CHECK(run.step(50));
    REQUIRE(posted());
    CHECK(message.wParam == 1);
    CHECK(static_cast<unsigned long>(message.lParam) == (kSynth | 1));
    CHECK_FALSE(posted());
    run.sound.mci_notify(static_cast<unsigned>(message.wParam), static_cast<unsigned long>(message.lParam));
    CHECK(run.step(50));  // the track winds back, with a notice of its own
    REQUIRE(posted());
    CHECK(static_cast<unsigned long>(message.lParam) == (kSynth | 2));
    run.sound.shutdown();
    DestroyWindow(window);
}
#endif
