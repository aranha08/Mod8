#include "Pages.h"

#include "EffectLayouts.h"

#include "mod8/core/NoteValue.h"

namespace mod8::gui
{

using namespace juce;
using plugin::ParameterLayout;
using plugin::PluginState;

namespace
{
String percent (float amount)
{
    return (amount >= 0.0f ? "+" : "-") + String (roundToInt (std::abs (amount) * 100.0f)) + "%";
}
} // namespace

// ============================================================ MappingList

namespace
{
constexpr int kMacroRowHeight = 92, kMatrixRowHeight = 84, kRowGap = 8;

const CurveType kCurveChoices[] = { CurveType::Linear,  CurveType::Exponential,  CurveType::Logarithmic, CurveType::SCurve,
                                    CurveType::Steps,   CurveType::DelayedStart, CurveType::EarlyFinish };

const char* shapeTooltip (CurveType t)
{
    switch (t)
    {
        case CurveType::Exponential:
        case CurveType::Logarithmic: return "Curve strength";
        case CurveType::SCurve: return "Steepness";
        case CurveType::Steps: return "Number of steps (2-16)";
        case CurveType::DelayedStart: return "Where the knob starts to act";
        case CurveType::EarlyFinish: return "Where the knob reaches the full depth";
        default: return "";
    }
}
} // namespace

void MappingList::setSlot (int s)
{
    slot = s;
    rows.clear();
    rebuild();
}

void MappingList::setMinimumHeight (int h)
{
    minHeight = h;
    updateSize();
}

void MappingList::updateSize()
{
    int h = 8;
    for (const auto& row : rows)
        h += (row.entry.kind == Mappings::Entry::Kind::Macro ? kMacroRowHeight : kMatrixRowHeight) + kRowGap;
    setSize (getWidth(), std::max (minHeight, h));
    resized();
}

void MappingList::updateRow (Row& row)
{
    const auto& e = row.entry;
    if (! row.depth->isMouseButtonDown())
        row.depth->setValue (e.amount, dontSendNotification);
    if (row.curve != nullptr)
    {
        int id = 0;
        for (int i = 0; i < (int) std::size (kCurveChoices); ++i)
            if (kCurveChoices[i] == e.curve.type)
                id = i + 1;
        if (id == 0 && row.curve->getNumItems() == (int) std::size (kCurveChoices))
            row.curve->addItem ("Custom", 99);
        if (! row.curve->isPopupActive())
            row.curve->setSelectedId (id == 0 ? 99 : id, dontSendNotification);
        row.shape->setVisible (e.curve.type != CurveType::Linear && e.curve.type != CurveType::Custom);
        row.shape->setTooltip (shapeTooltip (e.curve.type));
        if (! row.shape->isMouseButtonDown())
            row.shape->setValue (e.curve.shape, dontSendNotification);
    }
    if (row.polarity != nullptr)
        row.polarity->setButtonText (e.unipolar ? "Unipolar" : "Bipolar");
}

void MappingList::rebuild()
{
    auto entries = Mappings::forSlot (ctx.proc, slot);

    // Same mappings as before: update in place (never interrupt a drag).
    bool same = entries.size() == rows.size();
    for (size_t i = 0; same && i < entries.size(); ++i)
        same = entries[i].kind == rows[i].entry.kind && entries[i].matrixIndex == rows[i].entry.matrixIndex
               && entries[i].param == rows[i].entry.param && entries[i].source == rows[i].entry.source;
    if (same)
    {
        for (size_t i = 0; i < entries.size(); ++i)
        {
            rows[i].entry = entries[i];
            updateRow (rows[i]);
        }
        repaint();
        return;
    }

    rows.clear();
    for (auto& e : entries)
    {
        Row row;
        row.entry = e;
        const size_t idx = rows.size();
        row.depth = std::make_unique<Slider> (Slider::LinearHorizontal, Slider::NoTextBox);
        row.depth->setRange (-1.0, 1.0, 0.0);
        row.depth->getProperties().set ("bipolar", true);
        row.depth->setColour (Slider::trackColourId, e.colour);
        row.depth->setDoubleClickReturnValue (true, 0.0);
        row.depth->onDragStart = [this] { ctx.proc.beginUndoStep(); };
        row.depth->onDragEnd = [this] { ctx.proc.endUndoStep(); };
        row.depth->onValueChange = [this, idx] {
            if (idx < rows.size())
                Mappings::setAmount (ctx.proc, rows[idx].entry, (float) rows[idx].depth->getValue());
        };
        row.remove = std::make_unique<TextButton> ("x");
        row.remove->setTooltip ("Remove this mapping");
        row.remove->onClick = [this, idx] {
            if (idx < rows.size())
            {
                const auto entry = rows[idx].entry;
                MessageManager::callAsync ([safe = SafePointer<MappingList> (this), entry] {
                    if (safe != nullptr)
                        Mappings::remove (safe->ctx.proc, entry);
                });
            }
        };
        addAndMakeVisible (*row.depth);
        addAndMakeVisible (*row.remove);

        if (e.kind == Mappings::Entry::Kind::Macro)
        {
            row.curve = std::make_unique<ComboBox>();
            for (int i = 0; i < (int) std::size (kCurveChoices); ++i)
                row.curve->addItem (Mappings::curveName (kCurveChoices[i]), i + 1);
            row.curve->setTooltip ("How the main knob's travel is shaped for this parameter");
            row.curve->onChange = [this, idx] {
                const int id = idx < rows.size() ? rows[idx].curve->getSelectedId() : 0;
                if (id >= 1 && id <= (int) std::size (kCurveChoices))
                    Mappings::setCurve (ctx.proc, rows[idx].entry, kCurveChoices[id - 1], rows[idx].entry.curve.shape);
            };
            row.shape = std::make_unique<Slider> (Slider::LinearHorizontal, Slider::NoTextBox);
            row.shape->setRange (0.0, 1.0, 0.0);
            row.shape->setDoubleClickReturnValue (true, 0.5);
            row.shape->onDragStart = [this] { ctx.proc.beginUndoStep(); };
            row.shape->onDragEnd = [this] { ctx.proc.endUndoStep(); };
            row.shape->onValueChange = [this, idx] {
                if (idx < rows.size())
                    Mappings::setCurve (ctx.proc, rows[idx].entry, rows[idx].entry.curve.type, (float) rows[idx].shape->getValue());
            };
            addAndMakeVisible (*row.curve);
            addChildComponent (*row.shape);
        }
        else
        {
            row.polarity = std::make_unique<TextButton>();
            row.polarity->setTooltip ("Unipolar: moves the parameter one way. Bipolar: around its value");
            row.polarity->onClick = [this, idx] {
                if (idx < rows.size())
                    Mappings::setUnipolar (ctx.proc, rows[idx].entry, ! rows[idx].entry.unipolar);
            };
            addAndMakeVisible (*row.polarity);
        }
        updateRow (row);
        rows.push_back (std::move (row));
    }
    updateSize();
    repaint();
}

void MappingList::paint (Graphics& g)
{
    if (rows.empty())
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        g.drawText ("Nothing mapped yet.", 4, 8, getWidth() - 8, 20, Justification::centredLeft);
    }

