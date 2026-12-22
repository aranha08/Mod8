#include "PatternEditors.h"

#include "../FactoryLibrary.h"

#include "Pages.h"

namespace mod8::gui
{

using namespace juce;
using plugin::Mod8Processor;
using plugin::ParameterLayout;

namespace
{
const char* const kRhythmTypeNames[] = { "Volume", "Filter", "Time" };
}

// ============================================================ RhythmEditor

std::optional<fx::RhythmPattern>& RhythmEditor::clipboard()
{
    static std::optional<fx::RhythmPattern> clip;
    return clip;
}

RhythmEditor::RhythmEditor (EditorContext& c) : ctx (c)
{
    for (int n = 1; n <= fx::RhythmPattern::kMaxSteps; ++n)
        steps.addItem (String (n) + (n == 1 ? " step" : " steps"), n);
    steps.onChange = [this] {
        const int n = steps.getSelectedId();
        if (n <= 0)
            return;
        auto b = bank();
        auto& pat = b.patterns[(size_t) editing];
        for (int i = pat.numSteps; i < n; ++i) // new steps repeat the pattern
            pat.values[(size_t) i] = pat.values[(size_t) (i % std::max (1, pat.numSteps))];
        pat.numSteps = n;
        submit (b);
    };
    copy.setTooltip ("Copy this pattern");
    copy.onClick = [this] { clipboard() = bank().patterns[(size_t) editing]; };
    paste.setTooltip ("Paste over this pattern (keeps its name)");
    paste.onClick = [this] {
        if (! clipboard())
            return;
        auto b = bank();
        auto name = String (b.patterns[(size_t) editing].name);
        b.patterns[(size_t) editing] = *clipboard();
        std::snprintf (b.patterns[(size_t) editing].name, sizeof (b.patterns[0].name), "%s", name.toRawUTF8());
        submit (b);
    };
    bankButton.setTooltip ("Load / save this rhythm bank, or go back to the factory patterns");
    bankButton.onClick = [this] { showBankMenu(); };
    addToOrder.onClick = [this] {
        auto b = bank();
        if (b.orderLength >= fx::RhythmBank::kNumPatterns)
            return;
        b.order[(size_t) b.orderLength++] = (uint8_t) editing;
        submit (b);
    };
    for (int k = 0; k < fx::RhythmBank::kNumPatterns; ++k)
    {
        auto& b = patternButtons[(size_t) k];
        b.setButtonText (String (k + 1));
        b.setRadioGroupId (40);
        b.setClickingTogglesState (true);
        onSelected (b, [this, k] {
            editing = k;
            rebuild();
        });
        addAndMakeVisible (b);
    }
    for (Component* comp : std::initializer_list<Component*> { &steps, &copy, &paste, &addToOrder, &bankButton })
        addAndMakeVisible (comp);
}

void RhythmEditor::resetOrder()
{
    auto b = bank();
    for (int i = 0; i < fx::RhythmBank::kNumPatterns; ++i)
        b.order[(size_t) i] = (uint8_t) i;
    b.orderLength = fx::RhythmBank::kNumPatterns;
    submit (b);
}

void RhythmEditor::showBankMenu()
{
    PopupMenu menu, load;
    const auto items = plugin::listRhythmBanks (type); // factory first, then yours
    load.addSectionHeader ("Factory");
    bool userHeader = false;
    for (int i = 0; i < (int) items.size(); ++i)
    {
        if (! items[(size_t) i].factory && ! userHeader)
        {
            load.addSectionHeader ("Yours");
            userHeader = true;
        }
        load.addItem (100 + i, items[(size_t) i].name);
    }
    menu.addSubMenu ("Load bank", load);
    menu.addItem (1, "Save bank as...");
    menu.addSeparator();
    menu.addItem (2, "Reset pattern " + String (editing + 1) + " to factory");
    menu.addItem (3, "Reset the knob order to factory");
    menu.addItem (4, "Reset the whole bank to factory");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&bankButton), [this, items] (int id) {
        if (id >= 100 && id - 100 < (int) items.size())
        {
            ctx.proc.loadRhythmBankPreset (slot, type, items[(size_t) (id - 100)].load());
            rebuild();
        }
        else if (id == 1)
        {
            ctx.chooser = std::make_unique<FileChooser> ("Save rhythm bank", Mod8Processor::presetFolder ("Rhythm"), "*.json");
            ctx.chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
                                      [this, s = slot, t = type] (const FileChooser& fc) {
                                          const auto file = jsonFile (fc.getResult());
                                          if (file != File())
                                              saveOrWarn (ctx.proc.createRhythmBankPreset (s, t), file);
                                      });
        }
        else if (id == 2)
        {
            auto b = bank();
            b.patterns[(size_t) editing] = factory->patterns[(size_t) editing];
            submit (b);
        }
        else if (id == 3)
            resetOrder();
        else if (id == 4)
            submit (*factory);
    });
}

