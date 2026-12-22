#include "mod8/engine/Engine.h"
#include "mod8/core/KeySync.h"

#include <algorithm>
#include <cmath>

namespace mod8
{

Engine::Engine() = default;

void Engine::prepare (double sr, QualityMode mode)
{
    sampleRate = sr;
    quality = mode;

    slotLatency = mode == QualityMode::Quality
                      ? (int) std::lround (kQualitySlotLatencyAt48k * sr / 48000.0)
                      : 0;
    const int limiterLatency = mode == QualityMode::Quality
                                   ? (int) std::lround (kQualityLimiterLookaheadMs * 0.001 * sr)
                                   : 0;

    history.prepare (sr, mode);
    modulation.prepare (sr);
    for (auto& slot : slots)
        slot.prepare (sr, mode, slotLatency);

    // Every slot delays by slotLatency, and parallel groups do not add up,
    // so the worst case is all 8 in series. Routing must never change the
    // reported latency, so the chain is always padded to that worst case.
    const int chainLatency = kNumSlots * slotLatency;
    totalLatency = chainLatency + limiterLatency;

    dryBuffer.allocate (kMaxBlockSize);
    groupIn.allocate (kMaxBlockSize);
    groupAccum.allocate (kMaxBlockSize);
    slotScratch.allocate (kMaxBlockSize);

    globalDryDelay.prepare (chainLatency);
    globalDryDelay.setDelay (chainLatency);
    for (auto& d : groupDelays)
    {
        d.prepare (std::max (slotLatency, chainLatency));
        d.setDelay (slotLatency);
    }

    autoGain.prepare (sr);
    limiter.prepare (sr, limiterLatency);
    mixSmoother.prepare (sr, 0.02);
    inputGainSmoother.prepare (sr, 0.02);
    inputGainSmoother.setCurrentAndTarget (1.0f);
    gainSmoother.prepare (sr, 0.02);
    mixSmoother.setCurrentAndTarget (1.0f);
    gainSmoother.setCurrentAndTarget (1.0f);
    routingFade.prepare (sr, kRoutingFadeSeconds);
    routingFade.setCurrentAndTarget (1.0f);
    routingHold = 0;
    routingApplied = false;
    morphJump = -1;
    firstBlock = true;
    wasPlaying = false;
}

bool Engine::setEffect (int slotIndex, std::unique_ptr<Effect> fx)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return false;
    Slot& slot = slots[(size_t) slotIndex];
    if (fx != nullptr)
        fx->prepare (slot.makePrepareInfo());
    slot.requestEffect (fx.release());
    return true;
}

void Engine::collectGarbage()
{
    for (auto& slot : slots)
    {
        Effect* fx = nullptr;
        while (slot.popRetired (fx))
            delete fx;
    }
}

void Engine::process (const StereoBlock& io, const TransportInfo& hostTransport, const EngineSettings& s,
                      const StereoBlock* sidechain) noexcept
{
    // The song key travels with the transport to every effect.
    TransportInfo transport = hostTransport;
    transport.keyRoot = std::clamp (s.keyRoot, 0, 11);
    transport.keyScale = std::clamp (s.keyScale, 0, 10);

    int pos = 0;
    while (pos < io.numSamples)
    {
        const int n = std::min (io.numSamples - pos, kMaxBlockSize);
        StereoBlock sc;
        if (sidechain != nullptr)
            sc = sidechain->subBlock (pos, n);
        processBlock (io.subBlock (pos, n), transport.advanced (pos), s, sidechain != nullptr ? &sc : nullptr);
        pos += n;
    }
}

