#pragma once

#include "mod8/engine/Engine.h"

#include <algorithm>

// Edits of the slot routing made on the Routing page (round 18): drag to a
// new place, drop onto a row to join its parallel group, and templates.
// Pure functions on RoutingSettings, so they are tested without the GUI.
namespace mod8::plugin::routing
{

// The first slot in the order always starts a serial step.
inline void normalise (RoutingSettings& r)
{
    r.parallelWithPrevious[(size_t) r.order[0]] = false;
}

// Number of the serial step each position belongs to (0-based), and the
// position of the slot inside its step (0 = first, 1 = second ...).
inline void stepOf (const RoutingSettings& r, int position, int& step, int& member)
{
    step = -1;
    member = 0;
    for (int p = 0; p <= position; ++p)
    {
        if (p == 0 || ! r.parallelWithPrevious[(size_t) r.order[(size_t) p]])
        {
            ++step;
            member = 0;
        }
        else
        {
            ++member;
        }
    }
}

// True if the slot at `position` shares its step with another slot.
inline bool inParallelGroup (const RoutingSettings& r, int position)
{
    const bool withPrevious = position > 0 && r.parallelWithPrevious[(size_t) r.order[(size_t) position]];
    const bool withNext = position + 1 < kNumSlots && r.parallelWithPrevious[(size_t) r.order[(size_t) position + 1]];
    return withPrevious || withNext;
}

namespace detail
{
// Takes the slot at `position` out of the order (the list gets one shorter;
// the last entry is left stale). If it led a group, the next member leads.
inline int takeOut (RoutingSettings& r, int position)
{
    const int moved = r.order[(size_t) position];
    if (! r.parallelWithPrevious[(size_t) moved] && position + 1 < kNumSlots)
        r.parallelWithPrevious[(size_t) r.order[(size_t) position + 1]] = false;
    for (int p = position; p + 1 < kNumSlots; ++p)
        r.order[(size_t) p] = r.order[(size_t) p + 1];
    return moved;
}

// Inserts `slot` at `position` in a list of kNumSlots - 1 entries.
inline void putIn (RoutingSettings& r, int slot, int position)
{
    for (int p = kNumSlots - 1; p > position; --p)
        r.order[(size_t) p] = r.order[(size_t) p - 1];
    r.order[(size_t) position] = slot;
}
} // namespace detail

// Drag the row at `from` into the gap before row `gap` (0 .. kNumSlots, in
// the current order). Dropped inside a parallel group, it joins that group;
// otherwise it becomes a serial step of its own.
inline void move (RoutingSettings& r, int from, int gap)
{
    from = std::clamp (from, 0, kNumSlots - 1);
    gap = std::clamp (gap, 0, kNumSlots);
    if (gap == from || gap == from + 1)
        return; // same place
    const int slot = detail::takeOut (r, from);
    const int at = gap > from ? gap - 1 : gap;
    detail::putIn (r, slot, at);
    const bool insideGroup = at > 0 && at + 1 < kNumSlots && r.parallelWithPrevious[(size_t) r.order[(size_t) at + 1]];
    r.parallelWithPrevious[(size_t) slot] = insideGroup;
    normalise (r);
}

// Drop the row at `from` onto the row at `target`: it joins the target's
// parallel group, placed just after the target.
inline void join (RoutingSettings& r, int from, int target)
{
    from = std::clamp (from, 0, kNumSlots - 1);
    target = std::clamp (target, 0, kNumSlots - 1);
    if (from == target)
        return;
    const int slot = detail::takeOut (r, from);
    const int t = target > from ? target - 1 : target;
    detail::putIn (r, slot, t + 1);
    r.parallelWithPrevious[(size_t) slot] = true;
    normalise (r);
}

// The parallel switch of the row at `position` (the first row has none).
inline void setParallel (RoutingSettings& r, int position, bool on)
{
    if (position <= 0 || position >= kNumSlots)
        return;
    r.parallelWithPrevious[(size_t) r.order[(size_t) position]] = on;
    normalise (r);
}

// ---- templates (slots in number order 1..8)

inline constexpr int kNumTemplates = 5;

inline const char* templateName (int t)
{
    switch (t)
    {
        case 0: return "All serial 1-8 (default)";
        case 1: return "Two parallel groups of 4";
        case 2: return "Four parallel pairs";
        case 3: return "All 8 in parallel";
        case 4: return "1-4 serial, then 5-8 in parallel";
        default: return "";
    }
}

inline RoutingSettings makeTemplate (int t)
{
    RoutingSettings r; // order 1..8, all serial
    auto par = [&r] (std::initializer_list<int> slots) {
        for (int s : slots)
            r.parallelWithPrevious[(size_t) s] = true;
    };
    switch (t)
    {
        case 1: par ({ 1, 2, 3, 5, 6, 7 }); break;
        case 2: par ({ 1, 3, 5, 7 }); break;
        case 3: par ({ 1, 2, 3, 4, 5, 6, 7 }); break;
        case 4: par ({ 5, 6, 7 }); break;
        default: break;
    }
    return r;
}

} // namespace mod8::plugin::routing
