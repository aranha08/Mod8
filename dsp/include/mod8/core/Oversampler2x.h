#pragma once

#include "mod8/core/Constants.h"

#include <array>
#include <cstddef>

namespace mod8
{

// 2x oversampling around a per-sample nonlinearity, linear phase.
//
// Two 31-tap Kaiser half-band FIR filters (up and down) at the doubled rate.
// Latency is exactly kLatency samples at the base rate, so Quality-mode
// effects stay phase-aligned. Passband to ~0.36 fs (17 kHz at 48 kHz).
class Oversampler2x
{
public:
    static constexpr int kTaps = 31;
    static constexpr int kLatency = (kTaps - 1) / 2; // 15 base-rate samples

    Oversampler2x();
    void reset() noexcept;

    // Upsample x, apply shaper to both 2x samples, downsample.
    template <typename Shaper>
    float process (int ch, float x, Shaper&& shaper) noexcept
    {
        State& s = state[(std::size_t) ch];
        // Upsampling by zero-stuffing: the two new 2x-rate inputs are 2x and 0.
        float out = 0.0f;
        for (int phase = 0; phase < 2; ++phase)
        {
            s.up[(std::size_t) s.upPos] = phase == 0 ? 2.0f * x : 0.0f;
            const float u = convolve (s.up, s.upPos);
            s.upPos = (s.upPos + 1) % kTaps;

            s.down[(std::size_t) s.downPos] = shaper (u);
            // Decimate on the even 2x samples: they line up with the base
            // rate, so the total delay is a whole number of base samples.
            if (phase == 0)
                out = convolve (s.down, s.downPos);
            s.downPos = (s.downPos + 1) % kTaps;
        }
        return out;
    }

private:
    struct State
    {
        std::array<float, kTaps> up {}, down {};
        int upPos = 0, downPos = 0;
    };

    float convolve (const std::array<float, kTaps>& ring, int newest) const noexcept
    {
        float sum = 0.0f;
        int idx = newest;
        for (int k = 0; k < kTaps; ++k)
        {
            sum += h[(std::size_t) k] * ring[(std::size_t) idx];
            idx = idx == 0 ? kTaps - 1 : idx - 1;
        }
        return sum;
    }

    std::array<float, kTaps> h {};
    std::array<State, kNumChannels> state {};
};

} // namespace mod8
