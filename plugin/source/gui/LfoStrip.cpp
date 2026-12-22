#include "Pages.h"

#include "mod8/engine/Modulation.h"

namespace mod8::gui
{

using namespace juce;
using plugin::ParameterLayout;
using plugin::PluginState;

namespace
{
// Waves offered in the GUI (round 14: standard waves + S&H).
const std::pair<LfoWave, const char*> kWaves[] = { { LfoWave::Sine, "Sine" }, { LfoWave::Triangle, "Triangle" },
                                                   { LfoWave::SawUp, "Saw Up" }, { LfoWave::SawDown, "Saw Down" },
                                                   { LfoWave::Square, "Square" }, { LfoWave::SampleHold, "S&H" } };

void drawShape (Graphics& g, Rectangle<float> r, const LfoSettings& s, Colour colour)
{
    Path p;
    for (int i = 0; i <= 64; ++i)
    {
        const double phase = i / 32.0; // two cycles
        float v;
        if (s.wave == LfoWave::SampleHold)
        {
            static const float steps[] = { 0.6f, -0.3f, 0.9f, -0.8f, 0.2f, -0.5f, 0.7f, -0.1f };
            v = steps[(i / 8) % 8];
        }
        else
            v = ModulationEngine::shape (s, phase + s.phase, 0.0f, 0.0f);
        const Point<float> pt (r.getX() + r.getWidth() * (float) i / 64.0f, r.getCentreY() - v * r.getHeight() * 0.4f);
        if (i == 0)
            p.startNewSubPath (pt);
        else
            p.lineTo (pt);
    }
    g.setColour (colour);
    g.strokePath (p, PathStrokeType (1.4f));
}
} // namespace

// ============================================================ LfoPanel

LfoPanel::LfoPanel (EditorContext& c, int l)
    : ctx (c), lfo (l), handle (DragSource::lfo (l), theme::lfoColour (l))
{
    handle.setTooltip ("Drag onto any knob to modulate it");
    for (int i = 0; i < 6; ++i)
        wave.addItem (kWaves[i].second, i + 1);
    wave.onChange = [this] {
        const int idx = wave.getSelectedId() - 1;
        if (idx < 0)
            return;
        ctx.proc.modifyState ("LFO wave", [this, idx] (PluginState& s) { s.modulation.lfos[(size_t) lfo].wave = kWaves[idx].first; });
    };
    syncButton.setTooltip ("Tempo sync or free rate (Hz)");
    syncButton.onClick = [this] {
        const bool sync = ! ctx.proc.getState().modulation.lfos[(size_t) lfo].sync;
        ctx.proc.modifyState ("LFO sync", [this, sync] (PluginState& s) { s.modulation.lfos[(size_t) lfo].sync = sync; });
    };

    for (auto* k : { &rate, &amount })
    {
        k->setShowText (false, true);
        k->setArcColour (theme::lfoColour (l));
        k->acceptsDrop = [this] (const DragSource& d) { return d.kind == DragSource::Kind::Lfo && d.index != lfo; };
    }
    rate.onDrop = [this] (const DragSource& d) { Mappings::dropOnTarget (ctx.proc, d, ModTarget::LfoRate, lfo); };
    amount.onDrop = [this] (const DragSource& d) { Mappings::dropOnTarget (ctx.proc, d, ModTarget::LfoAmount, lfo); };
    amount.attach (ctx.params(), ParameterLayout::lfoId (l, "amount"));
    amount.onRightClick = [this] { ctx.paramMenu (ctx.layout().indexOf (ParameterLayout::lfoId (lfo, "amount"))); };
    rate.setTooltip ("Rate");
    amount.setTooltip ("Amount");

    for (Component* comp : std::initializer_list<Component*> { &handle, &wave, &syncButton, &rate, &amount })
        addAndMakeVisible (comp);
    rebuild();
}

void LfoPanel::attachRate()
{
    const auto id = ParameterLayout::lfoId (lfo, lastSync ? "rateSync" : "rateHz");
    rate.attach (ctx.params(), id);
    rate.onRightClick = [this, id] { ctx.paramMenu (ctx.layout().indexOf (id)); };
}

void LfoPanel::rebuild()
{
    const auto& s = ctx.proc.getState().modulation.lfos[(size_t) lfo];
    int waveId = 0;
    for (int i = 0; i < 6; ++i)
        if (kWaves[i].first == s.wave)
            waveId = i + 1;
    wave.setSelectedId (waveId, dontSendNotification);
    if (waveId == 0) // set by a preset, not in the menu
        wave.setText (s.wave == LfoWave::Custom ? "Custom" : "Smooth random", dontSendNotification);

    // Rings on Rate / Amount: other LFOs that modulate this one.
    const auto& mod = ctx.proc.getState().modulation;
    std::vector<ParamKnob::Ring> rateRings, amountRings;
    for (int a = 0; a < mod.numAssignments; ++a)
    {
        const auto& m = mod.assignments[(size_t) a];
        const float d = std::abs (m.depth) * 0.5f;
        if (m.slot == lfo && (m.target == ModTarget::LfoRate || m.target == ModTarget::LfoAmount))
            (m.target == ModTarget::LfoRate ? rateRings : amountRings).push_back ({ 0.5f - d, 0.5f + d, theme::lfoColour (m.source) });
    }
    rate.setRings (std::move (rateRings));
    amount.setRings (std::move (amountRings));
    syncButton.setButtonText (s.sync ? "Sync" : "Hz");
    if (! rateAttached || s.sync != lastSync)
    {
        lastSync = s.sync;
        attachRate();
        rateAttached = true;
    }
    repaint();
}

void LfoPanel::refresh()
{
    const float v = ctx.proc.getEngine().getGuiModSource (lfo);
    if (std::abs (v - value) > 0.01f)
    {
        value = v;
        repaint (0, 26, getWidth(), 30);
    }
}

void LfoPanel::paint (Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), 8.0f);
    const auto colour = theme::lfoColour (lfo);
    g.setColour (colour);
    g.setFont (theme::font (12.0f, true));
    g.drawText ("LFO " + String (lfo + 1), 8, 4, 60, 22, Justification::centredLeft);

    const auto preview = Rectangle<float> (8.0f, 30.0f, (float) getWidth() - 16.0f, 24.0f);
    theme::drawWell (g, preview, 4.0f);
    drawShape (g, preview.reduced (3.0f, 2.0f), ctx.proc.getState().modulation.lfos[(size_t) lfo], colour);
    // Live output: a dot at the right edge.
    const float y = preview.getCentreY() - value * preview.getHeight() * 0.4f;
    g.setColour (Colours::white);
    g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ preview.getRight() - 5.0f, y }));
}

void LfoPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 4);
    handle.setBounds (r.removeFromTop (22).removeFromRight (26));
    r.removeFromTop (30);
    auto row = r.removeFromTop (22);
    syncButton.setBounds (row.removeFromRight (40));
    row.removeFromRight (4);
    wave.setBounds (row);
    r.removeFromTop (4);
    const int w = r.getWidth() / 2;
    rate.setBounds (r.removeFromLeft (w));
    amount.setBounds (r);
}

void LfoPanel::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        showOptionsMenu();
}

void LfoPanel::showOptionsMenu()
{
    const auto& s = ctx.proc.getState().modulation.lfos[(size_t) lfo];
    PopupMenu menu, retrig, phase, smooth;
    menu.addSectionHeader ("LFO " + String (lfo + 1));
    menu.addItem (1, "Free running", true, s.trigger == LfoTrigger::Free);
    menu.addItem (2, "Locked to the song", true, s.trigger == LfoTrigger::Song);
    for (int k = 0; k < kNumSlots; ++k)
        retrig.addItem (10 + k, "Slot " + String (k + 1), true, s.trigger == LfoTrigger::Retrigger && s.retriggerSlot == k);
    menu.addSubMenu ("Restart when a slot switches on", retrig, true, nullptr, s.trigger == LfoTrigger::Retrigger);
    menu.addItem (3, "One-shot", true, s.oneShot);
    for (int i = 0; i < 4; ++i)
        phase.addItem (20 + i, String (i * 90) + " degrees", true, std::abs (s.phase - i * 0.25f) < 0.01f);
    menu.addSubMenu ("Phase", phase);
    const float smooths[] = { 0.0f, 0.25f, 0.5f, 1.0f };
    for (int i = 0; i < 4; ++i)
        smooth.addItem (30 + i, String (roundToInt (smooths[i] * 100)) + "%", true, std::abs (s.smooth - smooths[i]) < 0.01f);
    menu.addSubMenu ("Smooth", smooth);

    // What modulates this LFO: depth and removal (it has no other place).
    constexpr int kMatrixBase = 1000;
    const float depths[] = { 1.0f, 0.5f, 0.3f, 0.1f, -0.1f, -0.3f, -0.5f, -1.0f };
    const auto& mod = ctx.proc.getState().modulation;
    bool any = false;
    for (int a = 0; a < mod.numAssignments; ++a)
    {
        const auto& m = mod.assignments[(size_t) a];
        if (m.slot != lfo || (m.target != ModTarget::LfoRate && m.target != ModTarget::LfoAmount))
            continue;
        if (! any)
            menu.addSectionHeader ("Modulated by");
        any = true;
        PopupMenu sub;
        for (int i = 0; i < 8; ++i)
            sub.addItem (kMatrixBase + a * 10 + i, String (roundToInt (depths[i] * 100.0f)) + "%", true, std::abs (m.depth - depths[i]) < 0.005f);
        sub.addSeparator();
        sub.addItem (kMatrixBase + a * 10 + 9, "Remove");
        menu.addSubMenu (Mappings::sourceName (m.source) + (m.target == ModTarget::LfoRate ? " -> Rate" : " -> Amount"), sub);
    }
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [this, smooths, depths] (int id) {
        if (id <= 0)
            return;
        if (id >= kMatrixBase)
        {
            Mappings::Entry entry;
            entry.kind = Mappings::Entry::Kind::Matrix;
            entry.matrixIndex = (id - kMatrixBase) / 10;
            const int choice = (id - kMatrixBase) % 10;
            if (choice == 9)
                Mappings::remove (ctx.proc, entry);
            else if (choice < 8)
                Mappings::setAmount (ctx.proc, entry, depths[choice]);
            return;
        }
        ctx.proc.modifyState ("LFO options", [this, id, smooths] (PluginState& st) {
            auto& l = st.modulation.lfos[(size_t) lfo];
            if (id == 1) l.trigger = LfoTrigger::Free;
            else if (id == 2) l.trigger = LfoTrigger::Song;
            else if (id == 3) l.oneShot = ! l.oneShot;
            else if (id >= 10 && id < 18) { l.trigger = LfoTrigger::Retrigger; l.retriggerSlot = id - 10; }
            else if (id >= 20 && id < 24) l.phase = (float) (id - 20) * 0.25f;
            else if (id >= 30 && id < 34) l.smooth = smooths[id - 30];
        });
    });
}

