#pragma once

#include "mod8/core/Effect.h"
#include "mod8/effects/BufferSource.h"

namespace mod8::fx
{

// Tape stop / vinyl (one effect, Turnado Vinylizer style). Modes:
//  - Stop:    playback slows from normal speed to a full stop over Time
//  - Spin Up: starts stopped and speeds up to normal over Time, then hands
//             back to the live input
//  - Scratch: back-and-forth record motion, one stroke per Time
// Interval repeats the gesture on the grid (Once = only at switch-on).
// Down/Up curves bend the slow-down and speed-up (log .. linear .. exp).
// Reads the history buffer with windowed-sinc interpolation.
class TapeStopEffect final : public Effect
{
public:
    enum Param
    {
        Time, Source, Mode, Interval, DownCurve, UpCurve, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.tapestop"; }
    const char* displayName() const noexcept override { return "Tape Stop / Vinyl"; }
    std::span<const ParamDesc> params() const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext&) noexcept override { pending = true; }
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    bool usesActivationThreshold() const noexcept override { return true; }
    bool readsHistory() const noexcept override { return true; }

private:
    BufferSource source;
    bool pending = false, running = false;
    double position = 0.0;   // absolute history index being played
    double elapsed = 0.0;    // samples since switch-on
    double cycleStart = 0.0; // elapsed at the start of the current gesture
    double anchor = 0.0;     // scratch: history index the strokes swing from
    bool firstCycle = true;
};

} // namespace mod8::fx
