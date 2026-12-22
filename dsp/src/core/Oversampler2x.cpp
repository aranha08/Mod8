#include "mod8/core/Oversampler2x.h"

#include <algorithm>
#include <cmath>

namespace mod8
{

namespace
{
double besselI0 (double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 64; ++k)
    {
        term *= (x * 0.5 / k) * (x * 0.5 / k);
        sum += term;
        if (term < sum * 1e-17)
            break;
    }
    return sum;
}
} // namespace

Oversampler2x::Oversampler2x()
{
    const double fc = 0.23; // cycles per sample at the 2x rate (just below 0.25)
    const double beta = 8.0;
    const double mid = (kTaps - 1) / 2.0;
    double sum = 0.0;
    double tmp[kTaps];
    for (int k = 0; k < kTaps; ++k)
    {
        const double t = k - mid;
        const double sinc = t == 0.0 ? 1.0 : std::sin (2.0 * 3.14159265358979323846 * fc * t) / (3.14159265358979323846 * t) / (2.0 * fc);
        const double r = t / mid;
        const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
        tmp[k] = sinc * w;
        sum += tmp[k];
    }
    for (int k = 0; k < kTaps; ++k)
        h[(size_t) k] = (float) (tmp[k] / sum);
}

void Oversampler2x::reset() noexcept
{
    for (auto& s : state)
        s = State {};
}

} // namespace mod8
