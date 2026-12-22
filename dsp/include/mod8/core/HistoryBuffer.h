#pragma once

#include "mod8/core/AudioBlock.h"
#include "mod8/core/Constants.h"
#include "mod8/core/SincInterpolator.h"
#include "mod8/core/Transport.h"

#include <cstdint>
#include <vector>

namespace mod8
{

// The one global, always-recording buffer of the plugin input.
//
// Positions are absolute sample indices since prepare() (int64, never wraps
// in practice). The engine writes each block BEFORE the effects run, so the
// newest readable sample is `newestIndex()`.
//
// clear() is O(1): it only moves the "valid start". Audio before that point
// is still physically present until overwritten, so captured slices that
// were taken before a clear keep playing out (spec: let effects finish).
class HistoryBuffer
{
public:
    // maxSeconds <= 0: the global size (8 bars of 6/4 at 40 BPM).
    void prepare (double sampleRate, QualityMode mode, double maxSeconds = 0.0);

    void write (const StereoBlock& input) noexcept;
    void clear() noexcept { validStart = writeIndex; }

    // Number of buffer bars the user selected (1, 2, 4, 8).
    void setLengthBars (int bars) noexcept { lengthBars = bars; }
    int getLengthBars() const noexcept { return lengthBars; }

    // User-selected buffer length in samples for the current tempo, limited
    // by physical capacity.
    int64_t lengthSamples (const TransportInfo& t) const noexcept;

    int64_t newestIndex() const noexcept { return writeIndex - 1; }
    int64_t nextWriteIndex() const noexcept { return writeIndex; }
    int64_t oldestValidIndex() const noexcept;
    int64_t capacity() const noexcept { return usableCapacity; }

    // True if every sample in [start, start + length) has been recorded
    // since the last clear and is still inside the buffer.
    bool hasRecorded (int64_t start, int64_t length) const noexcept
    {
        return length >= 0 && start >= oldestValidIndex() && start + length - 1 <= newestIndex();
    }

    // Raw sample access. Returns 0 outside the physically stored range.
    // Ignores clear(): used by captured slices.
    float raw (int ch, int64_t index) const noexcept
    {
        if (index > newestIndex() || index < writeIndex - usableCapacity || index < 0)
            return 0.0f;
        return data[(size_t) ch][(size_t) (index & mask)];
    }

    // Like raw(), but also returns 0 for audio from before the last clear().
    float valid (int ch, int64_t index) const noexcept
    {
        return index < validStart ? 0.0f : raw (ch, index);
    }

    // Windowed-sinc read at a fractional absolute position. Positions too
    // close to the write head are clamped so the kernel never reads the
    // future (costs at most taps/2 samples of lag, only for fractional
    // reads within that distance of "now").
    float readInterpolated (int ch, double position, int band, bool ignoreClear = false) const noexcept;

    const SincInterpolator& interpolator() const noexcept { return sinc; }

private:
    std::vector<float> data[kNumChannels];
    int64_t mask = 0;
    int64_t usableCapacity = 0;
    int64_t writeIndex = 0;
    int64_t validStart = 0;
    int lengthBars = 2;
    SincInterpolator sinc;
};

} // namespace mod8