void RhythmEditor::setSlot (int s, int t)
{
    if (s != slot || t != type)
        editing = 0;
    slot = s;
    type = t;
    factory = fx::makeFactoryBank ((fx::RhythmType) t);
    rebuild();
}

const fx::RhythmBank& RhythmEditor::bank() const
{
    const auto& stored = ctx.proc.getState().slots[(size_t) slot].rhythmBanks[(size_t) type];
    return stored ? *stored : *factory;
}

void RhythmEditor::submit (const fx::RhythmBank& b)
{
    ctx.proc.setRhythmBank (slot, type, std::make_shared<const fx::RhythmBank> (b));
    rebuild();
}

void RhythmEditor::rebuild()
{
    const auto& b = bank();
    steps.setSelectedId (b.patterns[(size_t) editing].numSteps, dontSendNotification);
    patternButtons[(size_t) editing].setToggleState (true, dontSendNotification);
    paste.setEnabled (clipboard().has_value());
    const bool full = b.orderLength >= fx::RhythmBank::kNumPatterns;
    addToOrder.setEnabled (! full);
    addToOrder.setTooltip (full ? "The knob order is full (36 entries)" : "Add the edited pattern to the knob order");
    for (int k = 0; k < fx::RhythmBank::kNumPatterns; ++k)
        patternButtons[(size_t) k].setTooltip (b.patterns[(size_t) k].name);
    repaint();
}

void RhythmEditor::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto right = r.removeFromRight (300);
    r.removeFromRight (16);

    auto header = r.removeFromTop (26);
    bankButton.setBounds (header.removeFromRight (60));
    header.removeFromRight (4);
    paste.setBounds (header.removeFromRight (60));
    header.removeFromRight (4);
    copy.setBounds (header.removeFromRight (60));
    header.removeFromRight (8);
    steps.setBounds (header.removeFromRight (100));
    r.removeFromTop (6);
    gridArea = r.withTrimmedBottom (14); // room for the hint line

    right.removeFromTop (22);
    const int cw = (right.getWidth() - 5 * 4) / 6, chh = 22;
    for (int k = 0; k < fx::RhythmBank::kNumPatterns; ++k)
        patternButtons[(size_t) k].setBounds (right.getX() + (k % 6) * (cw + 4), right.getY() + (k / 6) * (chh + 4), cw, chh);
    // Knob order below the pattern picker, in the same column.
    orderArea = right.withTrimmedTop (6 * (chh + 4) + 10);
    addToOrder.setBounds (orderArea.getRight() - 26, orderArea.getY(), 26, 16);
}

Rectangle<int> RhythmEditor::chipBounds (int position) const
{
    const int perRow = 12, w = orderArea.getWidth() / perRow;
    return { orderArea.getX() + (position % perRow) * w, orderArea.getY() + 22 + (position / perRow) * 20, w - 3, 17 };
}

int RhythmEditor::chipAt (Point<int> p) const
{
    for (int i = 0; i < bank().orderLength; ++i)
        if (chipBounds (i).contains (p))
            return i;
    return -1;
}

