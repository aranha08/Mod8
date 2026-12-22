#pragma once

#include "mod8/core/Effect.h"

namespace mod8::fx
{

inline constexpr const char* kSourceNames[] = { "Plugin In", "Chain" };

// Lets a buffer effect choose what it records from:
//  - Plugin In: the global shared history (the plugin input; default)
//  - Chain:     its own input, i.e. after the effects before it in the chain
//
// The effect owns a small local buffer for Chain mode (allocated in
// prepare(), so on the message thread). It records the slot input on every
// processed block, whichever source is selected, so switching is instant.
// Chain mode only holds audio from while the effect has been switched on.
class BufferSource
{
public:
    void prepare (const PrepareInfo& info, double maxSeconds) { local.prepare (info.sampleRate, info.quality, maxSeconds); }
    void reset() noexcept { local.clear(); }

    // Records `io` (must be called before the effect changes it) and returns
    // a context whose history/blockStartIndex point at the chosen source.
    ProcessContext resolve (const StereoBlock& io, const ProcessContext& ctx, bool chain) noexcept
    {
        ProcessContext out = ctx;
        const int64_t start = local.nextWriteIndex();
        local.write (io);
        if (chain)
        {
            out.history = &local;
            out.blockStartIndex = start;
        }
        return out;
    }

private:
    HistoryBuffer local;
};

} // namespace mod8::fx
