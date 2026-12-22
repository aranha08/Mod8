#pragma once

// Small reusable DSP blocks for effects.

#include "mod8/core/SincInterpolator.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mod8::fx
{

// Delay (samples) of a one-pole low-pass y = v + a (y - v) at `freq`. Tuned
// feedback loops subtract it from their delay, or damping makes them flat.
inline double onePoleDelay (double a, double freq, double sampleRate) noexcept
{
    const double w = 2.0 * 3.14159265358979323846 * freq / sampleRate;
    return w > 0.0 ? std::atan2 (a * std::sin (w), 1.0 - a * std::cos (w)) / w : 0.0;
}

// Mono ring buffer with integer, Hermite and windowed-sinc reads.
// Delays are measured from the most recently written sample (delay 0 = it).
class RingBuffer
{
public:
    void allocate (int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 64)
            size <<= 1;
        data.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writeIndex = 0;
    }

    void clear() noexcept
    {
        std::fill (data.begin(), data.end(), 0.0f);
        writeIndex = 0;
    }

    void push (float x) noexcept
    {
        data[(size_t) (writeIndex & mask)] = std::abs (x) < 1e-30f ? 0.0f : x;
        ++writeIndex;
    }

    float at (int64_t delay) const noexcept { return data[(size_t) ((writeIndex - 1 - delay) & mask)]; }

    float readHermite (double delay) const noexcept
    {
        const double pos = (double) (writeIndex - 1) - delay;
        const double ip = std::floor (pos);
        const float t = (float) (pos - ip);
        const auto i0 = (int64_t) ip;
        const float xm1 = data[(size_t) ((i0 - 1) & mask)];
        const float x0 = data[(size_t) (i0 & mask)];
        const float x1 = data[(size_t) ((i0 + 1) & mask)];
        const float x2 = data[(size_t) ((i0 + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    // Windowed-sinc read. Delay must be >= taps/2 (the kernel never reads
    // samples that were not written yet); smaller delays are clamped.
    float readSinc (const SincInterpolator& sinc, double delay, int band = 0) const noexcept
    {
        delay = std::max (delay, (double) sinc.getHalfTaps());
        const double pos = (double) (writeIndex - 1) - delay;
        const double ip = std::floor (pos);
        const double frac = pos - ip;
        if (frac < 1e-9 && band == 0)
            return data[(size_t) (((int64_t) ip) & mask)];
        return sinc.interpolate ([this] (int64_t i) { return data[(size_t) (i & mask)]; }, (int64_t) ip, frac, band);
    }

private:
    std::vector<float> data;
    int64_t mask = 0, writeIndex = 0;
};

// Delay-line pitch shifter: two read heads sweeping through a window,
// crossfaded with complementary sin^2 gains. Reads a RingBuffer that the
// owner writes. Adds windowSamples/2 of average delay, which the owner
// subtracts from its own delay when it can.
class PitchHeads
{
public:
    void setWindow (double samples) noexcept { window = std::max (64.0, samples); }
    double getWindow() const noexcept { return window; }
    void reset() noexcept { phase = 0.0; }

    // `baseDelay` is the delay at offset 0 of the window.
    float read (const RingBuffer& buf, const SincInterpolator& sinc, double baseDelay, double ratio) noexcept
    {
        const double p2 = phase + 0.5 >= 1.0 ? phase - 0.5 : phase + 0.5;
        const float g1 = (float) std::pow (std::sin (3.14159265358979323846 * phase), 2.0);
        const float g2 = 1.0f - g1;
        const int band = SincInterpolator::bandForSpeed (ratio);
        float y = 0.0f;
        if (g1 > 1e-6f)
            y += g1 * buf.readSinc (sinc, baseDelay + phase * window, band);
        if (g2 > 1e-6f)
            y += g2 * buf.readSinc (sinc, baseDelay + p2 * window, band);

        // ratio > 1: delay shrinks (heads catch up) -> higher pitch.
        phase -= (ratio - 1.0) / window;
        phase -= std::floor (phase);
        return y;
    }

private:
    double window = 2400.0, phase = 0.0;
};

} // namespace mod8::fx