    for (const auto& row : rows)
    {
        const auto box = row.box.toFloat();
        theme::drawWell (g, box, 7.0f);
        auto top = Rectangle<float> (box.getX() + 8.0f, box.getY() + 8.0f, box.getWidth() - 48.0f, 20.0f);
        const float chipW = (float) GlyphArrangement::getStringWidthInt (Font (theme::font (11.0f)), row.entry.sourceName) + 14.0f;
        const auto chip = top.removeFromLeft (chipW);
        g.setColour (row.entry.colour);
        g.drawRoundedRectangle (chip.reduced (0.5f), 9.0f, 1.0f);
        g.setFont (theme::font (11.0f));
        g.drawText (row.entry.sourceName, chip, Justification::centred);
        g.setColour (theme::textDim);
        g.drawText ("->", top.removeFromLeft (24.0f), Justification::centred);
        g.setColour (theme::text);
        g.setFont (theme::font (12.0f, true));
        g.drawText (row.entry.targetName, top, Justification::centredLeft);
        g.setFont (theme::font (11.0f));
        g.drawText (percent ((float) row.depth->getValue()), row.depth->getRight() + 4, row.depth->getY() - 2, 40, 20,
                    Justification::centredRight);

        if (row.entry.kind == Mappings::Entry::Kind::Macro)
        {
            // Curve preview: knob position (x) -> share of the depth (y).
            const auto pr = row.preview.toFloat();
            g.setColour (theme::background);
            g.fillRoundedRectangle (pr, 3.0f);
            Path curve;
            for (int i = 0; i <= 32; ++i)
            {
                const float x = (float) i / 32.0f;
                const float y = row.entry.curve.apply (x);
                const Point<float> pt (pr.getX() + 2.0f + x * (pr.getWidth() - 4.0f), pr.getBottom() - 2.0f - y * (pr.getHeight() - 4.0f));
                if (i == 0)
                    curve.startNewSubPath (pt);
                else
                    curve.lineTo (pt);
            }
            g.setColour (row.entry.colour);
            g.strokePath (curve, PathStrokeType (1.5f));
        }
    }
}

