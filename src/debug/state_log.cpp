#include "debug/state_log.h"

#include <array>
#include <cstdio>
#include <utility>

#include "shell/game_state.h"

namespace is::debug {

namespace {

// What the C library may hold back before it writes: some 450 frames. One that takes no size keeps
// its own, and the file is the same.
constexpr std::size_t kBufferBytes = 64 * 1024;
// A line of a frame with its fourteen digests, or of a wave's end, and some to spare.
constexpr std::size_t kLineBytes = 384;

std::string line_of(char kind) {
    std::string line;
    line.reserve(kLineBytes);
    line += kind;
    return line;
}

void add(std::string& line, const std::string& word) {
    line += ' ';
    line += word;
}

void add(std::string& line, const char* name, std::int64_t value) {
    add(line, name);
    line += '=';
    line += std::to_string(value);
}

void add_digests(std::string& line, const world::WorldDigest& digests) {
    constexpr std::array<char, 16> kDigits = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    for (const std::uint32_t digest : digests) {
        line += ' ';
        for (int shift = 28; shift >= 0; shift -= 4) line += kDigits[(digest >> shift) & 0xf];
    }
}

}  // namespace

bool StateLog::open(const std::filesystem::path& path) {
    last_ = LoggedStep{};
    in_wave_ = false;
    failed_ = false;
    file_ = platform::create_file(path);
    if (!file_) return false;
    // Refused, the file keeps the buffer it has.
    static_cast<void>(std::setvbuf(file_.get(), nullptr, _IOFBF, kBufferBytes));
    write(std::string{kStateLogMagic});
    std::string parts = "parts";
    for (const char* name : world::kDigestPartNames) add(parts, name);
    write(std::move(parts));
    flush();
    return !failed_;
}

void StateLog::step(const LoggedStep& s, const world::WorldDigest& d, const world::WaveSummary& w) {
    if (s.frames != last_.frames) {
        std::string line = line_of('f');
        add(line, std::to_string(s.frames));
        add(line, std::to_string(s.tick));
        add(line, std::to_string(s.state));
        add_digests(line, d);
        write(std::move(line));
    }
    if (s.state != last_.state) {
        std::string line = line_of('s');
        add(line, std::to_string(s.tick));
        add(line, std::to_string(last_.state));
        add(line, std::to_string(s.state));
        write(std::move(line));
    }
    if (in_wave_ && !shell::within_a_wave(s.state)) {
        wave_ended(s, d, w);
        in_wave_ = false;
    }
    if (s.state == shell::kWave) in_wave_ = true;
    last_ = s;
}

void StateLog::wave_ended(const LoggedStep& s, const world::WorldDigest& d, const world::WaveSummary& w) {
    std::string line = line_of('w');
    add(line, std::to_string(w.wave));
    add(line, std::to_string(s.tick));
    add(line, std::to_string(s.frames));
    add(line, "seconds", w.seconds);
    add(line, "score", w.score);
    add(line, "credit", w.credit);
    add(line, "violence", w.violence);
    add(line, "ships_alive", w.ships_alive);
    add(line, "icons_left", w.icons_left);
    add(line, "icons_captured", w.icons_captured);
    add(line, "icons_destroyed", w.icons_destroyed);
    add(line, "roster", w.roster);
    add(line, "directories", w.directories);
    add_digests(line, d);
    write(std::move(line));
    flush();
}

void StateLog::broken(const world::Breach& b, const LoggedStep& s) {
    std::string line = line_of('b');
    add(line, b.name);
    add(line, std::to_string(s.tick));
    add(line, std::to_string(s.frames));
    add(line, std::to_string(b.pool));
    add(line, std::to_string(b.rec));
    write(std::move(line));
}

void StateLog::end(std::string_view word, const LoggedStep& s) {
    std::string line = line_of('e');
    add(line, std::string(word));
    add(line, std::to_string(s.tick));
    add(line, std::to_string(s.frames));
    write(std::move(line));
    close();
}

void StateLog::close() {
    flush();
    file_.reset();
}

// The line and its end in one call.
void StateLog::write(std::string line) {
    if (!file_ || failed_) return;
    line += '\n';
    failed_ = std::fwrite(line.data(), 1, line.size(), file_.get()) != line.size();
}

void StateLog::flush() {
    if (file_ && !failed_) failed_ = std::fflush(file_.get()) != 0;
}

}  // namespace is::debug