void Engine::processBlock (const StereoBlock& io, const TransportInfo& transport, const EngineSettings& s,
                           const StereoBlock* sidechain) noexcept
{
    const int n = io.numSamples;

    // Host start/stop: clear the history (effects already holding captured
    // slices keep playing their tails). Open question: revisit after the
    // DAW production check.
    if (transport.isPlaying != wasPlaying)
    {
        history.clear();
        wasPlaying = transport.isPlaying;
    }
    const bool forceOff = s.stopWithHost && ! transport.isPlaying;

    // 0. Input gain (before everything, including the shared buffer).
    if (firstBlock)
    {
        inputGainSmoother.setCurrentAndTarget (std::pow (10.0f, s.inputGainDb / 20.0f));
        mixSmoother.setCurrentAndTarget (std::clamp (s.globalMix, 0.0f, 1.0f));
        gainSmoother.setCurrentAndTarget (std::pow (10.0f, s.outputGainDb / 20.0f));
        firstBlock = false;
    }
    if (const int owners = morphOwnerRequest.exchange (-1); owners >= 0)
        arbiter.setMorphOwnedMask ((uint32_t) owners, s.knobs.data(), s.morph);
    inputGainSmoother.setTarget (std::pow (10.0f, s.inputGainDb / 20.0f));
    float inPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float g = inputGainSmoother.next();
        for (int c = 0; c < kNumChannels; ++c)
        {
            // A broken sample (NaN, infinity) from the host or another plugin
            // must never get into the effects' memories.
            const float x = io.ch[c][i];
            io.ch[c][i] = std::abs (x) < 1.0e6f ? x * g : 0.0f;
            inPeak = std::max (inPeak, std::abs (io.ch[c][i]));
        }
    }
    if (inPeak > inputPeak.load (std::memory_order_relaxed))
        inputPeak.store (inPeak, std::memory_order_relaxed);

    // 1. Record the plugin input.
    history.setLengthBars (s.bufferBars);
    const int64_t blockStart = history.nextWriteIndex();
    history.write (io);

    // 2. Keep a latency-aligned dry copy for the global mix.
    StereoBlock dry = dryBuffer.block (n);
    dry.copyFrom (io);
    globalDryDelay.process (dry);

    // 3 + 4. Per control tick: modulators, knobs (host vs Morph, whichever
    // moved last, plus modulation), then the slot chain in place.
    for (int off = 0; off < n; off += kControlInterval)
    {
        const int m = std::min (kControlInterval, n - off);
        const StereoBlock sub = io.subBlock (off, m);
        const TransportInfo t = transport.advanced (off);

        uint32_t activations[kNumSlots];
        for (int k = 0; k < kNumSlots; ++k)
            activations[k] = slots[(size_t) k].getActivationCount();
        // Envelope follower source: the sidechain if selected and connected,
        // otherwise the plugin input (sub is still unprocessed here).
        const bool useSc = s.modulation.envelope.useSidechain && sidechain != nullptr;
        const StereoBlock envInput = useSc ? sidechain->subBlock (off, m) : sub;
        modulation.tick (s.modulation, t, envInput, activations);

        // Morph Jump on a grid: the snapshot changes at the next grid line.
        const float morphNow = std::clamp (s.morph + modulation.morphOffset(), 0.0f, 1.0f);
        const auto& ms = s.morphSettings;
        const int target = Morph::jumpTarget (morphNow, ms);
        if (ms.glide || target < 0 || morphJump < 0 || ! ms.stored[(size_t) morphJump] || ms.jumpSync.isOff())
            morphJump = target;
        else if (target != morphJump && KeySync::gridLineWithin (t, ms.jumpSync, m))
            morphJump = target;
        guiMorph.store (morphNow, std::memory_order_relaxed);
        guiMorphJump.store (ms.glide ? -1 : morphJump, std::memory_order_relaxed);

        const float* arbitrated = arbiter.update (s.knobs.data(), s.morph, morphNow, ms, ms.glide ? -1 : morphJump);
        for (int k = 0; k < kNumSlots; ++k)
        {
            effectiveKnobs[(size_t) k] = std::clamp (arbitrated[k] + modulation.knobOffset (k), 0.0f, 1.0f);
            guiKnobs[(size_t) k].store (effectiveKnobs[(size_t) k], std::memory_order_relaxed);
        }
        morphOwned.store (arbiter.morphOwnedMask(), std::memory_order_relaxed);
        for (int src = 0; src < kNumModSources; ++src)
            guiSources[(size_t) src].store (modulation.sourceValue (src), std::memory_order_relaxed);

        // Routing: the first block takes it as is; later changes fade
        // chain -> dry, switch, then dry -> chain.
        if (! routingApplied)
        {
            appliedRouting = s.routing;
            routingApplied = true;
        }
        const bool routingChanged = ! (appliedRouting == s.routing);
        if (routingHold == 0)
            routingFade.setTarget (routingChanged ? 0.0f : 1.0f);

        bool anySolo = false;
        for (bool on : s.solo)
            anySolo = anySolo || on;
        for (int k = 0; k < kNumSlots; ++k)
            slots[(size_t) k].setSoloMuted (anySolo && ! s.solo[(size_t) k]);

        runChain (sub, t, s, appliedRouting, effectiveKnobs.data(), blockStart + off, forceOff);

        if (isRoutingFading())
        {
            const StereoBlock d = dry.subBlock (off, m);
            for (int i = 0; i < m; ++i)
            {
                const float g = routingHold > 0 ? 0.0f : routingFade.next();
                for (int c = 0; c < kNumChannels; ++c)
                    sub.ch[c][i] = d.ch[c][i] + g * (sub.ch[c][i] - d.ch[c][i]);
            }
            if (routingHold > 0)
            {
                routingHold = std::max (0, routingHold - m);
            }
            else if (routingChanged && routingFade.getCurrent() <= 0.0f)
            {
                // Silent switch point. Stay on dry until the alignment delays
                // hold only audio of the new routing (Quality: chain latency).
                appliedRouting = s.routing;
                routingHold = kNumSlots * slotLatency;
            }
        }
    }

    // 5. Global dry/wet -> auto gain -> output gain -> limiter.
    mixSmoother.setTarget (std::clamp (s.globalMix, 0.0f, 1.0f));
    for (int i = 0; i < n; ++i)
    {
        const float m = mixSmoother.next();
        for (int c = 0; c < kNumChannels; ++c)
            io.ch[c][i] = dry.ch[c][i] + m * (io.ch[c][i] - dry.ch[c][i]);
    }

    autoGain.process (io, dry, s.autoGain);

    gainSmoother.setTarget (std::pow (10.0f, s.outputGainDb / 20.0f));
    for (int i = 0; i < n; ++i)
    {
        const float g = gainSmoother.next();
        for (int c = 0; c < kNumChannels; ++c)
            io.ch[c][i] *= g;
    }
    limiter.process (io, s.limiterEnabled, s.limiterThresholdDb, s.limiterReleaseMs);

    float outPeak = 0.0f;
    for (int c = 0; c < kNumChannels; ++c)
        for (int i = 0; i < n; ++i)
            outPeak = std::max (outPeak, std::abs (io.ch[c][i]));
    if (outPeak > outputPeak.load (std::memory_order_relaxed))
        outputPeak.store (outPeak, std::memory_order_relaxed);
}