void RhythmEditor::paint (Graphics& g)
{
    const auto& b = bank();
    const auto& pat = b.patterns[(size_t) editing];
    const auto colour = theme::groupColour ("Rhythm");

    g.setColour (theme::text);
    g.setFont (theme::font (13.0f, true));
    g.drawText ("Pattern " + String (editing + 1) + ":  " + String (pat.name), 12, 8, 360, 26, Justification::centredLeft);

    // Step grid.
    theme::drawWell (g, gridArea.toFloat(), 6.0f);
    const int n = std::max (1, pat.numSteps);
    const float w = (float) gridArea.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float v = jlimit (0.0f, 1.0f, pat.values[(size_t) i] / maxValue());
        auto cell = Rectangle<float> ((float) gridArea.getX() + i * w, (float) gridArea.getY(), w, (float) gridArea.getHeight()).reduced (1.5f, 3.0f);
        if (i % 4 == 0)
        {
            g.setColour (Colours::white.withAlpha (0.04f));
            g.fillRect (cell.withWidth (w * std::min (4, n - i)).withX (cell.getX() - 1.5f));
        }
        g.setColour (colour.withAlpha (0.85f));
        g.fillRoundedRectangle (cell.withTop (cell.getBottom() - cell.getHeight() * v), 2.0f);
        if (type == 2 && w > 14.0f)
        {
            g.setColour (theme::text);
            g.setFont (theme::font (10.0f));
            g.drawText (String ((int) pat.values[(size_t) i]), cell.removeFromBottom (14.0f), Justification::centred);
        }
    }
    g.setColour (theme::textDim);
    g.setFont (theme::font (10.0f));
    g.drawText (type == 2 ? "Bar height = steps to look back (0-32). Right-click: reset to 0."
                          : "Click or drag to draw. Right-click a step to reset it.",
                gridArea.getX(), gridArea.getBottom() + 2, gridArea.getWidth(), 12, Justification::centredLeft);

    // Pattern picker title.
    g.setColour (theme::textSoft);
    g.setFont (theme::font (12.0f, true));
    g.drawText ("Patterns", patternButtons[0].getX(), patternButtons[0].getY() - 22, 200, 20, Justification::centredLeft);

    // Knob order.
    g.setColour (theme::textSoft);
    g.setFont (theme::font (12.0f, true));
    g.drawText ("Knob order " + String (b.orderLength) + "/36", orderArea.getX(), orderArea.getY(), 120, 16, Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (10.0f));
    g.drawFittedText ("drag, right-click removes, double-click: factory", orderArea.getX() + 116, orderArea.getY(),
                      orderArea.getWidth() - 116 - 30, 16, Justification::centredRight, 1, 0.8f);
    for (int i = 0; i < b.orderLength; ++i)
    {
        const auto r = chipBounds (i).toFloat();
        const bool isEditing = b.order[(size_t) i] == editing;
        g.setColour (isEditing ? theme::accent : theme::well);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (isEditing ? Colour (0xff141414) : theme::text);
        g.setFont (theme::font (10.0f));
        g.drawText (String (b.order[(size_t) i] + 1), r, Justification::centred);
    }
    if (dragChip >= 0 && dragChipTo >= 0)
    {
        const auto r = chipBounds (dragChipTo);
        g.setColour (theme::accent);
        g.fillRect (r.getX() - 2, r.getY(), 2, r.getHeight());
    }
}

void RhythmEditor::drawStep (Point<int> p, bool reset)
{
    auto b = bank();
    auto& pat = b.patterns[(size_t) editing];
    const int n = std::max (1, pat.numSteps);
    const int i = jlimit (0, n - 1, (p.x - gridArea.getX()) * n / std::max (1, gridArea.getWidth()));
    const int from = lastDrawn < 0 || lastDrawn >= n ? i : lastDrawn;
    const float fromValue = lastDrawn < 0 ? 0.0f : lastValue;
    float v = reset ? resetValue() : jlimit (0.0f, 1.0f, 1.0f - (float) (p.y - gridArea.getY()) / (float) gridArea.getHeight()) * maxValue();
    if (type == 2)
        v = std::round (v);
    lastDrawn = i;
    lastValue = v;
    bool changed = false;
    // A fast stroke jumps over steps: draw a line through them.
    for (int k = i;; k += from > i ? 1 : -1)
    {
        if (k == from && from != i)
            break; // drawn before
        float value = from == i ? v : v + (fromValue - v) * (float) (k - i) / (float) (from - i);
        if (type == 2)
            value = std::round (value);
        changed = changed || std::abs (pat.values[(size_t) k] - value) >= 1e-4f;
        pat.values[(size_t) k] = value;
        if (from == i)
            break;
    }
    if (changed)
        submit (b);
}

