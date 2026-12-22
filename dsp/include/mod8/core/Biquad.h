#pragma once

#include <algorithm>
#include <cmath>

namespace mod8
{

// Direct-form-I biquad with 64-bit coefficients and state.
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;

    void reset() noexcept { x1 = x2 = y1 = y2 = 0.0; }

    double process (double x) noexcept
    {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        // Flush denormals.
        y1 = std::abs (y) < 1.0e-30 ? 0.0 : y;
        return y1;
    }

    // RBJ cookbook low-pass / high-pass (q = 0.7071 for Butterworth).
    static Biquad lowPass (double sampleRate, double freq, double q = 0.7071067811865476) noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * std::min (freq, sampleRate * 0.49) / sampleRate;
        const double alpha = std::sin (w) / (2.0 * q), c = std::cos (w), a0 = 1.0 + alpha;
        Biquad f;
        f.b0 = (1.0 - c) * 0.5 / a0;
        f.b1 = (1.0 - c) / a0;
        f.b2 = f.b0;
        f.a1 = -2.0 * c / a0;
        f.a2 = (1.0 - alpha) / a0;
        return f;
    }

    static Biquad highPass (double sampleRate, double freq, double q = 0.7071067811865476) noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * std::min (freq, sampleRate * 0.49) / sampleRate;
        const double alpha = std::sin (w) / (2.0 * q), c = std::cos (w), a0 = 1.0 + alpha;
        Biquad f;
        f.b0 = (1.0 + c) * 0.5 / a0;
        f.b1 = -(1.0 + c) / a0;
        f.b2 = f.b0;
        f.a1 = -2.0 * c / a0;
        f.a2 = (1.0 - alpha) / a0;
        return f;
    }

    // Replace coefficients, keep state (for smooth parameter changes).
    void setCoefficients (const Biquad& o) noexcept
    {
        b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2;
    }

    // ITU-R BS.1770 K-weighting, stage 1 (high shelf), any sample rate.
    static Biquad kWeightingShelf (double sampleRate) noexcept
    {
        const double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
        const double k = std::tan (3.14159265358979323846 * f0 / sampleRate);
        const double vh = std::pow (10.0, gainDb / 20.0);
        const double vb = std::pow (vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        Biquad f;
        f.b0 = (vh + vb * k / q + k * k) / a0;
        f.b1 = 2.0 * (k * k - vh) / a0;
        f.b2 = (vh - vb * k / q + k * k) / a0;
        f.a1 = 2.0 * (k * k - 1.0) / a0;
        f.a2 = (1.0 - k / q + k * k) / a0;
        return f;
    }

    // ITU-R BS.1770 K-weighting, stage 2 (RLB high-pass), any sample rate.
    static Biquad kWeightingHighPass (double sampleRate) noexcept
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan (3.14159265358979323846 * f0 / sampleRate);
        const double a0 = 1.0 + k / q + k * k;
        Biquad f;
        f.b0 = 1.0;
        f.b1 = -2.0;
        f.b2 = 1.0;
        f.a1 = 2.0 * (k * k - 1.0) / a0;
        f.a2 = (1.0 - k / q + k * k) / a0;
        return f;
    }
};

} // namespace mod8