void MappingList::resized()
{
    int y = 4;
    for (auto& row : rows)
    {
        const bool macro = row.entry.kind == Mappings::Entry::Kind::Macro;
        row.box = { 0, y, getWidth(), macro ? kMacroRowHeight : kMatrixRowHeight };
        row.remove->setBounds (row.box.getRight() - 32, row.box.getY() + 7, 24, 22);
        row.depth->setBounds (row.box.getX() + 8, row.box.getY() + 34, row.box.getWidth() - 60, 16);
        auto bottom = Rectangle<int> (row.box.getX() + 8, row.depth->getBottom() + 6, row.box.getWidth() - 16, 24);
        if (macro)
        {
            row.curve->setBounds (bottom.removeFromLeft (128));
            row.preview = bottom.removeFromRight (40).withSizeKeepingCentre (40, 22);
            bottom.removeFromRight (8);
            row.shape->setBounds (bottom.reduced (6, 4));
        }
        else
        {
            row.polarity->setBounds (bottom.removeFromLeft (86).withHeight (20));
        }
        y += row.box.getHeight() + kRowGap;
    }
}

// ============================================================ EditPage

EditPage::EditPage (EditorContext& c)
    : Page (c), mappings (c), rhythmEditor (c), sliceEditor (c)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto& t = slotTabs[(size_t) s];
        t.setRadioGroupId (10);
        t.setClickingTogglesState (true);
        t.setColour (TextButton::buttonColourId, theme::panelBottom);
        t.setColour (TextButton::buttonOnColourId, Colour (0xff2c2f37));
        t.setColour (TextButton::textColourOnId, theme::text);
        onSelected (t, [this, s] { setSlot (s); });
        addAndMakeVisible (t);
    }
    advancedToggle.onClick = [this] {
        advancedOpen = ! advancedOpen;
        builtEffect = -2; // relayout
        rebuild();
    };
    addAndMakeVisible (advancedToggle);
    mappingsView.setViewedComponent (&mappings, false);
    mappingsView.setScrollBarsShown (true, false);
    mappingsView.setScrollBarThickness (8);
    addAndMakeVisible (mappingsView);

    // Header row: bypass lamp, effect, preset, random.
    lamp.setTooltip ("Bypass (lit = on)");
    addAndMakeVisible (lamp);
    effectButton.setTooltip ("Choose the effect in this slot");
    effectButton.onClick = [this] { showEffectMenu (ctx, slot, effectButton); };
    presetButton.setTooltip ("Load or save a preset for this effect");
    presetButton.onClick = [this] { showEffectPresetMenu (ctx, slot, presetButton); };
    randomButton.setTooltip ("Randomise this slot's parameters. Shift: subtle. Alt: also change the effect");
    randomButton.onClick = [this] {
        const auto mods = ModifierKeys::getCurrentModifiers();
        ctx.proc.randomizeSlot (slot, mods.isShiftDown(), mods.isAltDown());
    };
    for (auto* b : { &effectButton, &presetButton, &randomButton })
    {
        b->setColour (TextButton::buttonColourId, theme::well);
        addAndMakeVisible (*b);
    }
    addChildComponent (rhythmEditor);
    addChildComponent (sliceEditor);

    slotMix.setShowText (false, false);
    slotMix.setTooltip ("Slot mix");
    addAndMakeVisible (slotMix);

    syncButton.setColour (TextButton::buttonColourId, theme::well);
    syncButton.onClick = [this] { showSyncMenu(); };
    addAndMakeVisible (syncButton);

    threshold.setSliderStyle (Slider::LinearHorizontal);
    threshold.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    threshold.setRange (0.0, 1.0, 0.01);
    threshold.setTooltip ("Activation threshold: the knob must pass this before loop-type effects switch on");
    threshold.onDragStart = [this] { ctx.proc.beginUndoStep(); };
    threshold.onDragEnd = [this] { ctx.proc.endUndoStep(); };
    threshold.onValueChange = [this] {
        const float v = (float) threshold.getValue();
        ctx.proc.modifyState ("Threshold", [this, v] (PluginState& s) { s.slots[(size_t) slot].activationThreshold = v; });
        repaint (stripArea);
    };
    addAndMakeVisible (threshold);

    for (auto* b : { &tailCut, &tailRing })
    {
        b->setRadioGroupId (11);
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    onSelected (tailCut, [this] { ctx.proc.modifyState ("Tail", [this] (PluginState& s) { s.slots[(size_t) slot].tailMode = TailMode::Cut; }); });
    onSelected (tailRing, [this] { ctx.proc.modifyState ("Tail", [this] (PluginState& s) { s.slots[(size_t) slot].tailMode = TailMode::RingOut; }); });

    for (auto* b : { &srcPlugin, &srcChain })
    {
        b->setRadioGroupId (12);
        b->setClickingTogglesState (true);
        addChildComponent (*b);
    }
    auto setSource = [this] (float v) {
        const int e = ctx.proc.getState().slots[(size_t) slot].effect;
        if (e < 0 || sourceParam < 0)
            return;
        auto* p = ctx.proc.hostParameter (ctx.layout().effectParamIndex (slot, e, sourceParam));
        p->beginChangeGesture();
        p->setValueNotifyingHost (v);
        p->endChangeGesture();
    };
    onSelected (srcPlugin, [setSource] { setSource (0.0f); });
    onSelected (srcChain, [setSource] { setSource (1.0f); });
    srcPlugin.setTooltip ("Record from the plugin input (shared buffer)");
    srcChain.setTooltip ("Record what reaches this slot (hears the effects before it)");

    setSlot (0);
}

