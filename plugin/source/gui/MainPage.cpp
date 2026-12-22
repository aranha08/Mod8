#include "Pages.h"

#include "../FactoryLibrary.h"
#include "../GlobalDefaults.h"

#include <map>

#include "mod8/core/NoteValue.h"

namespace mod8::gui
{

using namespace juce;
using plugin::Mod8Processor;
using plugin::ParameterLayout;
using plugin::PluginState;

namespace
{
void styleSmallButton (TextButton& b)
{
    b.setColour (TextButton::buttonColourId, Colour (0xff1f2126));
}
} // namespace

// ============================================================ context

Colour EditorContext::slotColour (int slot) const
{
    const int e = proc.getState().slots[(size_t) slot].effect;
    return e < 0 ? theme::textDim : theme::groupColour (layout().effectInfo (e).group);
}

String EditorContext::slotEffectName (int slot) const
{
    const int e = proc.getState().slots[(size_t) slot].effect;
    return e < 0 ? String ("Empty") : String (layout().effectInfo (e).displayName);
}

// ============================================================ LampButton

void LampButton::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    const float d = std::min (r.getWidth(), r.getHeight());
    const auto lamp = Rectangle<float> (d, d).withCentre (r.getCentre());
    const bool lit = ! getToggleState(); // toggled = bypassed
    ColourGradient grad (lit ? theme::lampOn : Colour (0xff3a3d44), lamp.getX() + d * 0.4f, lamp.getY() + d * 0.35f,
                         Colour (0xff1a1b1f), lamp.getRight(), lamp.getBottom(), true);
    g.setGradientFill (grad);
    g.fillEllipse (lamp);
    g.setColour (theme::panelEdge);
    g.drawEllipse (lamp, 1.0f);
    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.15f));
        g.drawEllipse (lamp.expanded (1.5f), 1.5f);
    }
}

// ============================================================ HeaderBar

