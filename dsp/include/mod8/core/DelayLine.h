#pragma once

#include "mod8/core/AudioBlock.h"

#include <vector>

namespace mod8
{

// Fixed integer delay for a stereo signal (latency alignment).
class StereoDelay
{
public:
    void prepare (int maxDelaySamples)
    {
        size = 1;
        while (size < maxDelaySamples + kMaxBlockSize + 1)
            size <<= 1;
        for (auto& b : buf)
            b.assign ((size_t) size, 0.0f);
        writePos = 0;
        delay = 0;
    }

    void setDelay (int samples) noexcept { delay = samples; }
    int getDelay() const noexcept { return delay; }

    void reset() noexcept
    {
        for (auto& b : buf)
            std::fill (b.begin(), b.end(), 0.0f);
    }

    // In-place delay.
    void process (const StereoBlock& io) noexcept
    {
        if (delay <= 0)
            return;
        const int m = size - 1;
        for (int c = 0; c < kNumChannels; ++c)
        {
            float* d = buf[(size_t) c].data();
            int w = writePos;
            for (int i = 0; i < io.numSamples; ++i)
            {
                d[w] = io.ch[c][i];
                io.ch[c][i] = d[(w - delay) & m];
                w = (w + 1) & m;
            }
        }
        writePos = (writePos + io.numSamples) & m;
    }

private:
    std::vector<float> buf[kNumChannels];
    int size = 1, writePos = 0, delay = 0;
};

} // namespace mod8
