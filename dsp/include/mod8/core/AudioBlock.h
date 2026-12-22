#pragma once

#include "mod8/core/Constants.h"

#include <algorithm>
#include <cstring>

namespace mod8
{

// Non-owning view of a stereo block.
struct StereoBlock
{
    float* ch[kNumChannels] = { nullptr, nullptr };
    int numSamples = 0;

    StereoBlock subBlock (int start, int length) const noexcept
    {
        StereoBlock b;
        b.ch[0] = ch[0] + start;
        b.ch[1] = ch[1] + start;
        b.numSamples = length;
        return b;
    }

    void clear() const noexcept
    {
        for (int c = 0; c < kNumChannels; ++c)
            std::memset (ch[c], 0, sizeof (float) * (size_t) numSamples);
    }

    void copyFrom (const StereoBlock& other) const noexcept
    {
        for (int c = 0; c < kNumChannels; ++c)
            std::memcpy (ch[c], other.ch[c], sizeof (float) * (size_t) numSamples);
    }

    void add (const StereoBlock& other) const noexcept
    {
        for (int c = 0; c < kNumChannels; ++c)
            for (int i = 0; i < numSamples; ++i)
                ch[c][i] += other.ch[c][i];
    }
};

// Owning stereo scratch buffer, allocated in prepare() only.
class StereoBuffer
{
public:
    void allocate (int maxSamples)
    {
        size = std::max (maxSamples, 1);
        for (auto& d : data)
        {
            delete[] d;
            d = new float[(size_t) size]();
        }
    }

    ~StereoBuffer()
    {
        for (auto* d : data)
            delete[] d;
    }

    StereoBuffer() = default;
    StereoBuffer (const StereoBuffer&) = delete;
    StereoBuffer& operator= (const StereoBuffer&) = delete;

    StereoBlock block (int numSamples) const noexcept
    {
        StereoBlock b;
        b.ch[0] = data[0];
        b.ch[1] = data[1];
        b.numSamples = std::min (numSamples, size);
        return b;
    }

    int capacity() const noexcept { return size; }

private:
    float* data[kNumChannels] = { nullptr, nullptr };
    int size = 0;
};

} // namespace mod8
