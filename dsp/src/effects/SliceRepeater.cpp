#include "mod8/effects/SliceRepeater.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

void SliceRepeater::prepare (double sr, double maxSliceSeconds)
{
    sampleRate = sr;
    declick = std::max (8, (int) std::lround (sr * 0.001));
    slice.allocate ((int64_t) std::ceil (maxSliceSeconds * sr) + 64);
    for (auto& t : tail)
        t.assign ((size_t) declick, 0.0f);
    reset();
}

void SliceRepeater::reset() noexcept
{
    slice.release();
    voices[0] = {};
    voices[1] = {};
    tailPos = declick;
    nextLiveFrom = 1.0f;
    count = 0;
    running = false;
}

void SliceRepeater::start (const HistoryBuffer& history, int64_t startIndex) noexcept
{
    // If something is playing, let it fade out instead of cutting it. The
    // slice is about to be overwritten, so its last millisecond is rendered
    // now. (A live repeat is the input itself, and so is the new one: that
    // one just carries on from the level it had.)
    nextLiveFrom = 1.0f;
    if (running)
    {
        const bool wasLive = voices[0].active && voices[0].live;
        nextLiveFrom = wasLive ? envelope (voices[0]) * voices[0].rep.gain : 0.0f;
        if (voices[0].active)
            voices[0].fadeOut = declick;
        for (int j = 0; j < declick; ++j)
        {
            float l = tailPos + j < declick ? tail[0][(size_t) (tailPos + j)] : 0.0f;
            float r = tailPos + j < declick ? tail[1][(size_t) (tailPos + j)] : 0.0f;
            if (voices[1].active)
                render (history.interpolator(), voices[1], l, r);
            if (voices[0].active && ! wasLive)
                render (history.interpolator(), voices[0], l, r);
            tail[0][(size_t) j] = l;
            tail[1][(size_t) j] = r;
        }
        tailPos = 0;
    }
    voices[0].active = voices[1].active = false;
    slice.capture (history, startIndex, (int64_t) 1 << 62);
    count = 0;
    running = true;
}

void SliceRepeater::beginRepeat (const Repeat& r) noexcept
{
    Voice& cur = voices[0];
    // Repeats start on whole samples: take the fraction this one starts late
    // off its length, so a long roll never drifts away from the beat.
    const double late = cur.active && cur.phase >= cur.rep.length ? std::min (1.0, cur.phase - cur.rep.length) : 0.0;
    if (cur.active && cur.phase < cur.rep.length && envelope (cur) > 0.0f)
    {
        voices[1] = cur;
        voices[1].fadeOut = declick;
    }

    cur = {};
    cur.active = true;
    cur.rep = r;
    cur.rep.length = std::max (r.length - late, 2.0 * declick);
    cur.live = count == 0;
    if (cur.live)
    {
        // The input has not been recorded ahead of "now": the live repeat
        // can only play forward at normal speed.
        cur.rep.speed = 1.0;
        cur.rep.reverse = false;
        cur.liveFrom = nextLiveFrom;
    }
    panGains (r.pan, cur.gl, cur.gr);
    ++count;
}

float SliceRepeater::envelope (const Voice& v) const noexcept
{
    const double len = v.rep.length;
    const double t = v.phase;
    const double a = std::min ((double) declick, len * 0.25);

    double env = v.live ? std::min (1.0, v.liveFrom + (1.0 - v.liveFrom) * (t + 1.0) / a) : std::min (1.0, (t + 1.0) / a);

    if (v.rep.gateWidth >= 0.999f)
    {
        env *= std::clamp ((len - t) / a, 0.0, 1.0);
    }
    else
    {
        const double gate = std::max (a, v.rep.gateWidth * len);
        const double room = std::max (1.0, len - gate);
        const double release = std::clamp (v.rep.gateTail * room, std::min (a, room), room);
        if (t > gate)
            env *= std::max (0.0, 1.0 - (t - gate) / release);
    }

    if (v.fadeOut >= 0)
        env *= (double) v.fadeOut / declick;
    return (float) env;
}

void SliceRepeater::render (const SincInterpolator& sinc, Voice& v, float& l, float& r) noexcept
{
    const float env = envelope (v);
    if (env > 0.0f)
    {
        const double available = (double) std::max<int64_t> (1, slice.availableLength());
        const double content = std::max (1.0, std::min (v.rep.length, available));
        const double travelled = v.phase * v.rep.speed;
        const double local = std::fmod (travelled, content);
        const bool wrapped = travelled >= content;
        const double xf = std::min ((double) declick, content * 0.25);

        const int band = SincInterpolator::bandForSpeed (v.rep.speed);
        float g = env * v.rep.gain;
        float sl, sr;

        if (! v.rep.reverse)
        {
            sl = slice.readInterpolated (sinc, 0, local, band, false);
            sr = slice.readInterpolated (sinc, 1, local, band, false);
            // Pitched-up repeats loop inside the slice: crossfade the wrap
            // with the audio that continued past the slice end (still in the
            // buffer), so the loop point never clicks.
            if (wrapped && local < xf && available >= content + xf)
            {
                const float w = (float) (local / xf);
                sl = w * sl + (1.0f - w) * slice.readInterpolated (sinc, 0, local + content, band, false);
                sr = w * sr + (1.0f - w) * slice.readInterpolated (sinc, 1, local + content, band, false);
            }
        }
        else
        {
            const double pos = std::max (0.0, content - 1.0 - local);
            sl = slice.readInterpolated (sinc, 0, pos, band, false);
            sr = slice.readInterpolated (sinc, 1, pos, band, false);
            // Reverse loops dip briefly at the wrap instead.
            if (v.rep.length * v.rep.speed > content + 1.0)
                g *= (float) std::clamp (std::min (local, content - local) / xf, 0.0, 1.0);
        }

        l += sl * g * v.gl;
        r += sr * g * v.gr;
    }

    v.phase += 1.0;
    if (v.fadeOut >= 0 && --v.fadeOut < 0)
        v.active = false;
}

void SliceRepeater::tick (const SincInterpolator& sinc, float& outL, float& outR) noexcept
{
    outL = outR = 0.0f;
    if (! running)
        return;
    if (tailPos < declick)
    {
        outL = tail[0][(size_t) tailPos];
        outR = tail[1][(size_t) tailPos];
        ++tailPos;
    }
    if (voices[1].active)
        render (sinc, voices[1], outL, outR);
    if (voices[0].active)
        render (sinc, voices[0], outL, outR);
}

} // namespace mod8::fx