HeaderBar::HeaderBar (EditorContext& c) : Page (c)
{
    const char* names[] = { "Main", "Edit", "Routing", "Morph", "Settings" };
    for (int i = 0; i < 5; ++i)
    {
        auto& t = tabs[(size_t) i];
        t.setButtonText (names[i]);
        t.setRadioGroupId (1);
        t.setClickingTogglesState (true);
        t.setColour (TextButton::buttonColourId, Colours::transparentBlack);
        t.setColour (TextButton::buttonOnColourId, Colour (0xff2c2f37));
        t.setColour (TextButton::textColourOnId, theme::text);
        t.setColour (TextButton::textColourOffId, theme::textDim);
        onSelected (t, [this, i] { ctx.showPage (i); });
        addAndMakeVisible (t);
    }
    for (auto* b : { &presetPrev, &presetNext, &presetName, &browse, &random, &undo, &redo })
    {
        styleSmallButton (*b);
        addAndMakeVisible (*b);
    }
    presetName.setColour (TextButton::buttonColourId, theme::well);
    presetPrev.onClick = [this] { stepPreset (-1); };
    presetNext.onClick = [this] { stepPreset (1); };
    presetName.onClick = [this] { showPresetMenu(); };
    presetName.setTooltip ("Presets: factory categories, yours and favourites");
    browse.setTooltip ("Open the preset browser");
    browse.onClick = [this] {
        if (ctx.showBrowser)
            ctx.showBrowser();
    };
    favourite.setTooltip ("Mark this preset as a favourite");
    favourite.onClick = [this] {
        const auto key = ctx.proc.getState().presetKey;
        if (key.isNotEmpty())
            plugin::setFavourite (key, ! plugin::isFavourite (key));
        ++ctx.guiVersion;
    };
    addAndMakeVisible (favourite);
    random.setTooltip ("Randomise all slots. Shift: subtle. Alt: also change the effect types");
    random.onClick = [this] {
        const auto mods = ModifierKeys::getCurrentModifiers();
        ctx.proc.randomizeAll (mods.isShiftDown(), mods.isAltDown());
    };
    undo.onClick = [this] { ctx.proc.undo(); };
    redo.onClick = [this] { ctx.proc.redo(); };

    for (auto* b : { &live, &quality })
    {
        b->setRadioGroupId (2);
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    live.setTooltip ("Zero latency, for live playing");
    quality.setTooltip ("Small fixed latency, best sound");
    onSelected (live, [this] { ctx.proc.modifyState ("Live mode", [] (PluginState& s) { s.settings.quality = QualityMode::Live; }); });
    onSelected (quality, [this] { ctx.proc.modifyState ("Quality mode", [] (PluginState& s) { s.settings.quality = QualityMode::Quality; }); });
    tabs[0].setToggleState (true, dontSendNotification);
}

void HeaderBar::setActivePage (int page) { tabs[(size_t) page].setToggleState (true, dontSendNotification); }

void HeaderBar::rebuild()
{
    const bool q = ctx.proc.getState().settings.quality == QualityMode::Quality;
    live.setToggleState (! q, dontSendNotification);
    quality.setToggleState (q, dontSendNotification);
    refresh();
    const auto& st = ctx.proc.getState();
    presetName.setButtonText (st.presetName.isNotEmpty() ? st.presetName : String ("Init"));
    favourite.setEnabled (st.presetKey.isNotEmpty());
    favourite.setToggleState (st.presetKey.isNotEmpty() && plugin::isFavourite (st.presetKey), dontSendNotification);
}

void HeaderBar::refresh()
{
    undo.setEnabled (ctx.proc.canUndo());
    redo.setEnabled (ctx.proc.canRedo());
    tabs[2].setButtonText (ctx.proc.anySolo() ? "Routing (solo)" : "Routing");
}

void HeaderBar::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff22242a), r.getTopLeft(), Colour (0xff191a1f), r.getBottomLeft(), false));
    g.fillRect (r);
    g.setColour (Colour (0xff070809));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, r.getWidth());
    g.setFont (theme::font (20.0f, true));
    g.setColour (theme::text);
    g.drawText ("MOD", 16, 0, 60, getHeight(), Justification::centredLeft);
    g.setColour (theme::accent);
    g.drawText ("8", 62, 0, 20, getHeight(), Justification::centredLeft);
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    r.removeFromLeft (100);
    for (auto& t : tabs)
    {
        t.setBounds (r.removeFromLeft (80));
        r.removeFromLeft (4);
    }
    quality.setBounds (r.removeFromRight (70));
    live.setBounds (r.removeFromRight (52));
    r.removeFromRight (12);
    redo.setBounds (r.removeFromRight (50));
    r.removeFromRight (6);
    undo.setBounds (r.removeFromRight (50));
    r.removeFromRight (6);
    random.setBounds (r.removeFromRight (72));
    r.removeFromRight (12);
    favourite.setBounds (r.removeFromRight (30));
    r.removeFromRight (4);
    presetNext.setBounds (r.removeFromRight (30));
    presetName.setBounds (r.removeFromRight (200));
    presetPrev.setBounds (r.removeFromRight (30));
    r.removeFromRight (6);
    browse.setBounds (r.removeFromRight (66));
}

void HeaderBar::stepPreset (int delta)
{
    auto list = plugin::listGlobalPresets();
    if (plugin::GlobalDefaults::stepFavouritesOnly())
    {
        const auto favs = plugin::favourites();
        std::vector<plugin::PresetItem> only;
        for (const auto& item : list)
            if (favs.contains (item.key))
                only.push_back (item);
        if (! only.empty())
            list = std::move (only);
    }
    if (list.empty())
        return;
    int idx = -1;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].key == ctx.proc.getState().presetKey)
            idx = i;
    idx = idx < 0 ? (delta > 0 ? 0 : (int) list.size() - 1) : (idx + delta + (int) list.size()) % (int) list.size();
    const auto& item = list[(size_t) idx];
    ctx.proc.loadGlobalPreset (item.load(), item.key, item.name);
}

