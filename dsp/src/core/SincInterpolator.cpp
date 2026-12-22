#include "mod8/core/SincInterpolator.h"

#include <cmath>

namespace mod8
{

namespace
{
double besselI0 (double x)
{
    double sum = 1.0, term = 1.0;
    const double halfX = x * 0.5;
    for (int k = 1; k < 64; ++k)
    {
        term *= (halfX / k) * (halfX / k);
        sum += term;
        if (term < sum * 1e-17)
            break;
    }
    return sum;
}

double sinc (double x)
{
    if (std::abs (x) < 1e-12)
        return 1.0;
    const double px = 3.14159265358979323846 * x;
    return std::sin (px) / px;
}
} // namespace

void SincInterpolator::prepare (int numTaps)
{
    taps = numTaps < 4 ? 4 : (numTaps & ~1);
    table.assign ((size_t) kNumBands * (kNumPhases + 1) * (size_t) taps, 0.0f);

    const double cutoffs[kNumBands] = { 0.97, 0.45, 0.22 };
    const double beta = taps >= 32 ? 9.0 : 7.0;
    const double halfLen = taps / 2.0;
    const double i0Beta = besselI0 (beta);

    for (int band = 0; band < kNumBands; ++band)
    {
        const double fc = cutoffs[band];
        for (int p = 0; p <= kNumPhases; ++p)
        {
            const double frac = (double) p / kNumPhases;
            float* row = table.data() + ((size_t) band * (kNumPhases + 1) + (size_t) p) * (size_t) taps;
            double sum = 0.0;
            for (int k = 0; k < taps; ++k)
            {
                // Tap k reads sample at offset o = k - (taps/2 - 1) from idx.
                const double t = (double) (k - (taps / 2 - 1)) - frac;
                const double r = t / halfLen;
                double w = 0.0;
                if (std::abs (r) <= 1.0)
                    w = besselI0 (beta * std::sqrt (1.0 - r * r)) / i0Beta;
                const double h = fc * sinc (fc * t) * w;
                row[k] = (float) h;
                sum += h;
            }
            // Normalise DC gain of every phase to exactly 1.
            for (int k = 0; k < taps; ++k)
                row[k] = (float) (row[k] / sum);
        }
    }
}

} // namespace mod8
