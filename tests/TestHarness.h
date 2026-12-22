#pragma once

// Shared helpers for effect tests.

#include "mod8/core/Effect.h"
#include "mod8/core/HistoryBuffer.h"

#include <cmath>
#include <memory>
#include <vector>

namespace mod8test
{
using namespace mod8;
constexpr double kTwoPi = 6.283185307179586;

// Runs one effect the way a slot does: history written first, then the
// effect processes 32-sample chunks with a matching ProcessContext.
struct Harness
{
    HistoryBuffer history;
    std::unique_ptr<Effect> fx;
    std::vector<float> params;
    TransportInfo transport;
    QualityMode mode = QualityMode::Live;
    bool activateNext = false;

    explicit Harness (std::unique_ptr<Effect> e, QualityMode m = QualityMode::Live) : fx (std::move (e)), mode (m)
    {
        history.prepare (48000.0, m);
        PrepareInfo info;
        info.sampleRate = 48000.0;
        info.maxBlockSize = kControlInterval;
        info.quality = m;
        info.qualityLatencyBudget = m == QualityMode::Quality ? 32 : 0;
        fx->prepare (info);
        for (const auto& d : fx->params())
            params.push_back (d.defaultNormalised());
        transport.isPlaying = true;
        transport.bpm = 120.0;
        transport.sampleRate = 48000.0;
        activateNext = true;
    }

    void set (int p, float realValue) { params[(size_t) p] = fx->params()[(size_t) p].toNormalised (realValue); }
    void setNorm (int p, float norm) { params[(size_t) p] = norm; }

    void run (std::vector<float>& l, std::vector<float>& r)
    {
        for (size_t pos = 0; pos < l.size(); pos += kControlInterval)
        {
            const int n = (int) std::min<size_t> (kControlInterval, l.size() - pos);
            StereoBlock b;
            b.ch[0] = l.data() + pos;
            b.ch[1] = r.data() + pos;
            b.numSamples = n;

            ProcessContext ctx;
            ctx.transport = transport;
            ctx.history = &history;
            ctx.quality = mode;
            ctx.sampleRate = 48000.0;
            ctx.blockStartIndex = history.nextWriteIndex();
            ctx.knob = 1.0f;
            history.write (b);

            if (activateNext)
            {
                fx->onActivate (ctx);
                activateNext = false;
            }
            fx->process (b, params.data(), ctx);
            transport.ppqAtBlockStart += n * transport.quartersPerSample();
        }
    }
};

inline std::vector<float> sine (size_t n, double freq, float amp)
{
    std::vector<float> v (n);
    for (size_t i = 0; i < n; ++i)
        v[i] = amp * (float) std::sin (kTwoPi * freq * (double) i / 48000.0);
    return v;
}

// A signal where every sample is different (slow chirp): easy to locate.
inline std::vector<float> chirp (size_t n)
{
    std::vector<float> v (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / 48000.0;
        v[i] = 0.5f * (float) std::sin (kTwoPi * (100.0 * t + 40.0 * t * t));
    }
    return v;
}

inline double rms (const std::vector<float>& v, size_t from, size_t to)
{
    double s = 0.0;
    for (size_t i = from; i < to; ++i)
        s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (to - from));
}
} // namespace mod8test
