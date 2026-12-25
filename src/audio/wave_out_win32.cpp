// The waveOut device of WaveOut (wave_out.h): Win32, and the host's device-less twins after it.
// The thread, the dump and the device-less clock are wave_out.cpp.
#include "audio/wave_out.h"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>

#include <vector>

#include "platform/handles_win32.h"

namespace is::audio {

namespace {
constexpr int kBlocks = 4;
}  // namespace

void WaveOut::EventTraits::close(handle_type h) noexcept { platform::KernelHandleTraits::close(h); }

int WaveOut::device_count() { return static_cast<int>(waveOutGetNumDevs()); }

bool WaveOut::open_device() {
    event_.reset(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    // 22,050 Hz first, as a modern device takes it; 11,025 Hz when that fails [DESIGN].
    for (std::uint32_t rate : {22050u, 11025u}) {
        WAVEFORMATEX f{};
        f.wFormatTag = WAVE_FORMAT_PCM;
        f.nChannels = 2;
        f.nSamplesPerSec = rate;
        f.wBitsPerSample = 16;
        f.nBlockAlign = 4;
        f.nAvgBytesPerSec = rate * 4;
        HWAVEOUT h = nullptr;
        if (waveOutOpen(&h, WAVE_MAPPER, &f, reinterpret_cast<DWORD_PTR>(event_.get()), 0,
                        CALLBACK_EVENT) == MMSYSERR_NOERROR) {
            handle_ = h;
            rate_ = rate;
            return true;
        }
    }
    return false;
}

void WaveOut::wake() {
    if (event_) SetEvent(event_.get());
}

void WaveOut::close_device() {
    if (handle_) {
        waveOutReset(static_cast<HWAVEOUT>(handle_));
        waveOutClose(static_cast<HWAVEOUT>(handle_));
        handle_ = nullptr;
    }
    event_.reset();  // CloseHandle, after the device that signals it
}

bool WaveOut::run_device() {
    HWAVEOUT h = static_cast<HWAVEOUT>(handle_);
    std::vector<std::vector<std::int16_t>> data(kBlocks,
                                                std::vector<std::int16_t>(kBlockFrames * 2));
    std::vector<WAVEHDR> hdr(kBlocks);
    // A failed prepare or write (device removed, driver error) leaves the device: the
    // block would never come back DONE, the mixer would stop and no channel would
    // complete, so the thread goes on in run()'s device-less real-time loop [DESIGN]
    // (M7 s3 fixer).
    bool ok = true;
    for (int i = 0; i < kBlocks; ++i) {
        hdr[i] = WAVEHDR{};
        hdr[i].lpData = reinterpret_cast<LPSTR>(data[i].data());
        hdr[i].dwBufferLength = static_cast<DWORD>(kBlockFrames * 4);
        if (waveOutPrepareHeader(h, &hdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) ok = false;
        hdr[i].dwFlags |= WHDR_DONE;
    }
    while (ok && !stop_) {
        for (int i = 0; i < kBlocks && ok; ++i) {
            if (!(hdr[i].dwFlags & WHDR_DONE)) continue;
            mixer_.render(data[i].data(), kBlockFrames, rate_);
            deliver(data[i].data(), kBlockFrames);
            hdr[i].dwFlags &= ~static_cast<DWORD>(WHDR_DONE);
            if (waveOutWrite(h, &hdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) ok = false;
        }
        if (ok) WaitForSingleObject(event_.get(), 100);
    }
    waveOutReset(h);
    for (int i = 0; i < kBlocks; ++i)
        if (hdr[i].dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(h, &hdr[i], sizeof(WAVEHDR));
    if (stop_) return true;
    failed_ = true;
    return false;
}

}  // namespace is::audio

#else  // the host

namespace is::audio {

void WaveOut::EventTraits::close(handle_type) noexcept {}
int WaveOut::device_count() { return 0; }
bool WaveOut::open_device() { return false; }
void WaveOut::wake() {}
void WaveOut::close_device() {}
bool WaveOut::run_device() { return false; }

}  // namespace is::audio
#endif
