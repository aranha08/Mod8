#pragma once

#include <cstdint>
#include <vector>

namespace mod8
{

// Kaiser-windowed sinc interpolator with precomputed polyphase tables.
//
// Several anti-alias bands are provided: when audio is read faster than
// real time (pitch up) the kernel cutoff must drop, or the result aliases.
// Band 0 is for speeds up to ~1.1x, band 1 up to ~2.2x, band 2 above that.
class SincInterpolator
{
public:
    static constexpr int kNumPhases = 512;
    static constexpr int kNumBands = 3;

    // numTaps must be even. Quality mode uses 32, Live mode 16.
    void prepare (int numTaps);

    int getNumTaps() const noexcept { return taps; }
    int getHalfTaps() const noexcept { return taps / 2; }

    static int bandForSpeed (double absSpeed) noexcept
    {
        if (absSpeed <= 1.1) return 0;
        if (absSpeed <= 2.2) return 1;
        return 2;
    }

    // Reads at integer index `idx` plus fraction `frac` in [0, 1).
    // `get(i)` must return the sample at absolute index i.
    // Uses samples idx - (taps/2 - 1) ... idx + taps/2.
    template <typename Getter>
    float interpolate (const Getter& get, int64_t idx, double frac, int band) const noexcept
    {
        const double phasePos = frac * kNumPhases;
        int phase = (int) phasePos;
        if (phase >= kNumPhases)
            phase = kNumPhases - 1;
        const float mix = (float) (phasePos - phase);

        const float* rowA = table.data() + ((size_t) band * (kNumPhases + 1) + (size_t) phase) * (size_t) taps;
        const float* rowB = rowA + taps;

        const int64_t first = idx - (taps / 2 - 1);
        float sumA = 0.0f, sumB = 0.0f;
        for (int k = 0; k < taps; ++k)
        {
            const float s = get (first + k);
            sumA += rowA[k] * s;
            sumB += rowB[k] * s;
        }
        return sumA + mix * (sumB - sumA);
    }

private:
    int taps = 0;
    std::vector<float> table; // [band][phase 0..kNumPhases][tap]
};

} // namespace mod8