void HeaderBar::showPresetMenu()
{
    const auto list = plugin::listGlobalPresets();
    const auto favs = plugin::favourites();
    const auto currentKey = ctx.proc.getState().presetKey;
    PopupMenu menu, favMenu;
    std::map<String, PopupMenu> byCategory;
    StringArray order;
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& item = list[(size_t) i];
        const bool tick = item.key == currentKey;
        if (! byCategory.count (item.category))
            order.add (item.category);
        byCategory[item.category].addItem (100 + i, item.name, true, tick);
        if (favs.contains (item.key))
            favMenu.addItem (100 + i, item.name, true, tick);
    }
    menu.addSubMenu ("Favourites", favMenu, favMenu.getNumItems() > 0);
    menu.addSectionHeader ("Factory");
    bool userHeader = false;
    for (const auto& cat : order)
    {
        if (cat.startsWith ("User") && ! userHeader)
        {
            menu.addSectionHeader ("Yours");
            userHeader = true;
        }
        menu.addSubMenu (cat, byCategory[cat]);
    }
    menu.addSeparator();
    menu.addItem (3, "Browse...");
    menu.addItem (1, "Save preset as...");
    menu.addItem (2, "Init (everything off)");
    menu.addSeparator();
    menu.addItem (4, "< > steps through favourites only", true, plugin::GlobalDefaults::stepFavouritesOnly());
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetName), [this, list] (int id) {
        if (id >= 100 && id - 100 < (int) list.size())
        {
            const auto& item = list[(size_t) (id - 100)];
            ctx.proc.loadGlobalPreset (item.load(), item.key, item.name);
        }
        else if (id == 1)
        {
            chooser = std::make_unique<FileChooser> ("Save preset", Mod8Processor::presetFolder ("Global"), "*.json");
            chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const FileChooser& fc) {
                                      const auto file = jsonFile (fc.getResult());
                                      if (file == File())
                                          return;
                                      auto preset = ctx.proc.createGlobalPreset();
                                      preset.getDynamicObject()->setProperty ("name", file.getFileNameWithoutExtension());
                                      if (! saveOrWarn (preset, file))
                                          return;
                                      const auto name = file.getFileNameWithoutExtension();
                                      const auto key = "user:" + file.getFullPathName();
                                      ctx.proc.modifyState ("Preset name", [name, key] (PluginState& st) {
                                          st.presetName = name;
                                          st.presetKey = key;
                                      });
                                  });
        }
        else if (id == 2)
        {
            ctx.proc.resetToDefaults();
        }
        else if (id == 3)
        {
            if (ctx.showBrowser)
                ctx.showBrowser();
        }
        else if (id == 4)
        {
            plugin::GlobalDefaults::setStepFavouritesOnly (! plugin::GlobalDefaults::stepFavouritesOnly());
        }
    });
}

void StarButton::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (5.0f);
    const float d = std::min (r.getWidth(), r.getHeight());
    Path star;
    star.addStar (r.getCentre(), 5, d * 0.22f, d * 0.5f);
    const bool on = getToggleState();
    g.setColour (on ? theme::accent : (highlighted ? theme::textSoft : theme::textDim));
    if (on)
        g.fillPath (star);
    else
        g.strokePath (star, PathStrokeType (1.3f));
}

// ============================================================ SlotPanel

SlotPanel::SlotPanel (EditorContext& c, int s)
    : ctx (c), slot (s), macroHandle (DragSource::macro (s), theme::accent)
{
    effectButton.setColour (TextButton::buttonColourId, theme::well);
    effectButton.onClick = [this] { showEffectMenu(); };
    presetButton.setColour (TextButton::buttonColourId, Colours::transparentBlack);
    presetButton.setColour (TextButton::textColourOffId, theme::textDim);
    presetButton.onClick = [this] { showPresetMenu(); };
    syncButton.setColour (TextButton::buttonColourId, theme::well);
    syncButton.setTooltip ("Key Sync: the effect starts and stops on this grid");
    syncButton.onClick = [this] { showSyncMenu(); };
    editButton.setColour (TextButton::buttonColourId, theme::raised);
    editButton.onClick = [this] { ctx.openEdit (slot); };
    macroHandle.setTooltip ("Drag onto a parameter (Edit page) to map this knob to it");

    knob.attach (ctx.params(), ParameterLayout::knobId (slot));
    knob.setShowText (false, true);
    knob.setMaxKnobSize (124);
    knob.acceptsDrop = [] (const DragSource& d) { return d.kind == DragSource::Kind::Lfo; };
    knob.onDrop = [this] (const DragSource& d) { Mappings::dropOnTarget (ctx.proc, d, ModTarget::Knob, slot); };
    knob.onRightClick = [this] { ctx.paramMenu (ctx.layout().indexOf (ParameterLayout::knobId (slot))); };

    mix.attach (ctx.params(), ParameterLayout::slotMixId (slot));
    mix.setShowText (false, false);
    mix.setTooltip ("Slot mix");
    mix.onRightClick = [this] { ctx.paramMenu (ctx.layout().indexOf (ParameterLayout::slotMixId (slot))); };

    lampAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
        ctx.params(), ParameterLayout::slotBypassId (slot), lamp);
    lamp.setTooltip ("Bypass (lit = on)");

    for (Component* comp : std::initializer_list<Component*> { &effectButton, &presetButton, &syncButton, &editButton, &knob, &mix, &macroHandle, &lamp })
        addAndMakeVisible (comp);
    rebuild();
}

