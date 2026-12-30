// The output (wave_out.h): the dump, the thread and its device-less timing, and the stream by the
// clock. Portable; the waveOut calls are wave_out_win32.cpp.
#include "audio/wave_out.h"

#include "formats/bytes.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

namespace is::audio {

// ---------------------------------------------------------------- WAV writer

bool WavWriter::open(const std::filesystem::path& path, std::uint32_t rate) {
    close();
    f_ = platform::create_file(path);
    rate_ = rate;
    frames_ = 0;
    if (f_) header();
    return is_open();
}

void WavWriter::header() {
    std::uint8_t h[44] = {};
    const std::uint32_t data = static_cast<std::uint32_t>(frames_ * 4);
    std::copy_n("RIFF", 4, h);
    fmt::put_le32(h + 4, 36 + data);
    std::copy_n("WAVEfmt ", 8, h + 8);
    fmt::put_le32(h + 16, 16);
    fmt::put_le16(h + 20, 1);
    fmt::put_le16(h + 22, 2);
    fmt::put_le32(h + 24, rate_);
    fmt::put_le32(h + 28, rate_ * 4);
    fmt::put_le16(h + 32, 4);
    fmt::put_le16(h + 34, 16);
    std::copy_n("data", 4, h + 36);
    fmt::put_le32(h + 40, data);
    std::fseek(f_.get(), 0, SEEK_SET);
    std::fwrite(h, 1, sizeof h, f_.get());
    std::fseek(f_.get(), 0, SEEK_END);
}

void WavWriter::write(const std::int16_t* frames, std::size_t count) {
    append(frames, count);
    sync();
}

void WavWriter::append(const std::int16_t* frames, std::size_t count) {
    if (!f_) return;
    std::vector<std::uint8_t> b(count * 4);
    for (std::size_t i = 0; i < count * 2; ++i)
        fmt::put_le16(b.data() + 2 * i, static_cast<std::uint16_t>(frames[i]));
    std::fwrite(b.data(), 1, b.size(), f_.get());
    frames_ += count;
}

void WavWriter::sync() {
    if (!f_) return;
    header();
    std::fflush(f_.get());
}

void WavWriter::close() {
    if (!f_) return;
    header();
    f_.reset();
}

// ---------------------------------------------------------------- device

void WaveOut::dump_to(const std::filesystem::path& wav) {
    std::lock_guard<std::mutex> lock(dump_mu_);
    dump_.close();
    if (!wav.empty()) dump_.open(wav, rate_);
}

void WaveOut::deliver(const std::int16_t* frames, std::size_t count) {
    std::lock_guard<std::mutex> lock(dump_mu_);
    if (dump_.is_open()) dump_.write(frames, count);
}

bool WaveOut::open() {
    if (thread_.joinable()) return device_;
    device_ = open_device();
    stop_ = false;
    thread_ = std::thread([this] { run(); });
    return device_;
}

void WaveOut::open_by_clock(std::uint32_t tick) {
    rate_ = kClockedRate;
    tick_ = tick;
    passed_ms_ = 0;
    rendered_ = 0;
    by_clock_ = true;
}

void WaveOut::render_to(std::uint32_t tick) {
    if (!by_clock_) return;
    passed_ms_ += static_cast<std::uint32_t>(tick - tick_);  // modulo 2^32, as the clock
    tick_ = tick;
    const std::uint64_t target = passed_ms_ * rate_ / 1000;
    const std::uint64_t seconds = rendered_ / rate_;
    std::array<std::int16_t, kBlockFrames * 2> block{};
    while (rendered_ < target) {
        const auto n = static_cast<std::size_t>(std::min<std::uint64_t>(kBlockFrames, target - rendered_));
        mixer_.render(block.data(), n, rate_);
        rendered_ += n;
        const std::lock_guard<std::mutex> lock(dump_mu_);
        dump_.append(block.data(), n);
    }
    // The dump's header once a second: a run without waits would spend its time rewriting it.
    if (rendered_ / rate_ == seconds) return;
    const std::lock_guard<std::mutex> lock(dump_mu_);
    dump_.sync();
}

void WaveOut::close() {
    if (thread_.joinable()) {
        stop_ = true;
        wake();
        thread_.join();
    }
    close_device();
    device_ = false;
    by_clock_ = false;
    std::lock_guard<std::mutex> lock(dump_mu_);
    dump_.close();
}

void WaveOut::run() {
    if (device_ && run_device()) return;
    // No device: the mixer still advances in real time, for the dump and the completions.
    std::vector<std::int16_t> block(kBlockFrames * 2);
    auto next = std::chrono::steady_clock::now();
    const auto period = std::chrono::microseconds(kBlockFrames * 1000000ull / rate_);
    while (!stop_) {
        mixer_.render(block.data(), kBlockFrames, rate_);
        deliver(block.data(), kBlockFrames);
        next += period;
        std::this_thread::sleep_until(next);
    }
}

}  // namespace is::audio
