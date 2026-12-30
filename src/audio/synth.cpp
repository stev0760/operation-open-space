// The Synth interface's out-of-line destructor (ADR 0011 decision 3) and the silent synth.
#include "audio/synth.h"

#include <algorithm>

namespace is::audio::music {

namespace {

class SilentSynth final : public Synth {
public:
    bool open(const SynthConfig&) override { return true; }
    void reset() override {}
    void midi(const std::uint8_t*, std::size_t) override {}
    void render(std::int16_t* out, std::size_t frames) override { std::fill_n(out, frames * 2, std::int16_t{0}); }
    std::string name() const override { return "silent"; }
};

}  // namespace

Synth::~Synth() = default;

std::unique_ptr<Synth> make_silent() { return std::make_unique<SilentSynth>(); }

}  // namespace is::audio::music