void EditPage::setSlot (int s)
{
    slot = jlimit (0, kNumSlots - 1, s);
    slotTabs[(size_t) slot].setToggleState (true, dontSendNotification);
    mappings.setSlot (slot);
    mappingsView.setViewPosition (0, 0);
    lampAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (ctx.params(), ParameterLayout::slotBypassId (slot), lamp);
    builtSlot = -1;
    rebuild();
}

bool EditPage::hasPatternEditor() const
{
    const int e = ctx.proc.getState().slots[(size_t) slot].effect;
    if (e < 0)
        return false;
    const String id = ctx.layout().effectInfo (e).typeId;
    return id.startsWith ("mod8.rhythm.") || id == "mod8.slicearranger";
}

void EditPage::makeControl (std::vector<Control>& list, int effect, int p, bool main)
{
    const auto& desc = ctx.layout().prototype (effect).params()[(size_t) p];
    const int layoutIndex = ctx.layout().effectParamIndex (slot, effect, p);
    Control c;
    c.param = p;
    auto accepts = [this] (const DragSource& d) { return d.kind == DragSource::Kind::Lfo || d.index == slot; };
    auto dropped = [this, p] (const DragSource& d) { Mappings::dropOnParam (ctx.proc, d, slot, p); };
    auto menu = [this, layoutIndex] { ctx.paramMenu (layoutIndex); };

    if (desc.choiceNames != nullptr && desc.isDiscrete())
    {
        c.choice = std::make_unique<ParamChoice>();
        c.choice->attach (*ctx.proc.hostParameter (layoutIndex), desc);
        c.choice->setLabel (desc.name);
        c.choice->acceptsDrop = accepts;
        c.choice->onDrop = dropped;
        c.choice->onRightClick = menu;
    }
    else
    {
        c.knob = std::make_unique<ParamKnob>();
        c.knob->attach (ctx.params(), ctx.layout().effectParamId (slot, effect, p));
        c.knob->setLabel (desc.name);
        c.knob->setMaxKnobSize (main ? (hasPatternEditor() ? 56 : 84) : 48);
        c.knob->setArcColour (theme::text);
        c.knob->setBipolar (desc.minValue < 0.0f && desc.maxValue > 0.0f);
        c.knob->acceptsDrop = accepts;
        c.knob->onDrop = dropped;
        c.knob->onRightClick = menu;

        // Drag a ring's handle to change that mapping's depth.
        const size_t index = list.size();
        auto* l = &list;
        c.knob->onRingDragStart = [this] (int) { ctx.proc.beginUndoStep(); };
        c.knob->onRingDragEnd = [this] (int) { ctx.proc.endUndoStep(); };
        c.knob->onRingDrag = [this, l, index, layoutIndex] (int ring, float norm) {
            if (index >= l->size() || ring >= (int) (*l)[index].ringEntries.size())
                return;
            // The handle sits at base + depth for every kind of mapping, so
            // dragging it past the knob's own value flips the depth negative.
            const auto& entry = (*l)[index].ringEntries[(size_t) ring];
            const float base = ctx.proc.hostParameter (layoutIndex)->getValue();
            Mappings::setAmount (ctx.proc, entry, jlimit (-1.0f, 1.0f, norm - base));
        };

        // Double-click on a pattern knob: back to the factory version.
        const String typeId = ctx.layout().effectInfo (effect).typeId;
        if (String (desc.id) == "pattern" && typeId.startsWith ("mod8.rhythm."))
        {
            c.knob->setDoubleClickAction ([this] { rhythmEditor.resetOrder(); });
            c.knob->setTooltip ("Pattern (through the knob order). Double-click: factory knob order");
        }
        else if (String (desc.id) == "pattern" && typeId == "mod8.slicearranger")
        {
            c.knob->setDoubleClickAction ([this] { sliceEditor.resetCurrentPattern(); });
            c.knob->setTooltip ("Pattern. Double-click: this pattern back to factory");
        }
    }
    addAndMakeVisible (c.component());
    list.push_back (std::move (c));
}

