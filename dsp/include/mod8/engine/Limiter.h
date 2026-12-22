#pragma once

#include "mod8/core/AudioBlock.h"
#include "mod8/core/DelayLine.h"

#include <array>
#include <vector>

namespace mod8
{

// Stereo-linked brickwall limiter.
//
// With lookahead L > 0 (Quality mode) the gain is a sliding minimum over
// L+1 samples, then release smoothing, then an L-sample moving average,
// applied to audio delayed by L. This guarantees no sample exceeds the
// threshold while keeping the gain curve smooth.
// With L = 0 (Live mode) the gain reacts instantly (still never overshoots,
// but can distort on hard transients).
// When disabled it still delays by L so the reported latency never changes.
class Limiter
{
public:
    void prepare (double sampleRate, int lookaheadSamples);
    int getLatency() const noexcept { return lookahead; }
    void reset() noexcept;

    void process (const StereoBlock& io, bool enabled, float thresholdDb, float releaseMs) noexcept;

private:
    void processChunk (const StereoBlock& io, bool enabled, float thresholdDb, float releaseMs) noexcept;

    double sampleRate = 48000.0;
    int lookahead = 0;
    StereoDelay audioDelay;

    // Sliding-minimum monotonic deque (ring buffer, no allocation).
    std::vector<float> dqValue;
    std::vector<int64_t> dqIndex;
    int dqHead = 0, dqTail = 0, dqMask = 0;

    // Moving-average ring.
    std::vector<double> avgRing;
    int avgPos = 0;
    double avgSum = 0.0;

    std::array<float, kMaxBlockSize> gainScratch {};

    double envelope = 1.0;
    int64_t sampleIndex = 0;
};

} // namespace mod8
