// The output of the mixer (ADR 0011 decision 1): a waveOut device at 22,050 Hz 16-bit stereo
// (11,025 Hz when the device takes it natively), fed from its own thread with
// Mixer::render, and the IS_AUDIO_DUMP WAV writer [DESIGN]. Without a device (or off Windows)
// the thread renders in real time for the dump alone.
#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>

#include "audio/mixer.h"
#include "platform/unique_file.h"
#include "platform/unique_handle.h"

namespace is::audio {

// A 16-bit stereo PCM WAV file whose header is rewritten after every block, so a killed
// process leaves a readable file.
class WavWriter {
public:
    bool open(const std::filesystem::path& path, std::uint32_t rate);
    void write(const std::int16_t* frames, std::size_t count);
    void close();
    bool is_open() const { return static_cast<bool>(f_); }
    ~WavWriter() { close(); }

private:
    void header();
    platform::UniqueFile f_;
    std::uint32_t rate_ = 0;
    std::uint64_t frames_ = 0;
};

class WaveOut {
public:
    explicit WaveOut(Mixer& mixer) : mixer_(mixer) {}
    ~WaveOut() { close(); }
    // Opens the device and starts the thread; false when no device opens (the thread still
    // runs, so a dump is written).
    bool open();
    void close();
    bool device_open() const { return device_; }
    // A waveOutPrepareHeader or waveOutWrite failed and the thread went on without the device
    // (M7 s3 fixer).
    bool device_failed() const { return failed_.load(); }
    std::uint32_t rate() const { return rate_; }
    void dump_to(const std::filesystem::path& wav);

    // The device ids are not the port's to change: no waveOutSetVolume [DESIGN] ADR 0011.
    static int device_count();

private:
    static constexpr std::size_t kBlockFrames = 512;  // 23 ms at 22,050 Hz

    void run();

    // The device's part of open(), close() and run() (wave_out_win32.cpp; the host's do nothing).
    // Makes event_ and opens handle_ at the first rate the device takes, into rate_; false when
    // none opens.
    bool open_device();
    void wake();          // signals event_: the thread sees stop_ at once
    void close_device();  // the device, then event_
    // Feeds the device until close(), then true; false, with failed_ set, when a prepare or a
    // write fails and the thread goes on without the device.
    bool run_device();
    void deliver(const std::int16_t* frames, std::size_t count);

    // The device's wake-up event, a Win32 HANDLE made by open_device(): CloseHandle in
    // wave_out_win32.cpp (platform::KernelHandleTraits), so this portable header needs no <windows.h>.
    struct EventTraits {
        using handle_type = void*;
        static handle_type invalid() noexcept { return nullptr; }
        static void close(handle_type h) noexcept;
    };

    Mixer& mixer_;
    std::uint32_t rate_ = 22050;
    bool device_ = false;
    void* handle_ = nullptr;  // HWAVEOUT: opened by open_device(), closed by close_device()
    // Signalled by the device for every finished block and by wake() to stop the thread; closed
    // by close_device() after the device, never while the thread waits on it.
    platform::UniqueHandle<EventTraits> event_;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> failed_{false};
    std::mutex dump_mu_;
    WavWriter dump_;
};

}  // namespace is::audio
