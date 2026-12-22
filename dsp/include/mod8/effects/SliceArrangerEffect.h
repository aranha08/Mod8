#pragma once

#include "mod8/core/BankExchange.h"
#include "mod8/core/Effect.h"
#include "mod8/effects/BufferSource.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace mod8::fx
{

// One slice pattern: which slice of the previous region plays in each of
// the 16 slots, and which slots may become Fill A / Fill B rolls.
struct SlicePattern
{
    char name[24] = {};
    std::array<uint8_t, 16> source {};
    uint16_t fillA = 0, fillB = 0; // bit k = slot k
};

// 4 types x 16 patterns (editable from the GUI, expandable later).
struct SliceBank
{
    static constexpr int kTypes = 4, kPerType = 16;
    std::array<SlicePattern, kTypes * kPerType> patterns {};
};

std::unique_ptr<SliceBank> makeFactorySliceBank();

// Slice arranger (Turnado style): records continuously, cuts the previous
// region (1 beat, 2 beats or 1 bar, host-synced) into 8 or 16 slices and
// plays them rearranged by the pattern. Fill A / Fill B turn some slots
// into rolls and micro-loops (Repeat, Up, Down, Hard, Pong, Soft); Decay
// shortens each slice. Pattern changes land on the next region.
class SliceArrangerEffect final : public Effect
{
public:
    enum Param
    {
        Type, Pattern, Length, Slices, FillA, FillAType, FillB, FillBType, Decay, Source, NumParams
    };
    enum class FillType
    {
        Repeat, Up, Down, Hard, Pong, Soft
    };

    SliceArrangerEffect();

    const char* typeId() const noexcept override { return "mod8.slicearranger"; }
    const char* displayName() const noexcept override { return "Slice Arranger"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Pattern ? 1.0f : 0.0f; }
    void valueText (size_t p, float norm, char* buf, size_t size) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext&) noexcept override { pending = true; }
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    bool usesActivationThreshold() const noexcept override { return true; }
    bool readsHistory() const noexcept override { return true; }

    // ----- message thread (pattern editing)
    bool submitBank (std::unique_ptr<SliceBank> bank) noexcept { return bank_.submit (std::move (bank)); }
    void collectGarbage() noexcept { bank_.collectGarbage(); }
    const SliceBank& editableBank() const noexcept { return bank_.latest(); }

    // ----- GUI read-out (any thread): peak overview of the region being
    // sliced (the previous region), 256 bins across the region, 0..1.
    // Updated at every region boundary while the effect runs.
    static constexpr int kOverviewBins = 256;
    float overviewPeak (int bin) const noexcept { return overview[(size_t) bin].load (std::memory_order_relaxed); }
    uint32_t overviewCount() const noexcept { return regionsCaptured.load (std::memory_order_relaxed); }

private:
    struct Head
    {
        int64_t lag = 0;          // samples back from "now" at slot start
        double slotStart = 0.0;   // "now" index where the slot began
        double slotLength = 1.0;  // samples
        int fill = -1;            // FillType, or -1
    };

    float readHead (const Head& hd, const HistoryBuffer& h, int ch, double now, float dry) const noexcept;

    BankExchange<SliceBank> bank_;
    double sampleRate = 48000.0;
    BufferSource source;
    int currentPattern = 0;
    int64_t lastRegion = INT64_MIN, lastSlot = INT64_MIN;
    double freeQuarters = 0.0;
    Head head, previous;
    int fadeLeft = 0, fadeLength = 48;
    bool pending = false;

    std::array<float, kOverviewBins> building {};
    std::array<std::atomic<float>, kOverviewBins> overview {};
    std::atomic<uint32_t> regionsCaptured { 0 };
};

} // namespace mod8::fx
