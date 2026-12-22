#include "mod8/effects/EffectFactory.h"

#include "mod8/effects/CombEffect.h"
#include "mod8/effects/DelayEffects.h"
#include "mod8/effects/DistortionEffect.h"
#include "mod8/effects/FilterEffect.h"
#include "mod8/effects/GranulizerEffect.h"
#include "mod8/effects/SliceArrangerEffect.h"
#include "mod8/effects/TransientLooperEffect.h"
#include "mod8/effects/LooperEffect.h"
#include "mod8/effects/ModulationEffects.h"
#include "mod8/effects/PatternFilters.h"
#include "mod8/effects/TonalEffects.h"
#include "mod8/effects/PatternDelayEffect.h"
#include "mod8/effects/ReverbEffect.h"
#include "mod8/effects/RhythmEffects.h"
#include "mod8/effects/StutterEffects.h"
#include "mod8/effects/TapeStopEffect.h"

#include <array>
#include <cstring>

namespace mod8::fx
{

namespace
{
const std::array<EffectInfo, 25> kEffects { {
    { "mod8.stutter.q", "Stutter Q", "Loop" },
    { "mod8.stutter.r", "Stutter R", "Loop" },
    { "mod8.looper", "Looper", "Loop" },
    { "mod8.tapestop", "Tape Stop / Vinyl", "Loop" },
    { "mod8.granulizer", "Granulizer", "Loop" },
    { "mod8.transientlooper", "Transient Looper", "Loop" },
    { "mod8.slicearranger", "Slice Arranger", "Loop" },
    { "mod8.filter", "Filter", "Filter" },
    { "mod8.comb", "Comb", "Filter" },
    { "mod8.vowel", "Vowel Filter", "Filter" },
    { "mod8.filterpattern", "Filter Pattern", "Filter" },
    { "mod8.spectral", "Spectral Bank", "Filter" },
    { "mod8.tonaldelay", "Tonal Delay", "Delay" },
    { "mod8.ringmod", "Ring Mod", "Transform" },
    { "mod8.delay.pattern", "Pattern Delay", "Delay" },
    { "mod8.delay.dub", "Pitch Dub Delay", "Delay" },
    { "mod8.delay.reverse", "Reverse Delay", "Delay" },
    { "mod8.distortion", "Distortion", "Drive" },
    { "mod8.flanger", "Flanger", "Modulation" },
    { "mod8.phaser", "Phaser", "Modulation" },
    { "mod8.chorus", "Chorus", "Modulation" },
    { "mod8.reverb", "Reverb", "Reverb" },
    { "mod8.rhythm.volume", "Rhythm Volume", "Rhythm" },
    { "mod8.rhythm.filter", "Rhythm Filter", "Rhythm" },
    { "mod8.rhythm.time", "Rhythm Time", "Rhythm" },
} };
} // namespace

std::span<const EffectInfo> availableEffects() noexcept { return { kEffects.data(), kEffects.size() }; }

std::unique_ptr<Effect> createEffect (const char* typeId)
{
    if (typeId == nullptr)
        return nullptr;
    auto is = [typeId] (const char* id) { return std::strcmp (typeId, id) == 0; };
    if (is ("mod8.stutter.q")) return std::make_unique<StutterQ>();
    if (is ("mod8.stutter.r")) return std::make_unique<StutterR>();
    if (is ("mod8.looper")) return std::make_unique<LooperEffect>();
    if (is ("mod8.tapestop")) return std::make_unique<TapeStopEffect>();
    if (is ("mod8.granulizer")) return std::make_unique<GranulizerEffect>();
    if (is ("mod8.transientlooper")) return std::make_unique<TransientLooperEffect>();
    if (is ("mod8.slicearranger")) return std::make_unique<SliceArrangerEffect>();
    if (is ("mod8.filter")) return std::make_unique<FilterEffect>();
    if (is ("mod8.comb")) return std::make_unique<CombEffect>();
    if (is ("mod8.vowel")) return std::make_unique<VowelFilter>();
    if (is ("mod8.filterpattern")) return std::make_unique<FilterPattern>();
    if (is ("mod8.spectral")) return std::make_unique<SpectralBank>();
    if (is ("mod8.tonaldelay")) return std::make_unique<TonalDelay>();
    if (is ("mod8.ringmod")) return std::make_unique<RingModEffect>();
    if (is ("mod8.delay.pattern")) return std::make_unique<PatternDelayEffect>();
    if (is ("mod8.delay.dub")) return std::make_unique<PitchDubDelay>();
    if (is ("mod8.delay.reverse")) return std::make_unique<ReverseDelay>();
    if (is ("mod8.distortion")) return std::make_unique<DistortionEffect>();
    if (is ("mod8.flanger")) return std::make_unique<FlangerEffect>();
    if (is ("mod8.phaser")) return std::make_unique<PhaserEffect>();
    if (is ("mod8.chorus")) return std::make_unique<ChorusEffect>();
    if (is ("mod8.reverb")) return std::make_unique<ReverbEffect>();
    if (is ("mod8.rhythm.volume")) return std::make_unique<RhythmVolume>();
    if (is ("mod8.rhythm.filter")) return std::make_unique<RhythmFilter>();
    if (is ("mod8.rhythm.time")) return std::make_unique<RhythmTime>();
    return nullptr;
}

} // namespace mod8::fx
