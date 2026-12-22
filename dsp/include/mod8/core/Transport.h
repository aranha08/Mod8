#pragma once

#include <cmath>

namespace mod8
{

// Host transport snapshot at the start of a block.
struct TransportInfo
{
    bool isPlaying = false;
    double bpm = 120.0;
    double ppqAtBlockStart = 0.0;   // position in quarter notes
    int timeSigNumerator = 4;
    int timeSigDenominator = 4;
    double sampleRate = 48000.0;
    // Global song key (set by the engine from EngineSettings).
    int keyRoot = 0;   // 0 = C .. 11 = B
    int keyScale = 1;  // ScaleType, default Major

    double samplesPerQuarter() const noexcept { return sampleRate * 60.0 / safeBpm(); }
    double quartersPerSample() const noexcept { return safeBpm() / (60.0 * sampleRate); }
    double quarterNotesPerBar() const noexcept
    {
        const int den = timeSigDenominator > 0 ? timeSigDenominator : 4;
        const int num = timeSigNumerator > 0 ? timeSigNumerator : 4;
        return num * 4.0 / den;
    }
    double ppqAt (int sampleOffset) const noexcept { return ppqAtBlockStart + sampleOffset * quartersPerSample(); }
    double safeBpm() const noexcept { return bpm > 1.0 ? bpm : 120.0; }

    // Transport for a sub-block starting `offset` samples later.
    TransportInfo advanced (int offset) const noexcept
    {
        TransportInfo t = *this;
        if (isPlaying)
            t.ppqAtBlockStart = ppqAt (offset);
        return t;
    }
};

} // namespace mod8
