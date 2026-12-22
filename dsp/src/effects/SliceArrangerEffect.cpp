#include "mod8/effects/SliceArrangerEffect.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>

namespace mod8::fx
{

namespace
{
const char* const kTypeNames[] = { "Shuffle", "Reverse", "Repeat", "Glitch" };
const char* const kLengthNames[] = { "1 beat", "2 beats", "1 bar" };
const char* const kSliceNames[] = { "8", "16" };
const char* const kFillNames[] = { "Repeat", "Up", "Down", "Hard", "Pong", "Soft" };

std::array<ParamDesc, SliceArrangerEffect::NumParams> makeParams()
{
    using P = SliceArrangerEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Type] = { "type", "Type", 0.0f, 3.0f, 0.0f, 1.0f, 4, "", kTypeNames };
    d[P::Pattern] = { "pattern", "Pattern", 0.0f, 1.0f, 0.0f };
    d[P::Length] = { "length", "Length", 0.0f, 2.0f, 2.0f, 1.0f, 3, "", kLengthNames };
    d[P::Slices] = { "slices", "Slices", 0.0f, 1.0f, 1.0f, 1.0f, 2, "", kSliceNames };
    d[P::FillA] = { "fillA", "Fill A", 0.0f, 1.0f, 0.0f };
    d[P::FillAType] = { "fillAType", "Fill A Type", 0.0f, 5.0f, 0.0f, 1.0f, 6, "", kFillNames };
    d[P::FillB] = { "fillB", "Fill B", 0.0f, 1.0f, 0.0f };
    d[P::FillBType] = { "fillBType", "Fill B Type", 0.0f, 5.0f, 1.0f, 1.0f, 6, "", kFillNames };
    d[P::Decay] = { "decay", "Decay", 0.0f, 1.0f, 1.0f };
    d[P::Source] = { "source", "Source", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSourceNames };
    return d;
}
const auto kParams = makeParams();

double hash01 (int a, int b, int c)
{
    uint32_t x = (uint32_t) (a * 73 + b * 3121 + c * 17 + 1) * 2654435761u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return (double) (x & 0xFFFFFF) / 16777216.0;
}

uint16_t randomMask (int seed, int count)
{
    uint16_t m = 0;
    for (int k = 0, n = 0; k < 64 && n < count; ++k)
    {
        const int slot = (int) (hash01 (seed, k, 99) * 16.0);
        if (! (m & (1u << slot)))
        {
            m = (uint16_t) (m | (1u << slot));
            ++n;
        }
    }
    return m;
}

int pickStep (int pattern) { return pattern; }
} // namespace

std::unique_ptr<SliceBank> makeFactorySliceBank()
{
    auto bank = std::make_unique<SliceBank>();
    static constexpr int beatOrders[8][4] = { { 0, 1, 2, 3 }, { 1, 0, 3, 2 }, { 2, 3, 0, 1 }, { 3, 2, 1, 0 },
                                              { 0, 2, 1, 3 }, { 0, 1, 3, 2 }, { 1, 3, 0, 2 }, { 2, 0, 3, 1 } };
    static constexpr int inner[2][4] = { { 0, 1, 2, 3 }, { 0, 2, 1, 3 } };

    for (int t = 0; t < SliceBank::kTypes; ++t)
    {
        for (int p = 0; p < SliceBank::kPerType; ++p)
        {
            SlicePattern& sp = bank->patterns[(size_t) (t * SliceBank::kPerType + p)];
            for (int k = 0; k < 16; ++k)
            {
                const int beat = k / 4, step = k % 4;
                int src = k;
                switch (t)
                {
                    case 0: // Shuffle: beat order x step order
                        src = beatOrders[p % 8][beat] * 4 + inner[p / 8][step];
                        break;
                    case 1: // Reverse: pattern bits choose which beats play backwards
                        src = p == 0 ? 15 - k : (((p >> beat) & 1) ? beat * 4 + 3 - step : k);
                        break;
                    case 2: // Repeat: beats hold their 1st or 1st+3rd slice
                    {
                        const int r = p == 0 ? 2 : (((p >> beat) & 1) ? (beat % 2 == 0 ? 2 : 4) : 1);
                        src = k - (k % r);
                        break;
                    }
                    default: // Glitch: fixed random choices
                    {
                        const int options[] = { k, k - 1, k - 2, k & ~3, 15 - k };
                        src = std::clamp (options[(int) (hash01 (p, k, 7) * 4.99)], 0, 15);
                        break;
                    }
                }
                sp.source[(size_t) k] = (uint8_t) std::clamp (src, 0, 15);
            }
            sp.fillA = (uint16_t) (randomMask (t * 16 + p, 3) | (1u << 15) | (1u << 14));
            sp.fillB = randomMask (t * 16 + p + 500, 3);
            std::snprintf (sp.name, sizeof (sp.name), "%s %d", kTypeNames[t], pickStep (p) + 1);
        }
    }
    return bank;
}

