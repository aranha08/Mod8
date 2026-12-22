#pragma once

#include "mod8/core/NoteValue.h"
#include "mod8/core/Transport.h"

#include <cmath>
#include <cstdint>

namespace mod8
{

// Quantises start/stop requests to the host grid.
struct KeySync
{
    // Samples from `sampleOffset` (inside the current block) to the next grid
    // line at or after it. Returns 0 if Key Sync is off, the transport is
    // stopped, or the position is already on a grid line.
    static int64_t samplesToNextGrid (const TransportInfo& t, NoteValue division, int sampleOffset) noexcept
    {
        if (division.isOff() || ! t.isPlaying)
            return 0;

        const double grid = division.quarters (t);
        if (grid <= 0.0)
            return 0;

        const double ppq = t.ppqAt (sampleOffset);
        const double cycles = ppq / grid;
        const double nextLine = std::ceil (cycles - 1e-9) * grid;
        const double quartersAway = nextLine - ppq;
        const double samples = quartersAway * t.samplesPerQuarter();
        // Snap anything within half a sample to "now".
        return samples < 0.5 ? 0 : (int64_t) std::llround (samples);
    }

    // True if a grid line falls inside the next `numSamples` samples from
    // the transport position (start included, end excluded). Consecutive
    // blocks never miss a line, also when it falls between two samples.
    static bool gridLineWithin (const TransportInfo& t, NoteValue division, int numSamples) noexcept
    {
        if (division.isOff() || ! t.isPlaying)
            return true;
        const double grid = division.quarters (t);
        if (grid <= 0.0)
            return true;
        const double nextLine = std::ceil (t.ppqAtBlockStart / grid - 1e-9) * grid;
        return nextLine < t.ppqAt (numSamples);
    }
};

} // namespace mod8
