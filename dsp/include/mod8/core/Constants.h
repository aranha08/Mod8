#pragma once

#include <cstdint>

namespace mod8
{

inline constexpr int kNumSlots = 8;
inline constexpr int kNumChannels = 2;
inline constexpr int kNumMorphSnapshots = 16;
inline constexpr int kMaxParamsPerEffect = 24;

// Host blocks larger than this are split by the engine.
inline constexpr int kMaxBlockSize = 2048;

// Parameters are smoothed and re-evaluated every kControlInterval samples.
inline constexpr int kControlInterval = 32;

// History buffer is sized for kMaxHistoryBars bars of up to
// kMaxQuarterNotesPerBar quarter notes at kMinTempoBpm.
inline constexpr int kMaxHistoryBars = 8;
inline constexpr double kMaxQuarterNotesPerBar = 6.0;
inline constexpr double kMinTempoBpm = 40.0;

// Quality-mode latency budget per slot, at 48 kHz (scaled with sample rate).
inline constexpr int kQualitySlotLatencyAt48k = 32;
// Quality-mode limiter lookahead in milliseconds.
inline constexpr double kQualityLimiterLookaheadMs = 1.5;

// Routing changes: chain -> dry, switch, dry -> chain (each way).
inline constexpr double kRoutingFadeSeconds = 0.010;
// Solo on/off fade per slot.
inline constexpr double kSoloFadeSeconds = 0.010;

enum class QualityMode
{
    Live,     // zero latency
    Quality   // fixed, host-reported latency
};

} // namespace mod8
