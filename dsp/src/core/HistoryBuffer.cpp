#include "mod8/core/HistoryBuffer.h"

#include <algorithm>
#include <cmath>

namespace mod8
{

void HistoryBuffer::prepare (double sampleRate, QualityMode mode, double maxSeconds)
{
    if (maxSeconds <= 0.0)
        maxSeconds = kMaxHistoryBars * kMaxQuarterNotesPerBar * 60.0 / kMinTempoBpm;
    const int64_t needed = (int64_t) std::ceil (maxSeconds * sampleRate) + 2 * kMaxBlockSize + 64;

    int64_t size = 1;
    while (size < needed)
        size <<= 1;

    for (auto& d : data)
        d.assign ((size_t) size, 0.0f);

    mask = size - 1;
    // Keep a safety margin so a full block write never touches samples that
    // readers of the oldest audio may still be using in the same block.
    usableCapacity = size - kMaxBlockSize - 64;
    writeIndex = 0;
    validStart = 0;

    sinc.prepare (mode == QualityMode::Quality ? 32 : 16);
}

void HistoryBuffer::write (const StereoBlock& input) noexcept
{
    const int n = input.numSamples;
    for (int c = 0; c < kNumChannels; ++c)
    {
        float* dst = data[(size_t) c].data();
        const float* src = input.ch[c];
        int64_t w = writeIndex;
        int done = 0;
        while (done < n)
        {
            const int64_t pos = w & mask;
            const int chunk = (int) std::min<int64_t> (n - done, mask + 1 - pos);
            std::copy (src + done, src + done + chunk, dst + pos);
            done += chunk;
            w += chunk;
        }
    }
    writeIndex += n;
}

int64_t HistoryBuffer::lengthSamples (const TransportInfo& t) const noexcept
{
    const double s = lengthBars * t.quarterNotesPerBar() * t.samplesPerQuarter();
    return std::min<int64_t> ((int64_t) std::llround (s), usableCapacity);
}

int64_t HistoryBuffer::oldestValidIndex() const noexcept
{
    return std::max<int64_t> (validStart, std::max<int64_t> (0, writeIndex - usableCapacity));
}

float HistoryBuffer::readInterpolated (int ch, double position, int band, bool ignoreClear) const noexcept
{
    const int half = sinc.getHalfTaps();
    const double newest = (double) newestIndex();

    double ipart = std::floor (position);
    double frac = position - ipart;

    if (band == 0 && frac < 1e-9)
    {
        const auto i = (int64_t) ipart;
        return ignoreClear ? raw (ch, i) : valid (ch, i);
    }

    // Never read the future: kernel needs samples up to idx + half.
    if (ipart + half > newest)
    {
        ipart = newest - half;
        frac = 0.0;
    }

    const auto idx = (int64_t) ipart;
    if (ignoreClear)
        return sinc.interpolate ([this, ch] (int64_t i) { return raw (ch, i); }, idx, frac, band);
    return sinc.interpolate ([this, ch] (int64_t i) { return valid (ch, i); }, idx, frac, band);
}

} // namespace mod8
