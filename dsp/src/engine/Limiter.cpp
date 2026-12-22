#include "mod8/engine/Limiter.h"

#include <algorithm>
#include <cmath>

namespace mod8
{

void Limiter::prepare (double sr, int lookaheadSamples)
{
    sampleRate = sr;
    lookahead = std::max (0, lookaheadSamples);
    audioDelay.prepare (lookahead);
    audioDelay.setDelay (lookahead);

    int size = 1;
    while (size < lookahead + 2)
        size <<= 1;
    dqValue.assign ((size_t) size, 1.0f);
    dqIndex.assign ((size_t) size, 0);
    dqMask = size - 1;

    avgRing.assign ((size_t) std::max (1, lookahead), 1.0);
    reset();
}

void Limiter::reset() noexcept
{
    audioDelay.reset();
    dqHead = dqTail = 0;
    std::fill (avgRing.begin(), avgRing.end(), 1.0);
    avgSum = (double) avgRing.size();
    avgPos = 0;
    envelope = 1.0;
    sampleIndex = 0;
}

void Limiter::process (const StereoBlock& block, bool enabled, float thresholdDb, float releaseMs) noexcept
{
    for (int start = 0; start < block.numSamples; start += kMaxBlockSize)
        processChunk (block.subBlock (start, std::min (kMaxBlockSize, block.numSamples - start)),
                      enabled, thresholdDb, releaseMs);
}

void Limiter::processChunk (const StereoBlock& io, bool enabled, float thresholdDb, float releaseMs) noexcept
{
    const int n = io.numSamples;
    const double threshold = std::pow (10.0, std::min (thresholdDb, 0.0f) / 20.0);
    const double releaseCoef = std::exp (-1.0 / (sampleRate * std::max (1.0f, releaseMs) * 0.001));

    for (int i = 0; i < n; ++i)
    {
        const double peak = std::max (std::abs ((double) io.ch[0][i]), std::abs ((double) io.ch[1][i]));
        const float required = (float) (peak > threshold ? threshold / peak : 1.0);

        // Sliding minimum over the last lookahead + 1 samples.
        while (dqHead != dqTail && dqValue[(size_t) ((dqTail - 1) & dqMask)] >= required)
            dqTail = (dqTail - 1) & dqMask;
        dqValue[(size_t) dqTail] = required;
        dqIndex[(size_t) dqTail] = sampleIndex;
        dqTail = (dqTail + 1) & dqMask;
        while (dqIndex[(size_t) dqHead] < sampleIndex - lookahead)
            dqHead = (dqHead + 1) & dqMask;
        const double windowMin = dqValue[(size_t) dqHead];

        // Instant attack (the window already looks ahead), smooth release.
        envelope = windowMin < envelope ? windowMin : windowMin + releaseCoef * (envelope - windowMin);

        double gain = envelope;
        if (lookahead > 0)
        {
            avgSum += envelope - avgRing[(size_t) avgPos];
            avgRing[(size_t) avgPos] = envelope;
            avgPos = (avgPos + 1) % lookahead;
            gain = avgSum / lookahead;
        }

        // Gain computed at time n applies to the input from time n - L,
        // which is what the audio delay below produces at index i.
        gainScratch[(size_t) i] = (float) gain;
        ++sampleIndex;
    }

    audioDelay.process (io);

    if (! enabled)
        return;

    for (int i = 0; i < n; ++i)
    {
        const float g = std::min (gainScratch[(size_t) i], 1.0f);
        for (int c = 0; c < kNumChannels; ++c)
        {
            float y = io.ch[c][i] * g;
            // Guard against float rounding at the threshold.
            y = std::clamp (y, (float) -threshold, (float) threshold);
            io.ch[c][i] = y;
        }
    }
}

} // namespace mod8