void EditPage::decorate (Control& c, int effect)
{
    const float base = ctx.proc.hostParameter (ctx.layout().effectParamIndex (slot, effect, c.param))->getValue();
    if (c.knob != nullptr)
        c.ringEntries = Mappings::decorate (ctx.proc, slot, c.param, base, *c.knob);
    else
        c.choice->setChips (Mappings::chipsFor (ctx.proc, slot, c.param));
    c.lastBase = base;
}

void EditPage::rebuild()
{
    const auto& st = ctx.proc.getState();
    const auto& slotState = st.slots[(size_t) slot];
    const int e = slotState.effect;

    for (int s = 0; s < kNumSlots; ++s)
    {
        slotTabs[(size_t) s].setButtonText (String (s + 1) + "  " + ctx.slotEffectName (s));
        slotTabs[(size_t) s].setColour (TextButton::textColourOffId, ctx.slotColour (s).withAlpha (0.85f));
    }

    if (builtSlot != slot || builtEffect != e)
    {
        if (builtSlot != slot || (builtEffect != e && builtEffect != -2))
            advancedOpen = ! hasPatternEditor(); // pattern editors need the room
        mainKnobs.clear();
        advancedKnobs.clear();
        sourceParam = -1;
        if (e >= 0)
        {
            const auto& proto = ctx.layout().prototype (e);
            const auto descs = proto.params();
            const auto* mainList = mainParamsFor (ctx.layout().effectInfo (e).typeId);
            auto indexOf = [&descs] (const String& id) {
                for (int p = 0; p < (int) descs.size(); ++p)
                    if (id == descs[(size_t) p].id)
                        return p;
                return -1;
            };
            std::vector<bool> isMain (descs.size(), false);
            if (mainList != nullptr)
                for (const auto& id : *mainList)
                    if (const int p = indexOf (id); p >= 0)
                    {
                        isMain[(size_t) p] = true;
                        makeControl (mainKnobs, e, p, true);
                    }
            int advancedCount = 0;
            for (int p = 0; p < (int) descs.size(); ++p)
            {
                if (String (descs[(size_t) p].id) == "source")
                {
                    sourceParam = p; // shown in the slot strip
                    continue;
                }
                const bool main = mainList != nullptr ? isMain[(size_t) p] : ! proto.isAdvancedParam ((size_t) p);
                if (mainList == nullptr && main)
                    makeControl (mainKnobs, e, p, true);
                if (main)
                    continue;
                ++advancedCount;
                if (advancedOpen)
                    makeControl (advancedKnobs, e, p, false);
            }
            advancedToggle.setButtonText ((advancedOpen ? "v  Advanced (" : ">  Advanced (") + String (advancedCount) + ")");
            advancedToggle.setVisible (advancedCount > 0);
        }
        else
        {
            advancedToggle.setVisible (false);
        }

        const String typeId = e >= 0 ? String (ctx.layout().effectInfo (e).typeId) : String();
        rhythmEditor.setVisible (typeId.startsWith ("mod8.rhythm."));
        sliceEditor.setVisible (typeId == "mod8.slicearranger");
        if (rhythmEditor.isVisible())
            rhythmEditor.setSlot (slot, typeId == "mod8.rhythm.volume" ? 0 : (typeId == "mod8.rhythm.filter" ? 1 : 2));
        if (sliceEditor.isVisible())
            sliceEditor.setSlot (slot);

        slotMix.attach (ctx.params(), ParameterLayout::slotMixId (slot));
        slotMix.onRightClick = [this] { ctx.paramMenu (ctx.layout().indexOf (ParameterLayout::slotMixId (slot))); };
        macroHandle = std::make_unique<DragHandle> (DragSource::macro (slot), theme::accent);
        macroHandle->setTooltip ("Drag onto a parameter to map this slot's main knob to it");
        addAndMakeVisible (*macroHandle);
        builtSlot = slot;
        builtEffect = e;
        resized();
    }

    for (auto* list : { &mainKnobs, &advancedKnobs })
        for (auto& c : *list)
            decorate (c, e);
    mappings.rebuild();
    if (rhythmEditor.isVisible())
        rhythmEditor.rebuild();
    if (sliceEditor.isVisible())
        sliceEditor.rebuild();

    effectButton.setButtonText (e >= 0 ? ctx.slotEffectName (slot) + "  v" : String ("Empty slot  v"));
    effectButton.setColour (TextButton::textColourOffId, ctx.slotColour (slot));
    presetButton.setButtonText ("Preset: " + ctx.slotPresetName (slot));
    presetButton.setEnabled (e >= 0);
    randomButton.setEnabled (e >= 0);
    syncButton.setButtonText ("Key Sync " + noteName (slotState.keySync));
    if (! threshold.isMouseButtonDown())
        threshold.setValue (slotState.activationThreshold, dontSendNotification);
    tailCut.setToggleState (slotState.tailMode == TailMode::Cut, dontSendNotification);
    tailRing.setToggleState (slotState.tailMode == TailMode::RingOut, dontSendNotification);
    srcPlugin.setVisible (sourceParam >= 0);
    srcChain.setVisible (sourceParam >= 0);
    if (sourceParam >= 0)
    {
        const bool chain = ctx.proc.hostParameter (ctx.layout().effectParamIndex (slot, e, sourceParam))->getValue() > 0.5f;
        srcPlugin.setToggleState (! chain, dontSendNotification);
        srcChain.setToggleState (chain, dontSendNotification);
    }
    repaint();
}