// ============================================================ EnvelopePanel

EnvelopePanel::EnvelopePanel (EditorContext& c) : ctx (c), handle (DragSource::lfo (kEnvelopeSource), theme::envelope)
{
    handle.setTooltip ("Drag onto any knob: follows the input level");
    struct Def
    {
        ParamKnob* knob;
        double lo, hi, skewMid, standard;
        const char* unit;
        std::function<void (EnvelopeSettings&, float)> set;
    };
    const Def defs[] = {
        { &attack, 0.1, 200.0, 10.0, 10.0, " ms", [] (EnvelopeSettings& e, float v) { e.attackMs = v; } },
        { &release, 5.0, 2000.0, 150.0, 150.0, " ms", [] (EnvelopeSettings& e, float v) { e.releaseMs = v; } },
        { &gain, -12.0, 24.0, 0.0, 0.0, " dB", [] (EnvelopeSettings& e, float v) { e.gainDb = v; } },
    };
    for (const auto& d : defs)
    {
        auto& s = d.knob->slider;
        s.setRange (d.lo, d.hi, 0.0);
        if (d.lo > 0.0)
            s.setSkewFactorFromMidPoint (d.skewMid);
        const String unit = d.unit;
        s.setDoubleClickReturnValue (true, d.standard);
        s.textFromValueFunction = [unit] (double v) { return String (v, v < 10.0 ? 1 : 0) + unit; };
        s.onDragStart = [this] { ctx.proc.beginUndoStep(); };
        s.onDragEnd = [this] { ctx.proc.endUndoStep(); };
        auto setter = d.set;
        auto* knob = d.knob;
        s.onValueChange = [this, setter, knob] {
            const float v = (float) knob->slider.getValue();
            ctx.proc.modifyState ("Envelope", [setter, v] (PluginState& st) { setter (st.modulation.envelope, v); });
            knob->repaint();
        };
        d.knob->setShowText (false, true);
        d.knob->setArcColour (theme::envelope);
        addAndMakeVisible (*d.knob);
    }
    attack.setTooltip ("Attack");
    release.setTooltip ("Release");
    gain.setTooltip ("Gain");
    sidechain.setClickingTogglesState (true);
    sidechain.setTooltip ("Follow the sidechain input instead of the plugin input");
    sidechain.onClick = [this] {
        const bool on = sidechain.getToggleState();
        ctx.proc.modifyState ("Envelope source", [on] (PluginState& s) { s.modulation.envelope.useSidechain = on; });
    };
    addAndMakeVisible (handle);
    addAndMakeVisible (sidechain);
    rebuild();
}