void RhythmEditor::mouseDown (const MouseEvent& e)
{
    const auto p = e.getPosition();
    if (gridArea.contains (p))
    {
        ctx.proc.beginUndoStep();
        drawing = true;
        lastDrawn = -1;
        drawStep (p, e.mods.isPopupMenu());
        return;
    }
    const int chip = chipAt (p);
    if (chip >= 0)
    {
        if (e.mods.isPopupMenu())
        {
            auto b = bank();
            if (b.orderLength <= 1)
                return;
            for (int i = chip; i + 1 < b.orderLength; ++i)
                b.order[(size_t) i] = b.order[(size_t) i + 1];
            --b.orderLength;
            submit (b);
            return;
        }
        dragChip = dragChipTo = chip;
        editing = bank().order[(size_t) chip];
        rebuild();
    }
}

void RhythmEditor::mouseDoubleClick (const MouseEvent& e)
{
    if (orderArea.contains (e.getPosition()) && ! e.mods.isPopupMenu())
        resetOrder();
}

void RhythmEditor::mouseDrag (const MouseEvent& e)
{
    if (drawing)
    {
        drawStep (e.getPosition(), e.mods.isPopupMenu());
        return;
    }
    if (dragChip >= 0)
    {
        int best = dragChip;
        for (int i = 0; i < bank().orderLength; ++i)
            if (chipBounds (i).expanded (2, 0).contains (e.getPosition()))
                best = i;
        dragChipTo = best;
        repaint (orderArea);
    }
}

void RhythmEditor::mouseUp (const MouseEvent&)
{
    if (drawing)
    {
        drawing = false;
        ctx.proc.endUndoStep();
    }
    if (dragChip >= 0 && dragChipTo >= 0 && dragChipTo != dragChip)
    {
        auto b = bank();
        const uint8_t moved = b.order[(size_t) dragChip];
        if (dragChip < dragChipTo)
            for (int i = dragChip; i < dragChipTo; ++i)
                b.order[(size_t) i] = b.order[(size_t) i + 1];
        else
            for (int i = dragChip; i > dragChipTo; --i)
                b.order[(size_t) i] = b.order[(size_t) i - 1];
        b.order[(size_t) dragChipTo] = moved;
        submit (b);
    }
    dragChip = dragChipTo = -1;
    repaint();
}

// ============================================================ SliceEditor

SliceEditor::SliceEditor (EditorContext& c) : ctx (c), factory (fx::makeFactorySliceBank())
{
    bankButton.setTooltip ("Load / save the slice bank, or go back to the factory patterns");
    bankButton.onClick = [this] { showBankMenu(); };
    addAndMakeVisible (bankButton);
}

void SliceEditor::setSlot (int s)
{
    slot = s;
    rebuild();
}

void SliceEditor::rebuild()
{
    lastPattern = currentPattern();
    repaint();
}

void SliceEditor::refresh()
{
    const auto* live = dynamic_cast<const fx::SliceArrangerEffect*> (ctx.proc.getLiveEffect (slot));
    const uint32_t capture = live != nullptr ? live->overviewCount() : 0;
    const int pattern = currentPattern();
    if (capture != lastCapture || pattern != lastPattern)
    {
        lastCapture = capture;
        lastPattern = pattern;
        repaint();
    }
}

void SliceEditor::resized() { bankButton.setBounds (getWidth() - 72, 10, 60, 24); }

const fx::SliceBank& SliceEditor::bank() const
{
    const auto& stored = ctx.proc.getState().slots[(size_t) slot].sliceBank;
    return stored ? *stored : *factory;
}

int SliceEditor::currentPattern() const
{
    const int e = ctx.proc.getState().slots[(size_t) slot].effect;
    if (e < 0)
        return 0;
    const auto& layout = ctx.layout();
    const auto* typeParam = ctx.proc.hostParameter (layout.indexOf (layout.effectParamId (slot, e, fx::SliceArrangerEffect::Type)));
    const auto* patParam = ctx.proc.hostParameter (layout.indexOf (layout.effectParamId (slot, e, fx::SliceArrangerEffect::Pattern)));
    const int t = roundToInt (typeParam->getValue() * (fx::SliceBank::kTypes - 1));
    const int p = std::min ((int) (patParam->getValue() * fx::SliceBank::kPerType), fx::SliceBank::kPerType - 1);
    return t * fx::SliceBank::kPerType + p;
}