void SlotPanel::rebuild()
{
    const auto colour = ctx.slotColour (slot);
    effectButton.setButtonText (ctx.slotEffectName (slot));
    effectButton.setColour (TextButton::textColourOffId, colour);
    knob.setArcColour (colour);
    presetButton.setButtonText ("Preset: " + ctx.slotPresetName (slot));
    syncButton.setButtonText ("Sync " + noteName (ctx.proc.getState().slots[(size_t) slot].keySync));

    updateRings();
    repaint();
}

void SlotPanel::updateRings()
{
    std::vector<ParamKnob::Ring> rings;
    const float base = ctx.proc.hostParameter (ctx.layout().indexOf (ParameterLayout::knobId (slot)))->getValue();
    for (const auto& e : Mappings::forSlot (ctx.proc, slot))
        if (e.kind == Mappings::Entry::Kind::Matrix && e.targetName == "Main knob")
            rings.push_back ({ jlimit (0.0f, 1.0f, e.unipolar ? base : base - e.amount), jlimit (0.0f, 1.0f, base + e.amount), e.colour });
    knob.setRings (std::move (rings));
    ringBase = base;
}

void SlotPanel::refresh()
{
    const bool nowAudible = ctx.proc.getEngine().getSlot (slot).isAudible();
    if (nowAudible != audible)
    {
        audible = nowAudible;
        repaint (0, 0, 60, 40);
    }
    knob.setLiveValue (ctx.proc.getEngine().getGuiKnob (slot));
    if (ctx.proc.hostParameter (ctx.layout().indexOf (ParameterLayout::knobId (slot)))->getValue() != ringBase)
        updateRings(); // the rings follow the knob
}

void SlotPanel::paint (Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat());
    const auto num = Rectangle<float> (12.0f, 15.0f, 22.0f, 22.0f);
    g.setColour (theme::well);
    g.fillRoundedRectangle (num, 5.0f);
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f, true));
    g.drawText (String (slot + 1), num, Justification::centred);
    const auto led = Rectangle<float> (8.0f, 8.0f).withCentre ({ 44.0f, num.getCentreY() });
    const auto c = audible ? ctx.slotColour (slot) : theme::raised;
    if (audible)
    {
        g.setColour (c.withAlpha (0.35f));
        g.fillEllipse (led.expanded (3.0f));
    }
    g.setColour (c);
    g.fillEllipse (led);
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f));
    g.drawText ("Mix", mix.getBounds().withX (mix.getRight() + 2).withWidth (26), Justification::centredLeft);
}

void SlotPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (28);
    top.removeFromLeft (44);
    effectButton.setBounds (top);
    r.removeFromTop (4);
    presetButton.setBounds (r.removeFromTop (20).withWidth (r.getWidth()));
    auto bottom = r.removeFromBottom (32);
    lamp.setBounds (bottom.removeFromLeft (32));
    bottom.removeFromLeft (8);
    syncButton.setBounds (bottom.removeFromLeft (70).withSizeKeepingCentre (70, 26));
    editButton.setBounds (bottom.removeFromRight (44).withSizeKeepingCentre (44, 26));
    bottom.removeFromRight (34);
    mix.setBounds (bottom.removeFromRight (30));
    r.removeFromBottom (6);
    const int side = std::min (r.getWidth(), r.getHeight() - 14);
    knob.setBounds (r.withSizeKeepingCentre (side, side + 14));
    macroHandle.setBounds (knob.getRight() + 2, knob.getY(), 26, 22);
}

