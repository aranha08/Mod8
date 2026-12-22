#pragma once

#include "mod8/core/Effect.h"

#include <memory>
#include <span>

namespace mod8::fx
{

struct EffectInfo
{
    const char* typeId;
    const char* displayName;
    const char* group; // browser group / colour
};

// All effects that can be loaded into a slot, in browser order.
std::span<const EffectInfo> availableEffects() noexcept;

// Creates an (unprepared) effect, or nullptr for an unknown id.
std::unique_ptr<Effect> createEffect (const char* typeId);

} // namespace mod8::fx