void EditPage::refresh()
{
    const auto& engineSlot = ctx.proc.getEngine().getSlot (slot);
    const bool audible = engineSlot.isAudible();
    const int e = ctx.proc.getState().slots[(size_t) slot].effect;
    for (auto* list : { &mainKnobs, &advancedKnobs })
        for (auto& c : *list)
        {
            if (c.knob != nullptr)
                c.knob->setLiveValue (audible ? engineSlot.getLiveValue (c.param) : -1.0f);
            const float base = ctx.proc.hostParameter (ctx.layout().effectParamIndex (slot, e, c.param))->getValue();
            if (base != c.lastBase) // rings follow the knob while it is turned
                decorate (c, e);
        }
    if (sourceParam >= 0 && e >= 0) // the host may automate it
    {
        const bool chain = ctx.proc.hostParameter (ctx.layout().effectParamIndex (slot, e, sourceParam))->getValue() > 0.5f;
        if (chain != srcChain.getToggleState())
            (chain ? srcChain : srcPlugin).setToggleState (true, dontSendNotification);
    }
    if (sliceEditor.isVisible())
        sliceEditor.refresh(); // follows Type + Pattern and the captured audio
}

void EditPage::showSyncMenu()
{
    PopupMenu menu;
    const auto current = ctx.proc.getState().slots[(size_t) slot].keySync.toIndex();
    for (int i = 0; i < NoteValue::kNumChoices; ++i)
        menu.addItem (i + 1, noteName (NoteValue::fromIndex (i)), true, i == current);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&syncButton), [this] (int id) {
        if (id > 0)
            ctx.proc.modifyState ("Key Sync", [this, id] (PluginState& s) { s.slots[(size_t) slot].keySync = NoteValue::fromIndex (id - 1); });
    });
}

