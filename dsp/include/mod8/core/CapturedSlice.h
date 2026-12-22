#pragma once

#include "mod8/core/HistoryBuffer.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace mod8
{

// A frozen copy of a region of the history buffer.
//
// Copying a long region (up to 8 bars) in one block would spike the CPU, so
// capture() only records the region and service() copies it in chunks,
// oldest audio first (the oldest is overwritten first). Until a sample has
// been copied it is read straight from the history buffer, where it is still
// guaranteed to exist, so the slice is usable immediately.
class CapturedSlice
{
public:
    // Allocate storage for the longest slice this owner will ever capture.
    void allocate (int64_t maxLengthSamples);

    // Freeze [startIndex, startIndex + length) of the history buffer.
    // Length is clamped to the allocated size. Real-time safe.
    void capture (const HistoryBuffer& history, int64_t startIndex, int64_t length) noexcept;

    // Copy up to `maxSamples` more frames from the history buffer.
    void service (const HistoryBuffer& history, int maxSamples = 16384) noexcept;

    void release() noexcept { length = 0; copied = 0; source = nullptr; }

    bool isEmpty() const noexcept { return length <= 0; }
    int64_t getLength() const noexcept { return length; }
    bool isFullyCopied() const noexcept { return copied >= length; }
    int64_t getStartIndex() const noexcept { return start; }

    // Frames of the slice that exist so far (recorded, copied or not).
    int64_t availableLength() const noexcept
    {
        if (source == nullptr)
            return 0;
        return std::clamp<int64_t> (source->newestIndex() - start + 1, copied, length);
    }

    // Sample i of the slice (0 outside [0, length)).
    float sample (int ch, int64_t i) const noexcept
    {
        if (i < 0 || i >= length)
            return 0.0f;
        if (i < copied)
            return store[(size_t) ch][(size_t) i];
        return source != nullptr ? source->raw (ch, start + i) : 0.0f;
    }

    // Sample with wrap-around, for looping playback.
    float sampleWrapped (int ch, int64_t i) const noexcept
    {
        if (length <= 0)
            return 0.0f;
        i %= length;
        if (i < 0)
            i += length;
        return sample (ch, i);
    }

    // Windowed-sinc read at a fractional position inside the slice.
    float readInterpolated (const SincInterpolator& sinc, int ch, double pos, int band, bool wrap) const noexcept;

private:
    std::vector<float> store[kNumChannels];
    const HistoryBuffer* source = nullptr;
    int64_t start = 0, length = 0, copied = 0, maxLength = 0;
};

} // namespace mod8