SliceArrangerEffect::SliceArrangerEffect() : bank_ (makeFactorySliceBank()) {}

std::span<const ParamDesc> SliceArrangerEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

void SliceArrangerEffect::valueText (size_t p, float norm, char* buf, size_t size) const noexcept
{
    if (p == Pattern)
    {
        std::snprintf (buf, size, "%d", std::min ((int) (norm * SliceBank::kPerType), SliceBank::kPerType - 1) + 1);
        return;
    }
    Effect::valueText (p, norm, buf, size);
}

void SliceArrangerEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    // Reads up to two regions (2 bars at the slowest tempo) back.
    source.prepare (info, 2.0 * kMaxQuarterNotesPerBar * 60.0 / kMinTempoBpm + 1.0);
    fadeLength = std::max (1, (int) std::lround (0.001 * sampleRate));
    reset();
}

void SliceArrangerEffect::reset() noexcept
{
    source.reset();
    lastRegion = lastSlot = INT64_MIN;
    freeQuarters = 0.0;
    head = previous = {};
    fadeLeft = 0;
    pending = false;
    building.fill (0.0f);
}

namespace
{
float decayEnv (double tau, double len, float decay)
{
    if (decay >= 0.999f)
        return 1.0f;
    return (float) std::exp (-tau / (len * (0.05 + 1.5 * decay)));
}
} // namespace

float SliceArrangerEffect::readHead (const Head& hd, const HistoryBuffer& h, int ch, double now, float dry) const noexcept
{
    const double tau = now - hd.slotStart;
    const double sliceStart = hd.slotStart - (double) hd.lag;
    const double declick = 0.001 * sampleRate;

    double pos = now - (double) hd.lag;
    double speed = 1.0;
    float env = 1.0f;

    if (hd.fill >= 0)
    {
        const auto type = (FillType) hd.fill;
        const double loop = std::max (2.0 * declick, hd.slotLength / (type == FillType::Hard ? 8.0 : 4.0));
        const double n = std::floor (tau / loop);
        const double lt = tau - n * loop;
        double off = lt;
        switch (type)
        {
            case FillType::Repeat:
                env = (float) std::min ({ 1.0, (lt + 1.0) / declick, (loop - lt) / declick });
                break;
            case FillType::Hard:
                env = lt < loop * 0.5 ? (float) std::min ({ 1.0, (lt + 1.0) / declick, (loop * 0.5 - lt) / declick }) : 0.0f;
                break;
            case FillType::Pong:
                off = ((int64_t) n % 2 == 0) ? lt : loop - 1.0 - lt;
                break;
            case FillType::Soft:
                env = (float) std::pow (std::sin (kPi * lt / loop), 2.0);
                break;
            case FillType::Up:
            case FillType::Down:
                speed = std::pow (2.0, (type == FillType::Up ? 1.0 : -1.0) * tau / hd.slotLength);
                off = lt * speed;
                env = (float) std::min ({ 1.0, (lt + 1.0) / declick, (loop - lt) / declick });
                break;
        }
        pos = sliceStart + off;
    }

    if (! h.hasRecorded ((int64_t) std::floor (pos) - 1, 3))
        return dry; // the previous region was not recorded: pass dry

    const float x = speed == 1.0 ? h.valid (ch, (int64_t) std::llround (pos))
                                 : h.readInterpolated (ch, pos, SincInterpolator::bandForSpeed (speed));
    return x * env;
}