void EditPage::paint (Graphics& g)
{
    const int e = ctx.proc.getState().slots[(size_t) slot].effect;

    theme::drawPanel (g, mainArea.toFloat());
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f));
    if (e < 0)
        g.drawText ("This slot is empty: pick an effect with the button above.", mainArea.reduced (16), Justification::centred);

    if (advancedToggle.isVisible())
        theme::drawPanel (g, advancedArea.toFloat());

    if (hasPatternEditor())
    {
        theme::drawPanel (g, displayArea.toFloat());
    }
    else
    {
        Path dashed;
        dashed.addRoundedRectangle (displayArea.toFloat().reduced (0.5f), 10.0f);
        const float dashes[] = { 5.0f, 4.0f };
        PathStrokeType (1.0f).createDashedStroke (dashed, dashed, dashes, 2);
        g.setColour (Colour (0xff3a3d45));
        g.fillPath (dashed);
        g.setColour (theme::textDim);
        g.drawFittedText ("Effect display area", displayArea.reduced (12), Justification::centred, 2);
    }

    // Mappings panel.
    theme::drawPanel (g, mappingsArea.toFloat());
    g.setColour (theme::text);
    g.setFont (theme::font (13.0f, true));
    g.drawText ("Mappings in slot " + String (slot + 1), mappingsArea.getX() + 14, mappingsArea.getY() + 10, 220, 20, Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f));
    g.drawFittedText ("Drag an LFO, the envelope or the main-knob handle onto a parameter. Drag a ring's dot to set the depth; past the "
                      "knob's value it turns negative.",
                      mappingsArea.getX() + 14, mappingsArea.getBottom() - 42, mappingsArea.getWidth() - 28, 34, Justification::topLeft, 2);

    // Slot strip.
    theme::drawPanel (g, stripArea.toFloat());
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f));
    g.drawText ("Mix", slotMix.getRight() + 4, stripArea.getY(), 30, stripArea.getHeight(), Justification::centredLeft);
    g.drawText ("Threshold " + String (roundToInt (threshold.getValue() * 100.0)) + "%", threshold.getX() - 104, stripArea.getY(), 100,
                stripArea.getHeight(), Justification::centredRight);
    g.drawText ("Tail", tailCut.getX() - 40, stripArea.getY(), 36, stripArea.getHeight(), Justification::centredRight);
    if (srcPlugin.isVisible())
        g.drawText ("Source", srcPlugin.getX() - 56, stripArea.getY(), 52, stripArea.getHeight(), Justification::centredRight);
    if (macroHandle != nullptr)
        g.drawText ("Main knob", macroHandle->getX() - 72, stripArea.getY(), 68, stripArea.getHeight(), Justification::centredRight);
}

