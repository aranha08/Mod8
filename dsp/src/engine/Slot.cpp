#include "mod8/engine/Slot.h"

#include "mod8/core/KeySync.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mod8
{

namespace
{
constexpr double kActivationFadeSeconds = 0.005;
constexpr double kSwapFadeSeconds = 0.020;
constexpr double kParamRampSeconds = 0.020;
constexpr double kRingOutSilenceSeconds = 0.050;
constexpr float kSilenceThreshold = 1.0e-5f; // -100 dBFS

// Do these settings hold the values of this effect?
bool describes (const SlotSettings& s, const Effect* fx) noexcept
{
    if (s.effectId == nullptr || fx == nullptr)
        return true;
    const char* id = fx->typeId();
    return id == s.effectId || std::strcmp (id, s.effectId) == 0;
}
} // namespace

Slot::~Slot()
{
    for (auto& lane : lanes)
        delete lane.fx;
    for (Effect* request : { mailbox.exchange (nullptr), incoming })
        if (request != emptyRequest())
            delete request;
    Effect* fx = nullptr;
    while (retired.pop (fx))
        delete fx;
}

Effect* Slot::emptyRequest() noexcept
{
    // A unique address that is never dereferenced: "empty the slot".
    static char tag = 0;
    return reinterpret_cast<Effect*> (&tag);
}

void Slot::requestEffect (Effect* fx) noexcept
{
    Effect* superseded = mailbox.exchange (fx != nullptr ? fx : emptyRequest(), std::memory_order_acq_rel);
    if (superseded != nullptr && superseded != emptyRequest())
        delete superseded; // never reached the audio thread
}

PrepareInfo Slot::makePrepareInfo() const noexcept
{
    PrepareInfo info;
    info.sampleRate = sampleRate;
    info.maxBlockSize = kControlInterval;
    info.quality = quality;
    info.qualityLatencyBudget = quality == QualityMode::Quality ? latency : 0;
    return info;
}

void Slot::prepare (double sr, QualityMode mode, int latencyBudget)
{
    // A second lane only exists during a swap; drop it.
    delete lanes[1 - current].fx;
    lanes[1 - current].fx = nullptr;
    crossfading = false;
    activateLane = false;
    state = State::Off;

    // Effects handed over before audio started (still in the inbox) must be
    // taken in now so they get re-prepared at the real sample rate below.
    handleInbox (nullptr);
    sampleRate = sr;
    quality = mode;
    latency = mode == QualityMode::Quality ? std::max (0, latencyBudget) : 0;

    dryDelay.prepare (latency);
    dryDelay.setDelay (latency);
    dryBuffer.allocate (kControlInterval);
    soloPass.prepare (sr, kSoloFadeSeconds);
    soloPass.setCurrentAndTarget (soloPass.getTarget());

    for (auto& lane : lanes)
    {
        lane.pad.prepare (latency);
        lane.buffer.allocate (kControlInterval);
        for (auto& sm : lane.smoothers)
            sm.prepare (sr, kParamRampSeconds);
        if (lane.fx != nullptr)
            lane.fx->prepare (makePrepareInfo());
    }

    dryGain.prepare (sr, kActivationFadeSeconds);
    wetGain.prepare (sr, kActivationFadeSeconds);
    inputGain.prepare (sr, kActivationFadeSeconds);
    swapFade.prepare (sr, kSwapFadeSeconds);
    dryGain.setCurrentAndTarget (1.0f);
    wetGain.setCurrentAndTarget (0.0f);
    inputGain.setCurrentAndTarget (1.0f);

    pendingSamples = -1;
    if (lanes[current].fx != nullptr)
        startLane (lanes[current], true);
}

void Slot::setEffectDirect (Effect* fx)
{
    delete lanes[current].fx;
    lanes[current].fx = fx;
    if (fx != nullptr)
        startLane (lanes[current], true);
    state = State::Off;
}

void Slot::retire (Effect* fx) noexcept
{
    if (fx == nullptr)
        return;
    if (! retired.push (fx))
    {
        // Queue full: the message thread is not collecting. Leaking is the
        // only real-time-safe option left; this should never happen.
    }
}

void Slot::startLane (Lane& lane, bool) noexcept
{
    lane.pad.reset();
    const int fxLatency = lane.fx != nullptr ? lane.fx->latencySamples() : 0;
    lane.pad.setDelay (std::max (0, latency - fxLatency));
    lane.frozenParams = false;
    // Params snap on the next update so a new effect never glides in.
    for (auto& sm : lane.smoothers)
        sm.setCurrentAndTarget (-1.0f);
}

void Slot::handleInbox (const SlotSettings* s) noexcept
{
    if (Effect* newest = mailbox.exchange (nullptr, std::memory_order_acq_rel); newest != nullptr)
    {
        if (incoming != emptyRequest())
            retire (incoming);
        incoming = newest;
    }
    if (incoming == nullptr)
        return;
    // One swap at a time: a request that arrives during the 20 ms crossfade
    // waits for its end (the newest one wins), so quick changes never click.
    if (crossfading && state != State::Off)
        return;
    Effect* fx = incoming == emptyRequest() ? nullptr : incoming;
    // Never start an effect with the previous effect's parameter values.
    if (s != nullptr && ! describes (*s, fx))
        return;
    incoming = nullptr;
    {
        Lane& cur = lanes[current];
        const bool isSounding = state != State::Off && cur.fx != nullptr;

        if (! isSounding)
        {
            retire (cur.fx);
            cur.fx = fx;
            if (crossfading)
            {
                retire (lanes[1 - current].fx);
                lanes[1 - current].fx = nullptr;
                crossfading = false;
            }
            if (fx != nullptr)
            {
                fx->reset();
                startLane (cur, true);
            }
            return;
        }

        // Audible: crossfade old -> new. The slot is already on, so the new
        // effect is told so in process() (loop effects capture then).
        activateLane = true;
        lanes[current].frozenParams = true;
        current = 1 - current;
        Lane& next = lanes[current];
        next.fx = fx;
        if (fx != nullptr)
        {
            fx->reset();
            startLane (next, true);
        }
        swapFade.setCurrentAndTarget (0.0f);
        swapFade.setTarget (1.0f);
        crossfading = true;
    }
}

bool Slot::wantsOn (float knob, const SlotSettings& s, bool forceOff) const noexcept
{
    const Effect* fx = lanes[current].fx;
    if (forceOff || s.bypass || fx == nullptr)
        return false;
    if (knob <= 0.0f)
        return false; // exactly 0 = bypassed
    if (fx->usesActivationThreshold())
        return knob > s.activationThreshold;
    return true;
}

void Slot::updateParams (Lane& lane, float knob, const SlotSettings& s, int samples, bool) noexcept
{
    if (lane.fx == nullptr || lane.frozenParams || ! describes (s, lane.fx))
        return;

    const auto descs = lane.fx->params();
    const size_t n = std::min (descs.size(), (size_t) kMaxParamsPerEffect);
    for (size_t p = 0; p < n; ++p)
    {
        // Base + macro are smoothed; modulation is added afterwards so fast
        // LFOs are not slowed down by the parameter smoothing.
        const float target = std::clamp (s.paramBase[p] + s.macro[p].offset (knob), 0.0f, 1.0f);
        auto& sm = lane.smoothers[p];
        if (descs[p].isDiscrete() || sm.getCurrent() < 0.0f)
            sm.setCurrentAndTarget (target);
        else
            sm.setTarget (target);
        const float m = mod != nullptr ? mod[p] : 0.0f;
        lane.values[p] = std::clamp (sm.skip (samples) + m, 0.0f, 1.0f);
        if (&lane == &lanes[(size_t) current])
            liveValues[p].store (lane.values[p], std::memory_order_relaxed);
    }
}

void Slot::activate (const ProcessContext& ctx, const SlotSettings& s, float knob) noexcept
{
    Lane& lane = lanes[current];
    if (lane.fx == nullptr)
        return;

    if (state == State::Off)
    {
        lane.fx->reset();
        startLane (lane, true);
        updateParams (lane, knob, s, 0, true);
        dryGain.setCurrentAndTarget (1.0f);
        wetGain.setCurrentAndTarget (0.0f);
        inputGain.setCurrentAndTarget (1.0f);
    }

    inputGain.setTarget (1.0f);
    dryGain.setTarget (1.0f - s.mix);
    wetGain.setTarget (s.mix);
    lane.fx->onActivate (ctx);
    activateLane = false;
    state = State::Active;
    ++activationCount;
}

void Slot::deactivate (const SlotSettings& s, bool forceRingOut) noexcept
{
    Effect* fx = lanes[current].fx;
    if (fx == nullptr)
    {
        // The slot was emptied: fade the old effect out if it is still
        // sounding, then go off.
        if (! crossfading)
        {
            finishOff();
            return;
        }
        state = State::FadingOut;
        dryGain.setTarget (1.0f);
        wetGain.setTarget (0.0f);
        return;
    }
    fx->onDeactivate();

    const bool ringOut = (s.tailMode == TailMode::RingOut || forceRingOut) && fx->tailSeconds() > 0.0;
    if (ringOut)
    {
        state = State::RingingOut;
        inputGain.setTarget (0.0f);
        dryGain.setTarget (1.0f);
        wetGain.setTarget (s.mix);
        ringOutElapsed = 0;
        ringOutSilent = 0;
        ringOutMax = (int64_t) std::ceil (fx->tailSeconds() * sampleRate);
    }
    else
    {
        state = State::FadingOut;
        dryGain.setTarget (1.0f);
        wetGain.setTarget (0.0f);
    }
}

void Slot::finishOff() noexcept
{
    state = State::Off;
    activateLane = false;
    if (crossfading)
    {
        retire (lanes[1 - current].fx);
        lanes[1 - current].fx = nullptr;
        crossfading = false;
    }
    if (lanes[current].fx != nullptr)
        lanes[current].fx->reset();
    dryGain.setCurrentAndTarget (1.0f);
    wetGain.setCurrentAndTarget (0.0f);
    inputGain.setCurrentAndTarget (1.0f);
}

void Slot::process (const StereoBlock& io, float knob, const SlotSettings& s,
                    const TransportInfo& transport, const HistoryBuffer& history,
                    int64_t blockStartIndex, int upstreamLag, bool forceOff,
                    const float* modOffsets) noexcept
{
    mod = modOffsets;
    handleInbox (&s);
    audible.store (state != State::Off, std::memory_order_relaxed);

    int pos = 0;
    while (pos < io.numSamples)
    {
        int chunk = std::min (io.numSamples - pos, kControlInterval);

        ProcessContext ctx;
        ctx.transport = transport.advanced (pos);
        ctx.history = &history;
        ctx.quality = quality;
        ctx.sampleRate = sampleRate;
        ctx.blockStartIndex = blockStartIndex + pos - upstreamLag;
        ctx.knob = knob;

        // ---- on/off scheduling (Key Sync applies to start and stop) ----
        const bool want = wantsOn (knob, s, forceOff);
        const bool isOn = state == State::Active;

        if (pendingSamples >= 0 && pendingOn != want)
            pendingSamples = -1; // request withdrawn before the grid line

        // While waiting, follow the host: the user may jump, change the tempo
        // or stop. (Very close to the line the count-down is exact.)
        if (pendingSamples > 2)
        {
            const int64_t now = KeySync::samplesToNextGrid (transport, s.keySync, pos);
            if (std::abs (now - pendingSamples) > 2)
                pendingSamples = now;
        }

        if (want != isOn && pendingSamples < 0)
        {
            const NoteValue division = forceOff ? NoteValue {} : s.keySync;
            pendingSamples = KeySync::samplesToNextGrid (transport, division, pos);
            pendingOn = want;
            pendingForceRingOut = forceOff;
        }

        if (pendingSamples == 0)
        {
            pendingSamples = -1;
            if (pendingOn)
                activate (ctx, s, knob);
            else
                deactivate (s, pendingForceRingOut);
        }
        else if (pendingSamples > 0)
        {
            chunk = (int) std::min<int64_t> (chunk, pendingSamples);
        }

        if (activateLane && state == State::Active && lanes[current].fx != nullptr)
        {
            activateLane = false;
            lanes[current].fx->onActivate (ctx);
        }

        // Follow mix changes while running.
        if (state == State::Active)
        {
            dryGain.setTarget (1.0f - s.mix);
            wetGain.setTarget (s.mix);
        }
        else if (state == State::RingingOut)
        {
            wetGain.setTarget (s.mix);
        }

        processChunk (io.subBlock (pos, chunk), knob, s, ctx);

        if (pendingSamples > 0)
            pendingSamples -= chunk;
        pos += chunk;
    }
}

void Slot::processChunk (const StereoBlock& io, float knob, const SlotSettings& s, const ProcessContext& ctx) noexcept
{
    const int n = io.numSamples;

    if (state == State::Off)
    {
        // Bypassed: no effect CPU, only latency alignment.
        dryDelay.process (io);
        soloPass.skip (n);
        return;
    }

    // Dry path.
    StereoBlock dry = dryBuffer.block (n);
    dry.copyFrom (io);
    dryDelay.process (dry);

    // Per-sample input gain (fades the effect input for ring-out).
    float inGain[kControlInterval];
    for (int i = 0; i < n; ++i)
        inGain[i] = inputGain.next();

    // Wet lanes.
    auto runLane = [&] (Lane& lane) -> StereoBlock
    {
        StereoBlock wet = lane.buffer.block (n);
        if (lane.fx == nullptr)
        {
            wet.clear();
            return wet;
        }
        updateParams (lane, knob, s, n, false);
        for (int c = 0; c < kNumChannels; ++c)
            for (int i = 0; i < n; ++i)
                wet.ch[c][i] = io.ch[c][i] * inGain[i];
        lane.fx->process (wet, lane.values.data(), ctx);
        lane.pad.process (wet);
        return wet;
    };

    StereoBlock wetNew = runLane (lanes[current]);
    StereoBlock wetOld {};
    if (crossfading)
        wetOld = runLane (lanes[1 - current]);

    float peak = 0.0f, check = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float x = crossfading ? swapFade.next() : 1.0f;
        const float gd = dryGain.next();
        const float gw = wetGain.next();
        for (int c = 0; c < kNumChannels; ++c)
        {
            float wet = wetNew.ch[c][i];
            if (crossfading)
                wet = wetOld.ch[c][i] + x * (wet - wetOld.ch[c][i]);
            peak = std::max (peak, std::abs (wet));
            check += wet * 0.0f; // stays 0 unless something is NaN or infinite
            io.ch[c][i] = dry.ch[c][i] * gd + wet * gw;
        }
    }

    if (! (check == 0.0f))
    {
        // An effect blew up: play the dry signal and restart it clean.
        io.copyFrom (dry);
        for (auto& lane : lanes)
            if (lane.fx != nullptr)
            {
                lane.fx->reset();
                lane.pad.reset();
            }
        activateLane = state == State::Active;
    }

    // Solo elsewhere: fade towards the aligned input.
    if (soloPass.isSmoothing() || soloPass.getCurrent() > 0.0f)
        for (int i = 0; i < n; ++i)
        {
            const float p = soloPass.next();
            for (int c = 0; c < kNumChannels; ++c)
                io.ch[c][i] += p * (dry.ch[c][i] - io.ch[c][i]);
        }

    if (crossfading && ! swapFade.isSmoothing())
    {
        retire (lanes[1 - current].fx);
        lanes[1 - current].fx = nullptr;
        crossfading = false;
    }

    if (state == State::RingingOut)
    {
        ringOutElapsed += n;
        ringOutSilent = peak < kSilenceThreshold ? ringOutSilent + n : 0;
        const double window = std::max (kRingOutSilenceSeconds, lanes[current].fx != nullptr
                                                                    ? lanes[current].fx->silenceWindowSeconds()
                                                                    : 0.0);
        const auto silenceNeeded = (int64_t) (window * sampleRate);
        if (ringOutSilent >= silenceNeeded)
        {
            finishOff();
        }
        else if (ringOutElapsed >= ringOutMax)
        {
            // Tail still audible at its declared maximum (e.g. 100% feedback):
            // fade it rather than cut it.
            state = State::FadingOut;
            wetGain.setTarget (0.0f);
        }
    }
    else if (state == State::FadingOut)
    {
        if (! wetGain.isSmoothing() && ! dryGain.isSmoothing())
            finishOff();
    }
}

} // namespace mod8