void Engine::runChain (const StereoBlock& io, const TransportInfo& transport, const EngineSettings& s,
                       const RoutingSettings& routing, const float* knobs, int64_t blockStart, bool forceOff) noexcept
{
    const int n = io.numSamples;
    const auto& order = routing.order;
    const auto& parallel = routing.parallelWithPrevious;

    int groupIndex = 0;
    int i = 0;
    while (i < kNumSlots)
    {
        // Collect one group: order[i] plus following slots flagged parallel.
        int end = i + 1;
        while (end < kNumSlots && parallel[(size_t) order[(size_t) end]])
            ++end;

        const int upstreamLag = groupIndex * slotLatency;

        if (end - i == 1)
        {
            const int idx = std::clamp (order[(size_t) i], 0, kNumSlots - 1);
            slots[(size_t) idx].process (io, knobs[idx], s.slots[(size_t) idx], transport, history,
                                         blockStart, upstreamLag, forceOff, modulation.slotOffsets (idx));
        }
        else
        {
            // out = in_delayed + sum_k (slot_k(in) - in_delayed)
            StereoBlock in = groupIn.block (n);
            StereoBlock acc = groupAccum.block (n);
            StereoBlock tmp = slotScratch.block (n);
            in.copyFrom (io);

            for (int k = i; k < end; ++k)
            {
                const int idx = std::clamp (order[(size_t) k], 0, kNumSlots - 1);
                tmp.copyFrom (in);
                slots[(size_t) idx].process (tmp, knobs[idx], s.slots[(size_t) idx], transport, history,
                                             blockStart, upstreamLag, forceOff, modulation.slotOffsets (idx));
                if (k == i)
                    acc.copyFrom (tmp);
                else
                    acc.add (tmp);
            }

            groupDelays[(size_t) groupIndex].process (in); // in aligned with slot outputs
            const float extra = (float) (end - i - 1);
            for (int c = 0; c < kNumChannels; ++c)
                for (int j = 0; j < n; ++j)
                    io.ch[c][j] = acc.ch[c][j] - extra * in.ch[c][j];
        }

        ++groupIndex;
        i = end;
    }

    // Pad to the worst case (all slots serial) so latency never depends on routing.
    for (int g = groupIndex; g < kNumSlots; ++g)
    {
        StereoDelay& pad = groupDelays[(size_t) g];
        pad.process (io);
    }
}

} // namespace mod8
