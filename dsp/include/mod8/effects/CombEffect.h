#pragma once

#include "mod8/core/Effect.h"
#include "mod8/core/Smoother.h"

#include <array>
#include <vector>

namespace mod8::fx
{

// Feedback comb filter, tuned in Hz or as a note.
// Feedback is bipolar: positive = all harmonics, negative = odd harmonics
// (sounds an octave lower, hollow). Drive saturates inside the loop.
class CombEffect final : public Effect
{
public:
    enum Param
    {
        TuneMode, Frequency, Note, Fine, Feedback, Drive, Damping, Spread, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.comb"; }
    const char* displayName() const noexcept override { return "Comb"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;
    void valueText (size_t p, float norm, char* buf, size_t size) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 4.0; }

private:
    struct Channel
    {
        std::vector<float> buf;
        int writePos = 0;
        double damp = 0.0;
        OnePoleSmoother delay; // in samples
    };

    float readFrac (const Channel& c, double delay) const noexcept;

    double sampleRate = 48000.0;
    int mask = 0;
    std::array<Channel, kNumChannels> channels;
    bool first = true;
};

} // namespace mod8::fx