int SliceEditor::numSlices() const
{
    const int e = ctx.proc.getState().slots[(size_t) slot].effect;
    if (e < 0)
        return 16;
    const auto& layout = ctx.layout();
    return ctx.proc.hostParameter (layout.indexOf (layout.effectParamId (slot, e, fx::SliceArrangerEffect::Slices)))->getValue() > 0.5f ? 16 : 8;
}

void SliceEditor::resetCurrentPattern()
{
    const int idx = currentPattern();
    auto b = std::make_shared<fx::SliceBank> (bank());
    b->patterns[(size_t) idx] = factory->patterns[(size_t) idx];
    ctx.proc.setSliceBank (slot, b);
    repaint();
}

void SliceEditor::showBankMenu()
{
    PopupMenu menu, load;
    const auto items = plugin::listSliceBanks(); // factory first, then yours
    load.addSectionHeader ("Factory");
    bool userHeader = false;
    for (int i = 0; i < (int) items.size(); ++i)
    {
        if (! items[(size_t) i].factory && ! userHeader)
        {
            load.addSectionHeader ("Yours");
            userHeader = true;
        }
        load.addItem (100 + i, items[(size_t) i].name);
    }
    menu.addSubMenu ("Load bank", load);
    menu.addItem (1, "Save bank as...");
    menu.addSeparator();
    menu.addItem (2, "Reset this pattern to factory");
    menu.addItem (3, "Reset the whole bank to factory");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&bankButton), [this, items] (int id) {
        if (id >= 100 && id - 100 < (int) items.size())
            ctx.proc.loadSliceBankPreset (slot, items[(size_t) (id - 100)].load());
        else if (id == 1)
        {
            ctx.chooser = std::make_unique<FileChooser> ("Save slice bank", Mod8Processor::presetFolder ("Slice"), "*.json");
            ctx.chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
                                      [this, s = slot] (const FileChooser& fc) {
                                          const auto file = jsonFile (fc.getResult());
                                          if (file != File())
                                              saveOrWarn (ctx.proc.createSliceBankPreset (s), file);
                                      });
        }
        else if (id == 2)
            resetCurrentPattern();
        else if (id == 3)
            ctx.proc.setSliceBank (slot, std::make_shared<fx::SliceBank> (*factory));
        repaint();
    });
}

Rectangle<int> SliceEditor::cellBounds (int k) const
{
    const auto area = getLocalBounds().reduced (12).withTrimmedTop (36).withTrimmedBottom (28);
    const int w = area.getWidth() / 16;
    return { area.getX() + k * w, area.getY(), w - 4, area.getHeight() };
}

