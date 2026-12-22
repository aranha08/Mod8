#include "mod8/core/CapturedSlice.h"

#include <algorithm>
#include <cmath>

namespace mod8
{

void CapturedSlice::allocate (int64_t maxLengthSamples)
{
    maxLength = std::max<int64_t> (1, maxLengthSamples);
    for (auto& s : store)
        s.assign ((size_t) maxLength, 0.0f);
    release();
}

void CapturedSlice::capture (const HistoryBuffer& history, int64_t startIndex, int64_t len) noexcept
{
    source = &history;
    start = startIndex;
    length = std::clamp<int64_t> (len, 0, maxLength);
    copied = 0;
    // Short slices are copied right away; long ones over the next blocks.
    service (history, 4096);
}

void CapturedSlice::service (const HistoryBuffer& history, int maxSamples) noexcept
{
    if (source != &history || copied >= length)
        return;

    // Only copy audio that has actually been recorded: a slice may start at
    // "now" and fill up as the input arrives (live first repeat).
    const int64_t available = history.newestIndex() - (start + copied) + 1;
    const int64_t todo = std::min<int64_t> ({ length - copied, (int64_t) maxSamples, available });
    if (todo <= 0)
        return;
    for (int c = 0; c < kNumChannels; ++c)
    {
        float* dst = store[(size_t) c].data();
        for (int64_t i = 0; i < todo; ++i)
            dst[copied + i] = history.raw (c, start + copied + i);
    }
    copied += todo;
}

float CapturedSlice::readInterpolated (const SincInterpolator& sinc, int ch, double pos, int band, bool wrap) const noexcept
{
    if (length <= 0)
        return 0.0f;

    const double ipart = std::floor (pos);
    const double frac = pos - ipart;
    const auto idx = (int64_t) ipart;

    if (band == 0 && frac < 1e-9)
        return wrap ? sampleWrapped (ch, idx) : sample (ch, idx);

    if (wrap)
        return sinc.interpolate ([this, ch] (int64_t i) { return sampleWrapped (ch, i); }, idx, frac, band);
    return sinc.interpolate ([this, ch] (int64_t i) { return sample (ch, i); }, idx, frac, band);
}

} // namespace mod8