void EnvelopePanel::rebuild()
{
    const auto& e = ctx.proc.getState().modulation.envelope;
    attack.slider.setValue (e.attackMs, dontSendNotification);
    release.slider.setValue (e.releaseMs, dontSendNotification);
    gain.slider.setValue (e.gainDb, dontSendNotification);
    sidechain.setToggleState (e.useSidechain, dontSendNotification);
    repaint();
}

void EnvelopePanel::refresh()
{
    const float v = ctx.proc.getEngine().getGuiModSource (kEnvelopeSource);
    if (std::abs (v - value) > 0.01f)
    {
        value = v;
        repaint (0, 26, getWidth(), 30);
    }
}

void EnvelopePanel::paint (Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), 8.0f);
    g.setColour (theme::envelope);
    g.setFont (theme::font (12.0f, true));
    g.drawText ("Envelope", 8, 4, 80, 22, Justification::centredLeft);
    const auto meter = Rectangle<float> (8.0f, 30.0f, (float) getWidth() - 16.0f, 24.0f);
    theme::drawWell (g, meter, 4.0f);
    const float level = jlimit (0.0f, 1.0f, value * 0.5f + 0.5f);
    g.setColour (theme::envelope.withAlpha (0.8f));
    g.fillRoundedRectangle (meter.reduced (3.0f).withWidth ((meter.getWidth() - 6.0f) * level), 3.0f);
}

void EnvelopePanel::resized()
{
    auto r = getLocalBounds().reduced (8, 4);
    handle.setBounds (r.removeFromTop (22).removeFromRight (26));
    r.removeFromTop (30);
    sidechain.setBounds (r.removeFromTop (22));
    r.removeFromTop (4);
    const int w = r.getWidth() / 3;
    attack.setBounds (r.removeFromLeft (w));
    release.setBounds (r.removeFromLeft (w));
    gain.setBounds (r);
}

// ============================================================ LfoStrip

LfoStrip::LfoStrip (EditorContext& c) : Page (c), envelope (c)
{
    for (int l = 0; l < kNumLfos; ++l)
    {
        lfos.push_back (std::make_unique<LfoPanel> (c, l));
        addAndMakeVisible (*lfos.back());
    }
    addAndMakeVisible (envelope);
}

void LfoStrip::rebuild()
{
    for (auto& l : lfos)
        l->rebuild();
    envelope.rebuild();
}

void LfoStrip::refresh()
{
    for (auto& l : lfos)
        l->refresh();
    envelope.refresh();
}

void LfoStrip::resized()
{
    auto r = getLocalBounds().reduced (16, 0).withTrimmedTop (12).withTrimmedBottom (12);
    const int gap = 10;
    const int w = (r.getWidth() - gap * kNumLfos) / (kNumLfos + 1);
    for (int l = 0; l < kNumLfos; ++l)
        lfos[(size_t) l]->setBounds (r.getX() + l * (w + gap), r.getY(), w, r.getHeight());
    envelope.setBounds (r.getX() + kNumLfos * (w + gap), r.getY(), r.getRight() - (r.getX() + kNumLfos * (w + gap)), r.getHeight());
}

} // namespace mod8::gui