void SliceArrangerEffect::process (const StereoBlock& io, const float* p, const ProcessContext& hostCtx) noexcept
{
    const ProcessContext ctx = source.resolve (io, hostCtx, kParams[Source].toIndex (p[Source]) == 1);
    const HistoryBuffer& h = *ctx.history;
    bank_.update();
    const SliceBank& bank = bank_.active();

    const TransportInfo& t = ctx.transport;
    const double spq = t.samplesPerQuarter();
    const double lengths[] = { 1.0, 2.0, t.quarterNotesPerBar() };
    const double regionQ = lengths[kParams[Length].toIndex (p[Length])];
    const int slices = kParams[Slices].toIndex (p[Slices]) == 1 ? 16 : 8;
    const double sliceQ = regionQ / slices;
    const int target = kParams[Type].toIndex (p[Type]) * SliceBank::kPerType
                       + std::min ((int) (std::clamp (p[Pattern], 0.0f, 1.0f) * SliceBank::kPerType), SliceBank::kPerType - 1);
    const float fillA = kParams[FillA].fromNormalised (p[FillA]);
    const float fillB = kParams[FillB].fromNormalised (p[FillB]);
    const int fillAType = kParams[FillAType].toIndex (p[FillAType]);
    const int fillBType = kParams[FillBType].toIndex (p[FillBType]);
    const float decay = kParams[Decay].fromNormalised (p[Decay]);

    for (int i = 0; i < io.numSamples; ++i)
    {
        const double now = (double) (ctx.blockStartIndex + i);
        double q;
        if (t.isPlaying)
            q = t.ppqAt (i);
        else
        {
            q = freeQuarters;
            freeQuarters += t.quartersPerSample();
        }
        const auto region = (int64_t) std::floor (q / regionQ + 1e-9);
        const double inRegion = q - (double) region * regionQ;
        const auto slot = (int64_t) std::min ((double) (slices - 1), std::floor (inRegion / sliceQ + 1e-9));

        if (region != lastRegion)
        {
            // The region that just ended is what the next one slices.
            if (lastRegion != INT64_MIN)
            {
                for (int b = 0; b < kOverviewBins; ++b)
                    overview[(size_t) b].store (std::min (1.0f, building[(size_t) b]), std::memory_order_relaxed);
                regionsCaptured.fetch_add (1, std::memory_order_relaxed);
            }
            building.fill (0.0f);
        }
        {
            const int bin = std::clamp ((int) (inRegion / regionQ * kOverviewBins), 0, kOverviewBins - 1);
            const auto idx = (int64_t) now;
            if (h.hasRecorded (idx, 1))
                building[(size_t) bin] = std::max ({ building[(size_t) bin], std::abs (h.valid (0, idx)), std::abs (h.valid (1, idx)) });
        }

        if (pending || region != lastRegion)
            currentPattern = target; // new patterns start on a region boundary

        if (pending || region != lastRegion || slot != lastSlot)
        {
            const SlicePattern& pat = bank.patterns[(size_t) std::clamp (currentPattern, 0, (int) bank.patterns.size() - 1)];
            const int k16 = slices == 16 ? (int) slot : (int) slot * 2;
            const int src = slices == 16 ? pat.source[(size_t) k16] : pat.source[(size_t) k16] / 2;

            Head next;
            next.lag = std::llround (spq * (regionQ + ((double) slot - src) * sliceQ));
            next.slotStart = now - (inRegion - (double) slot * sliceQ) * spq;
            next.slotLength = sliceQ * spq;
            const bool inA = (pat.fillA >> k16) & 1, inB = (pat.fillB >> k16) & 1;
            if (inA && hash01 ((int) slot, currentPattern, 1) < fillA)
                next.fill = fillAType;
            else if (inB && hash01 ((int) slot, currentPattern, 2) < fillB)
                next.fill = fillBType;

            previous = head;
            head = next;
            fadeLeft = pending ? 0 : fadeLength;
            pending = false;
            lastRegion = region;
            lastSlot = slot;
        }

        const float dEnv = decayEnv (now - head.slotStart, head.slotLength, decay);
        for (int c = 0; c < 2; ++c)
        {
            const float dry = io.ch[c][i];
            float y = readHead (head, h, c, now, dry) * dEnv;
            if (fadeLeft > 0)
            {
                const float w = (float) fadeLeft / (float) fadeLength;
                const float old = readHead (previous, h, c, now, dry) * decayEnv (now - previous.slotStart, previous.slotLength, decay);
                y += w * (old - y);
            }
            io.ch[c][i] = y;
        }
        if (fadeLeft > 0)
            --fadeLeft;
    }
}

} // namespace mod8::fx
