#include "mod8/engine/AutoGain.h"

#include <algorithm>
#include <cmath>

namespace mod8
{

void AutoGain::Meter::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        shelf[c].reset();
        highPass[c].reset();
    }
    meanSquare = 0.0;
}

double AutoGain::Meter::process (float l, float r, double coef) noexcept
{
    const double kl = highPass[0].process (shelf[0].process (l));
    const double kr = highPass[1].process (shelf[1].process (r));
    // BS.1770 sums channel powers.
    const double power = kl * kl + kr * kr;
    meanSquare = power + coef * (meanSquare - power);
    return meanSquare;
}

void AutoGain::prepare (double sr)
{
    sampleRate = sr;
    for (auto* m : { &inMeter, &outMeter })
    {
        for (int c = 0; c < 2; ++c)
        {
            m->shelf[c] = Biquad::kWeightingShelf (sr);
            m->highPass[c] = Biquad::kWeightingHighPass (sr);
        }
    }
    reset();
}

void AutoGain::reset() noexcept
{
    inMeter.reset();
    outMeter.reset();
    gainLinear = 1.0;
    currentGainDb = 0.0f;
}

void AutoGain::process (const StereoBlock& io, const StereoBlock& reference, const Settings& s) noexcept
{
    const int n = io.numSamples;
    const double tau = std::max (10.0f, s.responseMs) * 0.001;
    const double meterCoef = std::exp (-1.0 / (sampleRate * tau));
    // The applied gain follows the measured target a bit slower than the
    // meters, so it never flutters on individual beats.
    const double gainCoef = std::exp (-1.0 / (sampleRate * tau * 0.5));
    // BS.1770 loudness = -0.691 + 10 log10(sum of K-weighted powers).
    const double gatePower = std::pow (10.0, (s.gateDb + 0.691) / 10.0);
    const double maxBoost = std::pow (10.0, std::max (0.0f, s.maxBoostDb) / 20.0);
    const double maxCut = std::pow (10.0, -std::max (0.0f, s.maxCutDb) / 20.0);
    const double amount = std::clamp (s.amount, 0.0f, 1.0f);

    for (int i = 0; i < n; ++i)
    {
        // Meters always run, so switching AGC on is immediately accurate.
        const double inMs = inMeter.process (reference.ch[0][i], reference.ch[1][i], meterCoef);
        const double outMs = outMeter.process (io.ch[0][i], io.ch[1][i], meterCoef);

        double target = gainLinear; // frozen unless both signals are measurable
        if (! s.enabled)
            target = 1.0;
        else if (inMs > gatePower && outMs > gatePower * 1.0e-3)
        {
            const double full = std::sqrt (inMs / outMs);
            target = std::clamp (std::pow (full, amount), maxCut, maxBoost);
        }

        gainLinear = target + gainCoef * (gainLinear - target);
        const float g = (float) gainLinear;
        io.ch[0][i] *= g;
        io.ch[1][i] *= g;
    }

    currentGainDb = (float) (20.0 * std::log10 (std::max (gainLinear, 1.0e-9)));
}

} // namespace mod8