void EditPage::resized()
{
    auto r = getLocalBounds().reduced (16, 0).withTrimmedTop (12);
    auto tabsRow = r.removeFromTop (36);
    const int tw = (tabsRow.getWidth() - 6 * 7) / 8;
    for (int s = 0; s < kNumSlots; ++s)
        slotTabs[(size_t) s].setBounds (tabsRow.getX() + s * (tw + 6), tabsRow.getY(), tw, tabsRow.getHeight());
    r.removeFromTop (12);

    stripArea = r.removeFromBottom (52);
    r.removeFromBottom (12);
    mappingsArea = r.removeFromRight (340);
    r.removeFromRight (12);
    const auto listArea = mappingsArea.reduced (10, 0).withTrimmedTop (36).withTrimmedBottom (48);
    mappingsView.setBounds (listArea);
    mappings.setSize (listArea.getWidth() - 10, mappings.getHeight());
    mappings.setMinimumHeight (listArea.getHeight());

    const bool compact = hasPatternEditor();
    mainArea = r.removeFromTop (compact ? 160 : 212);
    titleArea = mainArea.reduced (16, 10).withHeight (26);
    {
        auto t = titleArea;
        lamp.setBounds (t.removeFromLeft (26));
        t.removeFromLeft (6);
        effectButton.setBounds (t.removeFromLeft (220));
        t.removeFromLeft (8);
        presetButton.setBounds (t.removeFromLeft (220));
        randomButton.setBounds (t.removeFromRight (76));
    }
    auto knobsArea = mainArea.reduced (16, 0).withTrimmedTop (compact ? 42 : 46).withTrimmedBottom (8);
    const int mainCols = 6, cw = knobsArea.getWidth() / mainCols;
    for (size_t i = 0; i < mainKnobs.size(); ++i)
        mainKnobs[i].component().setBounds (knobsArea.getX() + (int) i * cw, knobsArea.getY(), cw - 8, knobsArea.getHeight());
    r.removeFromTop (12);

    if (advancedToggle.isVisible())
    {
        advancedArea = r.removeFromTop (advancedOpen ? 132 : 46);
        advancedToggle.setBounds (advancedArea.getX() + 10, advancedArea.getY() + 8, 160, 28);
        auto advKnobs = advancedArea.reduced (16, 0).withTrimmedTop (40).withTrimmedBottom (8);
        const int cols = std::max (8, (int) advancedKnobs.size());
        const int aw = advKnobs.getWidth() / cols;
        for (size_t i = 0; i < advancedKnobs.size(); ++i)
            advancedKnobs[i].component().setBounds (advKnobs.getX() + (int) i * aw, advKnobs.getY(), aw - 6, advKnobs.getHeight());
        r.removeFromTop (12);
    }
    else
    {
        advancedArea = {};
    }
    displayArea = r;
    rhythmEditor.setBounds (displayArea);
    sliceEditor.setBounds (displayArea);

    auto s = stripArea.reduced (14, 10);
    slotMix.setBounds (s.removeFromLeft (32));
    s.removeFromLeft (40);
    syncButton.setBounds (s.removeFromLeft (130));
    s.removeFromLeft (114);
    threshold.setBounds (s.removeFromLeft (120));
    s.removeFromLeft (46);
    tailCut.setBounds (s.removeFromLeft (56));
    s.removeFromLeft (4);
    tailRing.setBounds (s.removeFromLeft (80));
    s.removeFromLeft (64);
    srcPlugin.setBounds (s.removeFromLeft (84));
    s.removeFromLeft (4);
    srcChain.setBounds (s.removeFromLeft (64));
    if (macroHandle != nullptr)
        macroHandle->setBounds (s.removeFromRight (30).withSizeKeepingCentre (30, 24));
}

} // namespace mod8::gui