void SlotPanel::showEffectMenu() { gui::showEffectMenu (ctx, slot, effectButton); }

void SlotPanel::showPresetMenu() { gui::showEffectPresetMenu (ctx, slot, presetButton); }

void SlotPanel::showSyncMenu()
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

// ============================================================ GlobalPanel

GlobalPanel::GlobalPanel (EditorContext& c) : ctx (c)
{
    auto setup = [this] (ParamKnob& k, const char* id, const char* name) {
        k.attach (ctx.params(), id);
        k.setLabel (name);
        k.setArcColour (theme::text);
        k.onRightClick = [this, id] { ctx.paramMenu (ctx.layout().indexOf (id)); };
        addAndMakeVisible (k);
    };
    setup (input, "inputGain", "Input");
    for (auto* k : { &input, &mix, &output })
        k->setMaxKnobSize (52);
    setup (mix, "mix", "Mix");
    setup (output, "output", "Output");
    setup (agcAmount, "agcAmount", "");
    setup (limiterThreshold, "limiterThreshold", "");
    agcAmount.setShowText (false, false);
    limiterThreshold.setShowText (false, false);
    input.setBipolar (true);
    output.setBipolar (false);

    agc.onClick = [this] {
        const bool on = agc.getToggleState();
        ctx.proc.modifyState ("Auto gain", [on] (PluginState& s) { s.settings.agcEnabled = on; });
    };
    limiterAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (ctx.params(), "limiter", limiter);
    addAndMakeVisible (agc);
    addAndMakeVisible (limiter);

    morph.setSliderStyle (Slider::LinearHorizontal);
    morph.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    morphAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (ctx.params(), "morph", morph);
    morph.onRightClick = [this] { ctx.paramMenu (ctx.layout().indexOf ("morph")); };
    addAndMakeVisible (morph);

    glide.setClickingTogglesState (true);
    glide.setTooltip ("On: knobs glide between snapshots. Off: jump");
    glide.onClick = [this] {
        const bool on = glide.getToggleState();
        ctx.proc.modifyState ("Morph glide", [on] (PluginState& s) { s.morph.glide = on; });
    };
    store.setTooltip ("Store the 8 knob positions in the selected snapshot");
    store.onClick = [this] {
        std::array<float, kNumSlots> values {};
        for (int k = 0; k < kNumSlots; ++k)
            values[(size_t) k] = ctx.proc.hostParameter (ctx.layout().indexOf (ParameterLayout::knobId (k)))->getValue();
        const int sel = selectedSnapshot;
        ctx.proc.modifyState ("Store snapshot", [sel, values] (PluginState& s) {
            s.morph.snapshots[(size_t) sel] = values;
            s.morph.stored[(size_t) sel] = true;
        });
    };
    addAndMakeVisible (glide);
    addAndMakeVisible (store);

    for (int k = 0; k < kNumMorphSnapshots; ++k)
    {
        auto& b = snapshots[(size_t) k];
        b.setButtonText (String (k + 1));
        b.setRadioGroupId (3);
        b.setClickingTogglesState (true);
        onSelected (b, [this, k] { recallSnapshot (k); });
        addAndMakeVisible (b);
    }
    snapshots[0].setToggleState (true, dontSendNotification);
    rebuild();
}

void GlobalPanel::rebuild()
{
    const auto& st = ctx.proc.getState();
    agc.setToggleState (st.settings.agcEnabled, dontSendNotification);
    glide.setToggleState (st.morph.glide, dontSendNotification);
    for (int k = 0; k < kNumMorphSnapshots; ++k)
    {
        // Empty snapshots stay selectable (to store into) but look empty.
        const bool stored = st.morph.stored[(size_t) k];
        auto& b = snapshots[(size_t) k];
        b.setColour (TextButton::textColourOffId, stored ? theme::text : theme::textDim.withAlpha (0.6f));
        const auto& name = st.morphNames[(size_t) k];
        b.setTooltip (stored ? "Snapshot " + String (k + 1) + (name.isNotEmpty() ? ": " + name : String()) + ". Click: recall"
                             : "Snapshot " + String (k + 1) + " is empty. Click to select it, then Store");
    }
}

