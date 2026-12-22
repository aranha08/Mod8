#pragma once

#include "mod8/core/AudioBlock.h"
#include "mod8/core/Biquad.h"

namespace mod8
{

// Automatic gain control at the end of the chain (before the limiter).
//
// Measures the loudness of the plugin input (reference) and of the
// processed output with K-weighting (ITU-R BS.1770, as used for LUFS),
// averaged over `responseMs`, and applies the gain that makes the output as
// loud as the input. Zero latency (it is always slightly late, by design).
//
//  - amount: 0..1, how much of the difference is compensated
//  - gain is limited to +maxBoostDb / -maxCutDb
//  - when the input is silent (below the gate), the gain is frozen, so
//    tails, gaps and stutter silences are not pumped up
class AutoGain
{
public:
    struct Settings
    {
        bool enabled = false; // off by default (spec)
        float amount = 1.0f;
        float maxBoostDb = 12.0f;
        float maxCutDb = 24.0f;
        float responseMs = 400.0f;
        float gateDb = -60.0f; // input loudness below this freezes the gain
    };

    void prepare (double sampleRate);
    void reset() noexcept;

    // `reference` is the latency-aligned plugin input. `io` is processed in place.
    void process (const StereoBlock& io, const StereoBlock& reference, const Settings& s) noexcept;

    float getCurrentGainDb() const noexcept { return currentGainDb; }

private:
    struct Meter
    {
        Biquad shelf[2], highPass[2];
        double meanSquare = 0.0;
        void reset() noexcept;
        double process (float l, float r, double coef) noexcept;
    };

    double sampleRate = 48000.0;
    Meter inMeter, outMeter;
    double gainLinear = 1.0;
    float currentGainDb = 0.0f;
};

} // namespace mod8
