#pragma once

#include "mod8/core/CapturedSlice.h"
#include "mod8/core/SincInterpolator.h"

namespace mod8::fx
{

// Shared engine of the stutter and looper effects.
//
// start() captures the history buffer from a given index ("now") onwards;
// the first repeat therefore plays the live input, later repeats replay the
// captured slice. Each repeat has its own length, speed (pitch), direction,
// pan, gate and gain, chosen by the owning effect when needsRepeat() says so.
//
// Restarting a repeat early (rate change on a grid step) never clicks: the
// old voice fades out over ~1 ms while the new one fades in. A new capture
// (retrigger) overwrites the slice, so there the last millisecond of the old
// repeat is rendered first and faded out from its own small buffer.
class SliceRepeater
{
public:
    struct Repeat
    {
        double length = 1000.0; // output samples until the next repeat
        double speed = 1.0;     // playback speed (pitch), > 0
        bool reverse = false;
        float pan = 0.0f;       // -1..1
        float gateWidth = 1.0f; // 0..1 of the repeat length is audible
        float gateTail = 0.3f;  // release as fraction of the silent part
        float gain = 1.0f;
    };

    void prepare (double sampleRate, double maxSliceSeconds);
    void reset() noexcept;

    void start (const HistoryBuffer& history, int64_t startIndex) noexcept;
    bool isRunning() const noexcept { return running; }

    // Call once per block so long slices get copied out of the history.
    void service (const HistoryBuffer& history) noexcept { slice.service (history); }

    bool needsRepeat() const noexcept { return ! voices[0].active || voices[0].phase >= voices[0].rep.length; }
    // Starts the next repeat. If the current one has not finished it is
    // faded out (de-click).
    void beginRepeat (const Repeat& r) noexcept;
    int repeatCount() const noexcept { return count; }

    // Renders one stereo sample.
    void tick (const SincInterpolator& sinc, float& outL, float& outR) noexcept;

private:
    struct Voice
    {
        bool active = false;
        Repeat rep;
        double phase = 0.0;    // output samples since repeat start
        bool live = false;     // first repeat: plays the input as it arrives
        float gl = 1.0f, gr = 1.0f;
        int fadeOut = -1;      // >= 0 while releasing
        float liveFrom = 1.0f; // live repeat: level it fades in from (1 = no fade)
    };

    float envelope (const Voice& v) const noexcept;
    void render (const SincInterpolator& sinc, Voice& v, float& l, float& r) noexcept;

    double sampleRate = 48000.0;
    int declick = 48;
    CapturedSlice slice;
    Voice voices[2]; // [0] current, [1] releasing
    std::vector<float> tail[2]; // old repeat fading out after a new capture
    int tailPos = 0;
    float nextLiveFrom = 1.0f;
    int count = 0;
    bool running = false;
};

} // namespace mod8::fx