void GlobalPanel::recallSnapshot (int k)
{
    selectedSnapshot = k;
    ctx.proc.recallSnapshot (k); // (an empty one is only selected, for Store)
}

void GlobalPanel::refresh()
{
    inLevel = std::max (ctx.proc.takeInputPeak(), inLevel * 0.85f);
    outLevel = std::max (ctx.proc.takeOutputPeak(), outLevel * 0.85f);
    repaint (meterArea);
}

void GlobalPanel::paint (Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat());
    // Meters (dB scale, -48..0).
    auto m = meterArea.toFloat();
    const char* labels[] = { "In", "Out" };
    const float levels[] = { inLevel, outLevel };
    for (int i = 0; i < 2; ++i)
    {
        auto row = m.removeFromTop (m.getHeight() * (i == 0 ? 0.5f : 1.0f));
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        g.drawText (labels[i], row.removeFromLeft (28.0f), Justification::centredLeft);
        const auto bar = row.withSizeKeepingCentre (row.getWidth(), 6.0f);
        g.setColour (theme::well);
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = Decibels::gainToDecibels (levels[i], -48.0f);
        const float frac = jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
        g.setColour (db > -1.0f ? Colour (0xffff6b5b) : theme::good);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * frac), 3.0f);
    }
    g.setColour (theme::text);
    g.setFont (theme::font (12.0f, true));
    g.drawText ("Morph", morph.getX(), morph.getY() - 22, 80, 18, Justification::centredLeft);
}

void GlobalPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto knobs = r.removeFromTop (92);
    const int w = knobs.getWidth() / 3;
    input.setBounds (knobs.removeFromLeft (w).reduced (4, 0));
    mix.setBounds (knobs.removeFromLeft (w).reduced (4, 0));
    output.setBounds (knobs.reduced (4, 0));
    r.removeFromTop (8);
    auto agcRow = r.removeFromTop (30);
    agcAmount.setBounds (agcRow.removeFromRight (30));
    agc.setBounds (agcRow);
    r.removeFromTop (4);
    auto limRow = r.removeFromTop (30);
    limiterThreshold.setBounds (limRow.removeFromRight (30));
    limiter.setBounds (limRow);
    r.removeFromTop (8);
    meterArea = r.removeFromTop (40);
    r.removeFromTop (30);
    auto morphRow = r.removeFromTop (26);
    glide.setBounds (morphRow.removeFromRight (56));
    morphRow.removeFromRight (6);
    morph.setBounds (morphRow);
    r.removeFromTop (10);
    store.setBounds (r.removeFromBottom (30));
    r.removeFromBottom (8);
    const int cell = (r.getWidth() - 18) / 4;
    const int cellH = std::min (36, (r.getHeight() - 18) / 4);
    for (int k = 0; k < kNumMorphSnapshots; ++k)
        snapshots[(size_t) k].setBounds (r.getX() + (k % 4) * (cell + 6), r.getY() + (k / 4) * (cellH + 6), cell, cellH);
}

// ============================================================ MainPage

MainPage::MainPage (EditorContext& c) : Page (c), global (c)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        slots.push_back (std::make_unique<SlotPanel> (c, s));
        addAndMakeVisible (*slots.back());
    }
    addAndMakeVisible (global);
}

void MainPage::rebuild()
{
    for (auto& s : slots)
        s->rebuild();
    global.rebuild();
}

void MainPage::refresh()
{
    for (auto& s : slots)
        s->refresh();
    global.refresh();
}

void MainPage::resized()
{
    auto r = getLocalBounds().reduced (16, 0).withTrimmedTop (16);
    global.setBounds (r.removeFromRight (232));
    r.removeFromRight (12);
    const int w = (r.getWidth() - 36) / 4, h = (r.getHeight() - 12) / 2;
    for (int s = 0; s < kNumSlots; ++s)
        slots[(size_t) s]->setBounds (r.getX() + (s % 4) * (w + 12), r.getY() + (s / 4) * (h + 12), w, h);
}

} // namespace mod8::gui
