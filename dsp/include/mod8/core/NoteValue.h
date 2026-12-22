#pragma once

#include "mod8/core/Transport.h"

namespace mod8
{

// Rhythmic divisions used for Key Sync and tempo-synced parameters.
enum class NoteBase
{
    Off,
    N1_32,
    N1_16,
    N1_8,
    N1_4,
    N1_2,
    Bar1,
    Bar2
};

enum class NoteModifier
{
    Straight,
    Triplet,
    Dotted
};

struct NoteValue
{
    NoteBase base = NoteBase::Off;
    NoteModifier modifier = NoteModifier::Straight;

    bool isOff() const noexcept { return base == NoteBase::Off; }

    // Length in quarter notes. Bars follow the host time signature.
    double quarters (const TransportInfo& t) const noexcept
    {
        double q = 0.0;
        switch (base)
        {
            case NoteBase::Off:   return 0.0;
            case NoteBase::N1_32: q = 0.125; break;
            case NoteBase::N1_16: q = 0.25; break;
            case NoteBase::N1_8:  q = 0.5; break;
            case NoteBase::N1_4:  q = 1.0; break;
            case NoteBase::N1_2:  q = 2.0; break;
            case NoteBase::Bar1:  q = t.quarterNotesPerBar(); break;
            case NoteBase::Bar2:  q = 2.0 * t.quarterNotesPerBar(); break;
        }
        switch (modifier)
        {
            case NoteModifier::Straight: break;
            case NoteModifier::Triplet:  q *= 2.0 / 3.0; break;
            case NoteModifier::Dotted:   q *= 1.5; break;
        }
        return q;
    }

    double samples (const TransportInfo& t) const noexcept { return quarters (t) * t.samplesPerQuarter(); }

    // Index encoding used by host parameters: 0 = Off, then 7 bases x 3 modifiers.
    static constexpr int kNumChoices = 1 + 7 * 3;

    static NoteValue fromIndex (int index) noexcept
    {
        NoteValue v;
        if (index <= 0 || index >= kNumChoices)
            return v;
        const int i = index - 1;
        v.base = (NoteBase) (1 + i % 7);
        v.modifier = (NoteModifier) (i / 7);
        return v;
    }

    int toIndex() const noexcept
    {
        if (base == NoteBase::Off)
            return 0;
        return 1 + ((int) base - 1) + 7 * (int) modifier;
    }
};

} // namespace mod8