void SliceEditor::paint (Graphics& g)
{
    const int idx = currentPattern();
    const auto& pat = bank().patterns[(size_t) idx];
    const int slices = numSlices();
    const auto* live = dynamic_cast<const fx::SliceArrangerEffect*> (ctx.proc.getLiveEffect (slot));
    const bool haveAudio = live != nullptr && live->overviewCount() > 0;
    const auto colour = theme::groupColour ("Loop");

    g.setColour (theme::text);
    g.setFont (theme::font (13.0f, true));
    g.drawText (String ("Editing: ") + pat.name + "  (chosen by Type + Pattern)", 12, 10, 500, 22, Justification::centredLeft);

    for (int k = 0; k < 16; ++k)
    {
        const auto cell = cellBounds (k).toFloat();
        const bool used = slices == 16 || k % 2 == 0; // 8 slices: only the even cells play
        theme::drawWell (g, cell, 5.0f);
        const int src = pat.source[(size_t) k];
        const float alpha = used ? 1.0f : 0.3f;
        auto body = cell.reduced (4.0f, 0.0f).withTrimmedTop (40.0f).withTrimmedBottom (6.0f);

        if (haveAudio)
        {
            // Waveform of the slice that plays in this cell (from the captured
            // region): time runs left to right, peaks mirrored around the centre.
            const int bins = fx::SliceArrangerEffect::kOverviewBins;
            const int perSlice = bins / slices;
            const int first = (slices == 16 ? src : src / 2) * perSlice;
            const auto band = body.withSizeKeepingCentre (body.getWidth(), std::min (body.getHeight(), 70.0f));
            const float cy = band.getCentreY(), half = band.getHeight() * 0.5f;
            auto peakAt = [&] (int b) { return std::min (1.0f, live->overviewPeak (first + b) * 1.25f) * half; };
            auto xAt = [&] (int b) { return band.getX() + band.getWidth() * (float) b / (float) (perSlice - 1); };
            Path wave;
            wave.startNewSubPath (xAt (0), cy - peakAt (0));
            for (int b = 1; b < perSlice; ++b)
                wave.lineTo (xAt (b), cy - peakAt (b));
            for (int b = perSlice - 1; b >= 0; --b)
                wave.lineTo (xAt (b), cy + peakAt (b));
            wave.closeSubPath();
            g.setColour (colour.withAlpha (0.25f * alpha));
            g.drawHorizontalLine ((int) cy, band.getX(), band.getRight());
            g.setColour (colour.withAlpha (0.85f * alpha));
            g.fillPath (wave);
        }
        else
        {
            // No audio captured yet: the bar height shows which slice plays.
            const float h = body.getHeight() * (float) (src + 1) / 16.0f;
            g.setColour (colour.withAlpha ((src == k ? 0.45f : 0.85f) * alpha));
            g.fillRoundedRectangle (body.withTop (body.getBottom() - h), 3.0f);
        }

        g.setColour (theme::text.withAlpha (alpha));
        g.setFont (theme::font (13.0f, true));
        g.drawText (String (src + 1), cell.withHeight (22.0f).translated (0.0f, 4.0f), Justification::centred);
        const bool a = (pat.fillA >> k) & 1, b = (pat.fillB >> k) & 1;
        if (a || b)
        {
            g.setFont (theme::font (10.0f, true));
            g.setColour ((a ? theme::accent : Colour (0xff6aa8ff)).withAlpha (alpha));
            g.drawText (a && b ? "A+B" : (a ? "A" : "B"), cell.withY (cell.getY() + 24.0f).withHeight (14.0f), Justification::centred);
        }
    }
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f));
    String hint = "Click: choose the slice. Shift-click: Fill none / A / B. Double-click the Pattern knob: factory pattern.";
    if (! haveAudio)
        hint = "Waveforms appear once the effect has played a region. " + hint;
    if (slices == 8)
        hint = "8 slices: the even cells play. " + hint;
    g.drawFittedText (hint, 12, getHeight() - 26, getWidth() - 24, 18, Justification::centredLeft, 1);
}

void SliceEditor::mouseDown (const MouseEvent& e)
{
    for (int k = 0; k < 16; ++k)
    {
        if (! cellBounds (k).contains (e.getPosition()))
            continue;
        const int idx = currentPattern();
        if (e.mods.isShiftDown())
        {
            auto b = std::make_shared<fx::SliceBank> (bank());
            auto& pat = b->patterns[(size_t) idx];
            const bool a = (pat.fillA >> k) & 1, bb = (pat.fillB >> k) & 1;
            // none -> A -> B -> none
            const uint16_t bit = (uint16_t) (1u << k);
            pat.fillA = (uint16_t) (pat.fillA & ~bit);
            pat.fillB = (uint16_t) (pat.fillB & ~bit);
            if (! a && ! bb)
                pat.fillA |= bit;
            else if (a)
                pat.fillB |= bit;
            ctx.proc.setSliceBank (slot, b);
            repaint();
            return;
        }
        PopupMenu menu;
        menu.addSectionHeader ("Cell " + String (k + 1) + " plays slice");
        const int current = bank().patterns[(size_t) idx].source[(size_t) k];
        for (int s = 0; s < 16; ++s)
            menu.addItem (s + 1, String (s + 1), true, s == current);
        menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cellBounds (k))).withDeletionCheck (*this), [this, idx, k] (int id) {
            if (id <= 0)
                return;
            auto b = std::make_shared<fx::SliceBank> (bank());
            b->patterns[(size_t) idx].source[(size_t) k] = (uint8_t) (id - 1);
            ctx.proc.setSliceBank (slot, b);
            repaint();
        });
        return;
    }
}

} // namespace mod8::gui
