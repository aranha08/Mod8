#include "Pages.h"

#include "../GlobalDefaults.h"
#include "../RoutingEdit.h"

#include "mod8/core/Scale.h"

#include <optional>

namespace mod8::gui
{

using namespace juce;
using plugin::ParameterLayout;
using plugin::PluginState;

// ============================================================ RoutingPage

namespace
{
constexpr int kRowsTop = 72, kRowHeight = 50, kRowGap = 8, kGutter = 76;
const Colour kSoloColour (0xffe2c044);
} // namespace

RoutingPage::RoutingPage (EditorContext& c) : Page (c)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto& row = rows[(size_t) s];
        row.lampAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
            ctx.params(), ParameterLayout::slotBypassId (s), row.lamp);
        row.lamp.setTooltip ("Bypass (lit = on)");

        row.mix.attach (ctx.params(), ParameterLayout::slotMixId (s));
        row.mix.setShowText (false, false);
        row.mix.setTooltip ("Slot mix: in a parallel group, how much of this branch is added");
        row.mix.onRightClick = [this, s] { ctx.paramMenu (ctx.layout().indexOf (ParameterLayout::slotMixId (s))); };

        row.solo.setClickingTogglesState (true);
        row.solo.setColour (TextButton::buttonColourId, theme::well);
        row.solo.setColour (TextButton::buttonOnColourId, kSoloColour);
        row.solo.setColour (TextButton::textColourOnId, Colour (0xff1a1b1f));
        row.solo.setTooltip ("Solo: hear only the soloed slots; the others pass the audio through (not saved)");
        row.solo.onClick = [this, s] {
            ctx.proc.setSolo (s, rows[(size_t) s].solo.getToggleState());
            ++ctx.guiVersion;
        };

        row.parallel.setClickingTogglesState (true);
        row.parallel.setColour (TextButton::buttonColourId, theme::well);
        row.parallel.setColour (TextButton::buttonOnColourId, theme::accent);
        row.parallel.setColour (TextButton::textColourOnId, Colour (0xff1a1b1f));
        row.parallel.setTooltip ("Parallel: this slot shares its input with the slot above (same step)");
        row.parallel.onClick = [this, s] {
            const int pos = positionOf (s);
            const bool on = rows[(size_t) s].parallel.getToggleState();
            ctx.proc.modifyState ("Routing", [pos, on] (PluginState& st) { plugin::routing::setParallel (st.routing, pos, on); });
        };

        for (Component* comp : std::initializer_list<Component*> { &row.lamp, &row.mix, &row.solo, &row.parallel })
            addAndMakeVisible (comp);
    }

    templates.setTooltip ("Ready-made routings (slots in number order)");
    templates.onClick = [this] { showTemplateMenu(); };
    lock.setClickingTogglesState (true);
    lock.setColour (TextButton::buttonOnColourId, theme::accent);
    lock.setColour (TextButton::textColourOnId, Colour (0xff1a1b1f));
    lock.setTooltip ("While on, loading a preset keeps this routing");
    lock.onClick = [this] {
        const bool on = lock.getToggleState();
        ctx.proc.modifyState ("Routing lock", [on] (PluginState& st) { st.settings.routingLock = on; });
    };
    clearSolo.setColour (TextButton::buttonColourId, kSoloColour.withAlpha (0.25f));
    clearSolo.onClick = [this] {
        ctx.proc.clearSolo();
        ++ctx.guiVersion;
    };
    for (auto* b : { &templates, &lock })
        addAndMakeVisible (*b);
    addChildComponent (clearSolo);
    rebuild();
}

int RoutingPage::positionOf (int slot) const
{
    const auto& order = ctx.proc.getState().routing.order;
    for (int p = 0; p < kNumSlots; ++p)
        if (order[(size_t) p] == slot)
            return p;
    return 0;
}

Rectangle<int> RoutingPage::rowBounds (int position) const
{
    return { kGutter, kRowsTop + position * (kRowHeight + kRowGap), getWidth() - kGutter - 16, kRowHeight };
}

int RoutingPage::rowAt (Point<int> p) const
{
    for (int pos = 0; pos < kNumSlots; ++pos)
        if (rowBounds (pos).contains (p))
            return pos;
    return -1;
}

void RoutingPage::dropTargetAt (int from, Point<int> p, int& gap, int& join) const
{
    gap = join = -1;
    if (from < 0)
        return;
    for (int q = 0; q < kNumSlots; ++q)
        if (q != from && rowBounds (q).contains (p) && p.x > rowBounds (q).getCentreX())
        {
            join = q; // right half of another row: join its group
            return;
        }
    int g = 0;
    while (g < kNumSlots && rowBounds (g).getCentreY() < p.y)
        ++g;
    if (g != from && g != from + 1)
        gap = g;
}

void RoutingPage::showTemplateMenu()
{
    PopupMenu menu;
    menu.addSectionHeader ("Routing templates");
    for (int t = 0; t < plugin::routing::kNumTemplates; ++t)
        menu.addItem (t + 1, plugin::routing::templateName (t), true,
                      ctx.proc.getState().routing == plugin::routing::makeTemplate (t));
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&templates), [this] (int id) {
        if (id > 0)
            ctx.proc.modifyState ("Routing template", [id] (PluginState& st) { st.routing = plugin::routing::makeTemplate (id - 1); });
    });
}

void RoutingPage::rebuild()
{
    const auto& st = ctx.proc.getState();
    for (int pos = 0; pos < kNumSlots; ++pos)
    {
        const int slot = st.routing.order[(size_t) pos];
        auto& row = rows[(size_t) slot];
        row.parallel.setToggleState (pos > 0 && st.routing.parallelWithPrevious[(size_t) slot], dontSendNotification);
        row.parallel.setEnabled (pos > 0);
        row.solo.setToggleState (ctx.proc.isSolo (slot), dontSendNotification);
    }
    lock.setToggleState (st.settings.routingLock, dontSendNotification);
    clearSolo.setVisible (ctx.proc.anySolo());
    resized();
    repaint();
}

void RoutingPage::refresh()
{
    uint32_t audible = 0, solo = 0;
    for (int s = 0; s < kNumSlots; ++s)
    {
        if (ctx.proc.getEngine().getSlot (s).isAudible())
            audible |= 1u << s;
        if (ctx.proc.isSolo (s))
            solo |= 1u << s;
    }
    if (audible != audibleMask || solo != soloMask)
    {
        audibleMask = audible;
        if (solo != soloMask)
        {
            soloMask = solo;
            rebuild();
        }
        repaint();
    }
}

void RoutingPage::paint (Graphics& g)
{
    const auto& routing = ctx.proc.getState().routing;
    const bool anySolo = ctx.proc.anySolo();

    g.setColour (theme::text);
    g.setFont (theme::font (15.0f, true));
    g.drawText ("Signal flow", 16, 16, 300, 22, Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f));
    g.drawText ("Top to bottom. Drag a row to move it; drop it on the right half of another row to run in parallel with it.", 16,
                40, 760, 18, Justification::centredLeft);

    // Gutter: a bracket for each parallel step, an arrow between steps.
    int step = 0, member = 0;
    for (int pos = 0; pos < kNumSlots; ++pos)
    {
        const auto r = rowBounds (pos);
        plugin::routing::stepOf (routing, pos, step, member);
        const bool lastOfStep = pos + 1 == kNumSlots || ! routing.parallelWithPrevious[(size_t) routing.order[(size_t) pos + 1]];
        if (member == 0)
        {
            g.setColour (theme::textSoft);
            g.setFont (theme::font (13.0f, true));
            g.drawText (String (step + 1), 16, r.getY(), 26, r.getHeight(), Justification::centred);
        }
        if (plugin::routing::inParallelGroup (routing, pos))
        {
            const float x = (float) kGutter - 18.0f;
            const float top = member == 0 ? (float) r.getCentreY() : (float) r.getY() - (float) kRowGap;
            const float bottom = lastOfStep ? (float) r.getCentreY() : (float) r.getBottom();
            g.setColour (theme::accent.withAlpha (0.8f));
            g.drawLine (x, top, x, bottom, 2.0f);
            g.drawLine (x, (float) r.getCentreY(), (float) kGutter - 4.0f, (float) r.getCentreY(), 2.0f);
        }
        if (lastOfStep && pos + 1 < kNumSlots)
        {
            // Arrow to the next step.
            const float cx = 29.0f, y0 = (float) r.getBottom() - 6.0f, y1 = (float) r.getBottom() + (float) kRowGap + 6.0f;
            Path arrow;
            arrow.startNewSubPath (cx - 4.0f, y1 - 5.0f);
            arrow.lineTo (cx, y1);
            arrow.lineTo (cx + 4.0f, y1 - 5.0f);
            g.setColour (theme::textDim.withAlpha (0.7f));
            g.drawLine (cx, y0, cx, y1, 1.2f);
            g.strokePath (arrow, PathStrokeType (1.2f));
        }
    }

    for (int pos = 0; pos < kNumSlots; ++pos)
    {
        const int slot = routing.order[(size_t) pos];
        const auto rb = rowBounds (pos);
        theme::drawPanel (g, rb.toFloat(), 8.0f);
        g.setColour (ctx.slotColour (slot));
        g.fillRoundedRectangle (rb.toFloat().withWidth (4.0f).reduced (0.0f, 8.0f), 2.0f);
        if (pos == dragFrom && dragging)
        {
            g.setColour (theme::accent.withAlpha (0.10f));
            g.fillRoundedRectangle (rb.toFloat(), 8.0f);
        }

        auto r = rb.withTrimmedLeft (12);
        // Drag grip.
        auto grip = r.removeFromLeft (20).toFloat().withSizeKeepingCentre (12.0f, 12.0f);
        g.setColour (theme::textDim);
        for (int k = 0; k < 3; ++k)
            g.fillRect (grip.getX(), grip.getY() + 1.0f + (float) k * 4.5f, grip.getWidth(), 1.5f);
        r.removeFromLeft (38); // lamp

        plugin::routing::stepOf (routing, pos, step, member);
        const bool grouped = plugin::routing::inParallelGroup (routing, pos);
        g.setColour (theme::accent.withAlpha (0.85f));
        g.setFont (theme::font (12.0f, true));
        g.drawText (grouped ? String (step + 1) + String::charToString ((juce_wchar) ('a' + member)) : String(),
                    r.removeFromLeft (30), Justification::centredLeft);

        // Activity light + slot number.
        const bool on = (audibleMask >> slot) & 1u;
        const auto light = r.removeFromLeft (14).toFloat().withSizeKeepingCentre (7.0f, 7.0f);
        g.setColour (on ? ctx.slotColour (slot) : Colour (0xff34373e));
        g.fillEllipse (light);
        g.setColour (theme::text);
        g.setFont (theme::font (13.0f, true));
        g.drawText ("Slot " + String (slot + 1), r.removeFromLeft (64), Justification::centredLeft);
        const bool empty = ctx.proc.getState().slots[(size_t) slot].effect < 0;
        g.setColour (empty ? theme::textDim : ctx.slotColour (slot));
        g.drawText (empty ? String ("Empty") : ctx.slotEffectName (slot), r.removeFromLeft (220), Justification::centredLeft);
        if (anySolo && ! ctx.proc.isSolo (slot))
        {
            g.setColour (theme::textDim);
            g.setFont (theme::font (11.0f));
            g.drawText ("passes through (solo)", r.removeFromLeft (160), Justification::centredLeft);
        }

        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        const auto& row = rows[(size_t) slot];
        g.drawText ("Mix", row.mix.getX() - 30, rb.getY(), 26, rb.getHeight(), Justification::centredRight);

        if (anySolo && ! ctx.proc.isSolo (slot))
        {
            g.setColour (Colour (0xff101114).withAlpha (0.35f));
            g.fillRoundedRectangle (rb.toFloat(), 8.0f);
        }
    }

}

void RoutingPage::paintOverChildren (Graphics& g)
{
    if (! dragging || dragFrom < 0)
        return;
    const auto& routing = ctx.proc.getState().routing;
    if (dropJoin >= 0)
    {
        const auto t = rowBounds (dropJoin).toFloat();
        g.setColour (theme::accent);
        g.drawRoundedRectangle (t.reduced (1.0f), 8.0f, 2.0f);
        g.setFont (theme::font (12.0f, true));
        g.drawText ("Run in parallel with slot " + String (routing.order[(size_t) dropJoin] + 1),
                    t.withX ((float) rows[(size_t) routing.order[(size_t) dropJoin]].parallel.getX() - 250.0f).withWidth (236.0f),
                    Justification::centredRight);
    }
    else if (dropGap >= 0)
    {
        const int y = dropGap < kNumSlots ? rowBounds (dropGap).getY() - kRowGap / 2 : rowBounds (kNumSlots - 1).getBottom() + kRowGap / 2;
        g.setColour (theme::accent);
        g.fillRoundedRectangle ((float) kGutter, (float) y - 1.5f, (float) rowBounds (0).getWidth(), 3.0f, 1.5f);
    }

    // A tag following the pointer.
    const int slot = routing.order[(size_t) dragFrom];
    const String text = "Slot " + String (slot + 1) + "  " + ctx.slotEffectName (slot);
    const float w = (float) GlyphArrangement::getStringWidthInt (Font (theme::font (12.0f, true)), text) + 28.0f;
    const auto tag = Rectangle<float> ((float) dragPos.x + 14.0f, (float) dragPos.y + 10.0f, w, 26.0f);
    g.setColour (Colour (0xff2a2d34));
    g.fillRoundedRectangle (tag, 13.0f);
    g.setColour (ctx.slotColour (slot));
    g.drawRoundedRectangle (tag.reduced (0.5f), 13.0f, 1.2f);
    g.setFont (theme::font (12.0f, true));
    g.drawText (text, tag, Justification::centred);
}

void RoutingPage::resized()
{
    auto top = Rectangle<int> (16, 16, getWidth() - 32, 30);
    lock.setBounds (top.removeFromRight (120));
    top.removeFromRight (8);
    templates.setBounds (top.removeFromRight (120));
    top.removeFromRight (8);
    clearSolo.setBounds (top.removeFromRight (100));

    const auto& order = ctx.proc.getState().routing.order;
    for (int pos = 0; pos < kNumSlots; ++pos)
    {
        auto& row = rows[(size_t) order[(size_t) pos]];
        auto r = rowBounds (pos);
        row.lamp.setBounds (r.getX() + 36, r.getCentreY() - 12, 24, 24);
        auto right = r.reduced (12, 0);
        row.mix.setBounds (right.removeFromRight (40).withSizeKeepingCentre (40, 40));
        right.removeFromRight (44); // "Mix" label
        row.solo.setBounds (right.removeFromRight (64).withSizeKeepingCentre (64, 28));
        right.removeFromRight (8);
        row.parallel.setBounds (right.removeFromRight (96).withSizeKeepingCentre (96, 28));
    }
}

void RoutingPage::mouseMove (const MouseEvent& e)
{
    setMouseCursor (rowAt (e.getPosition()) >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
}

void RoutingPage::mouseDown (const MouseEvent& e)
{
    dragFrom = rowAt (e.getPosition());
    dragging = false;
    dropGap = dropJoin = -1;
}

void RoutingPage::mouseDrag (const MouseEvent& e)
{
    if (dragFrom < 0)
        return;
    if (! dragging && e.getDistanceFromDragStart() < 4)
        return;
    dragging = true;
    dragPos = e.getPosition();
    dropTargetAt (dragFrom, dragPos, dropGap, dropJoin);
    repaint();
}

void RoutingPage::mouseUp (const MouseEvent&)
{
    if (dragging && dragFrom >= 0 && (dropJoin >= 0 || dropGap >= 0))
    {
        const int from = dragFrom, gap = dropGap, join = dropJoin;
        ctx.proc.modifyState ("Routing order", [from, gap, join] (PluginState& st) {
            if (join >= 0)
                plugin::routing::join (st.routing, from, join);
            else
                plugin::routing::move (st.routing, from, gap);
        });
    }
    dragFrom = dropGap = dropJoin = -1;
    dragging = false;
    repaint();
}

// ============================================================ MorphPage

namespace
{
std::optional<std::array<float, kNumSlots>>& morphClipboard()
{
    static std::optional<std::array<float, kNumSlots>> clip;
    return clip;
}
} // namespace

MorphPage::MorphPage (EditorContext& c) : Page (c)
{
    for (int k = 0; k < kNumMorphSnapshots; ++k)
    {
        auto& r = recall[(size_t) k];
        r.setButtonText ("Recall");
        r.setTooltip ("Move the Morph fader to this snapshot");
        r.onClick = [this, k] { ctx.proc.recallSnapshot (k); };
        auto& s = storeButtons[(size_t) k];
        s.setButtonText ("Store");
        s.setTooltip ("Store the current 8 knob positions here");
        s.onClick = [this, k] { storeCurrent (k); };
        auto& m = menuButtons[(size_t) k];
        m.setButtonText ("...");
        m.setTooltip ("Copy, paste, clear, random, rename");
        m.onClick = [this, k] { showCardMenu (k); };
        auto& n = names[(size_t) k];
        n.setEditable (false, true, false);
        n.setFont (theme::font (12.0f));
        n.setColour (Label::textColourId, theme::textSoft);
        n.setColour (Label::textWhenEditingColourId, theme::text);
        n.setColour (TextEditor::backgroundColourId, theme::well);
        n.setTooltip ("Double-click to name this snapshot");
        n.onTextChange = [this, k] {
            const String name = names[(size_t) k].getText().trim();
            ctx.proc.modifyState ("Rename snapshot", [k, name] (PluginState& st) { st.morphNames[(size_t) k] = name; });
        };
        for (Component* comp : std::initializer_list<Component*> { &r, &s, &m, &n })
            addAndMakeVisible (comp);
    }

    for (auto* b : { &glide, &jump })
    {
        b->setRadioGroupId (20);
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    glide.setTooltip ("Knobs glide between neighbouring snapshots");
    jump.setTooltip ("Knobs jump to the nearest snapshot");
    onSelected (glide, [this] { ctx.proc.modifyState ("Morph glide", [] (PluginState& s) { s.morph.glide = true; }); });
    onSelected (jump, [this] { ctx.proc.modifyState ("Morph jump", [] (PluginState& s) { s.morph.glide = false; }); });

    for (int i = 0; i < NoteValue::kNumChoices; ++i)
        jumpGrid.addItem (i == 0 ? String ("Jump immediately") : "Jump on " + noteName (NoteValue::fromIndex (i)), i + 1);
    jumpGrid.setTooltip ("Jump mode: wait for this beat grid before switching snapshots");
    jumpGrid.onChange = [this] {
        const int i = jumpGrid.getSelectedId() - 1;
        if (i >= 0)
            ctx.proc.modifyState ("Jump grid", [i] (PluginState& s) { s.morph.jumpSync = NoteValue::fromIndex (i); });
    };
    addChildComponent (jumpGrid);

    morph.setSliderStyle (Slider::LinearHorizontal);
    morph.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    morphAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (ctx.params(), "morph", morph);
    morph.onRightClick = [this] { ctx.paramMenu (ctx.layout().indexOf ("morph")); };
    addAndMakeVisible (morph);
    rebuild();
}

void MorphPage::rebuild()
{
    const auto& st = ctx.proc.getState();
    const auto& m = st.morph;
    glide.setToggleState (m.glide, dontSendNotification);
    jump.setToggleState (! m.glide, dontSendNotification);
    jumpGrid.setVisible (! m.glide);
    jumpGrid.setSelectedId (m.jumpSync.toIndex() + 1, dontSendNotification);
    for (int k = 0; k < kNumMorphSnapshots; ++k)
    {
        recall[(size_t) k].setEnabled (m.stored[(size_t) k]);
        if (! names[(size_t) k].isBeingEdited())
            names[(size_t) k].setText (st.morphNames[(size_t) k], dontSendNotification);
    }
    repaint();
}

void MorphPage::refresh()
{
    const float pos = ctx.proc.getEngine().getGuiMorph();
    const int j = ctx.proc.getEngine().getGuiMorphJump();
    if (std::abs (pos - shownMorph) > 1.0e-4f || j != shownJump)
    {
        shownMorph = pos;
        shownJump = j;
        repaint();
    }
}

void MorphPage::storeCurrent (int k)
{
    std::array<float, kNumSlots> values {};
    for (int slot = 0; slot < kNumSlots; ++slot)
        values[(size_t) slot] = ctx.proc.hostParameter (ctx.layout().indexOf (ParameterLayout::knobId (slot)))->getValue();
    ctx.proc.modifyState ("Store snapshot", [k, values] (PluginState& st) {
        st.morph.snapshots[(size_t) k] = values;
        st.morph.stored[(size_t) k] = true;
    });
}

void MorphPage::copySnapshot (int k)
{
    if (ctx.proc.getState().morph.stored[(size_t) k])
        morphClipboard() = ctx.proc.getState().morph.snapshots[(size_t) k];
}

void MorphPage::pasteSnapshot (int k)
{
    if (! morphClipboard())
        return;
    const auto values = *morphClipboard();
    ctx.proc.modifyState ("Paste snapshot", [k, values] (PluginState& st) {
        st.morph.snapshots[(size_t) k] = values;
        st.morph.stored[(size_t) k] = true;
    });
}

void MorphPage::clearSnapshot (int k)
{
    ctx.proc.modifyState ("Clear snapshot", [k] (PluginState& st) {
        st.morph.snapshots[(size_t) k] = {};
        st.morph.stored[(size_t) k] = false;
        st.morphNames[(size_t) k] = {};
    });
}

void MorphPage::randomFill (int k, bool variation)
{
    std::array<float, kNumSlots> values {};
    auto& rng = Random::getSystemRandom();
    for (int slot = 0; slot < kNumSlots; ++slot)
    {
        if (variation)
        {
            const float now = ctx.proc.hostParameter (ctx.layout().indexOf (ParameterLayout::knobId (slot)))->getValue();
            values[(size_t) slot] = jlimit (0.0f, 1.0f, now + (rng.nextFloat() * 2.0f - 1.0f) * 0.15f);
        }
        else
        {
            values[(size_t) slot] = rng.nextFloat();
        }
    }
    ctx.proc.modifyState (variation ? "Random variation" : "Random snapshot", [k, values] (PluginState& st) {
        st.morph.snapshots[(size_t) k] = values;
        st.morph.stored[(size_t) k] = true;
    });
}

void MorphPage::showCardMenu (int k)
{
    const bool stored = ctx.proc.getState().morph.stored[(size_t) k];
    PopupMenu menu;
    menu.addSectionHeader ("Snapshot " + String (k + 1));
    menu.addItem (1, "Copy", stored);
    menu.addItem (2, "Paste", morphClipboard().has_value());
    menu.addItem (3, "Clear", stored);
    menu.addSeparator();
    menu.addItem (4, "Random fill");
    menu.addItem (5, "Random variation of the current knobs");
    menu.addSeparator();
    menu.addItem (6, "Rename...");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&menuButtons[(size_t) k]), [this, k] (int id) {
        switch (id)
        {
            case 1: copySnapshot (k); break;
            case 2: pasteSnapshot (k); break;
            case 3: clearSnapshot (k); break;
            case 4: randomFill (k, false); break;
            case 5: randomFill (k, true); break;
            case 6: names[(size_t) k].showEditor(); break;
            default: break;
        }
    });
}

Rectangle<int> MorphPage::barsArea (int k) const
{
    return cards[(size_t) k].reduced (10).withTrimmedTop (30);
}

int MorphPage::cardAt (Point<int> p) const
{
    for (int k = 0; k < kNumMorphSnapshots; ++k)
        if (cards[(size_t) k].contains (p))
            return k;
    return -1;
}

void MorphPage::setBar (int k, Point<int> p)
{
    const auto bars = barsArea (k);
    const int slot = jlimit (0, kNumSlots - 1, (p.x - bars.getX()) * kNumSlots / std::max (1, bars.getWidth()));
    const float v = jlimit (0.0f, 1.0f, (float) (bars.getBottom() - p.y) / (float) std::max (1, bars.getHeight()));
    ctx.proc.modifyState ("Edit snapshot", [k, slot, v] (PluginState& st) {
        st.morph.snapshots[(size_t) k][(size_t) slot] = v;
        st.morph.stored[(size_t) k] = true;
    });
}

void MorphPage::mouseDown (const MouseEvent& e)
{
    const int k = cardAt (e.getPosition());
    if (k < 0)
        return;
    if (e.mods.isPopupMenu())
    {
        showCardMenu (k);
        return;
    }
    if (barsArea (k).contains (e.getPosition()))
    {
        dragSnapshot = k;
        ctx.proc.beginUndoStep(); // one undo step per stroke
        setBar (k, e.getPosition());
    }
}

void MorphPage::mouseDrag (const MouseEvent& e)
{
    if (dragSnapshot >= 0)
        setBar (dragSnapshot, e.getPosition());
}

void MorphPage::mouseUp (const MouseEvent&)
{
    if (dragSnapshot >= 0)
        ctx.proc.endUndoStep();
    dragSnapshot = -1;
}

void MorphPage::paint (Graphics& g)
{
    const auto& st = ctx.proc.getState();
    const auto& m = st.morph;

    g.setColour (theme::text);
    g.setFont (theme::font (15.0f, true));
    g.drawText ("Morph", 16, 16, 200, 22, Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f));
    g.drawText ("Store the 8 knob positions in snapshots. The fader moves through the stored ones; empty ones are skipped. "
                "Drag a card's bars to edit it.",
                16, 38, 900, 18, Justification::centredLeft);

    // Where the fader is.
    const float pos = ctx.proc.getEngine().getGuiMorph();
    int a = -1, b = -1;
    float t = 0.0f;
    const bool any = Morph::position (pos, m, a, b, t);
    std::array<float, kNumMorphSnapshots> share {};
    int applied = -1, next = -1;
    if (any)
    {
        if (m.glide)
        {
            share[(size_t) a] += 1.0f - t;
            share[(size_t) b] += t;
        }
        else
        {
            applied = ctx.proc.getEngine().getGuiMorphJump();
            if (applied < 0 || ! m.stored[(size_t) applied])
                applied = Morph::jumpTarget (pos, m);
            next = Morph::jumpTarget (pos, m);
            share[(size_t) applied] = 1.0f;
        }
    }

    // Ruler: one tick per stored snapshot under the fader.
    {
        int list[kNumMorphSnapshots];
        const int n = m.storedList (list);
        g.setFont (theme::font (11.0f, true));
        for (int i = 0; i < n; ++i)
        {
            const float x = (float) morph.getX() + (float) morph.getPositionOfValue (n > 1 ? (double) i / (n - 1) : 0.0);
            const bool lit = share[(size_t) list[i]] > 0.001f;
            g.setColour (lit ? theme::accent : theme::textDim);
            g.fillRect (x - 0.75f, (float) rulerArea.getY(), 1.5f, 6.0f);
            g.drawText (String (list[i] + 1), Rectangle<float> (x - 15.0f, (float) rulerArea.getY() + 6.0f, 30.0f, 14.0f),
                        Justification::centred);
        }
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        if (n == 0)
            g.drawText ("Nothing stored yet: the fader has no effect", rulerArea, Justification::centredLeft);
    }

    // Now: the 8 knob positions the Morph gives.
    theme::drawWell (g, nowArea.toFloat(), 6.0f);
    {
        auto r = nowArea.reduced (8, 6);
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f, true));
        g.drawText ("Now", r.removeFromLeft (30), Justification::centredLeft);
        float now[kNumSlots] = {};
        const bool have = m.glide ? Morph::evaluate (pos, m, now) : Morph::evaluateSnapshot (applied, m, now);
        const float bw = (float) r.getWidth() / kNumSlots;
        for (int s = 0; s < kNumSlots; ++s)
        {
            const auto col = Rectangle<float> ((float) r.getX() + (float) s * bw + 2.0f, (float) r.getY(), bw - 4.0f, (float) r.getHeight() - 12.0f);
            g.setColour (Colour (0xff15161a));
            g.fillRoundedRectangle (col, 2.0f);
            if (have)
            {
                g.setColour (ctx.slotColour (s));
                g.fillRoundedRectangle (col.withTop (col.getBottom() - col.getHeight() * now[s]), 2.0f);
            }
            g.setColour (theme::textDim);
            g.setFont (theme::font (9.0f));
            g.drawText (String (s + 1), col.withY (col.getBottom()).withHeight (12.0f), Justification::centred);
        }
    }

    for (int k = 0; k < kNumMorphSnapshots; ++k)
    {
        const auto card = cards[(size_t) k].toFloat();
        const bool stored = m.stored[(size_t) k];
        theme::drawPanel (g, card, 8.0f);
        if (share[(size_t) k] > 0.001f)
        {
            g.setColour (theme::accent.withAlpha (0.25f + 0.75f * share[(size_t) k]));
            g.drawRoundedRectangle (card.reduced (1.0f), 8.0f, 2.0f);
        }
        g.setColour (stored ? theme::text : theme::textDim);
        g.setFont (theme::font (13.0f, true));
        g.drawText (String (k + 1), card.withHeight (30.0f).withTrimmedLeft (10.0f).withWidth (24.0f), Justification::centredLeft);
        if (st.morphNames[(size_t) k].isEmpty() && ! names[(size_t) k].isBeingEdited())
        {
            g.setColour (theme::textDim.withAlpha (0.5f));
            g.setFont (theme::font (11.0f));
            g.drawText (stored ? "name" : "", names[(size_t) k].getBounds().translated (4, 0), Justification::centredLeft);
        }

        // Share of this snapshot at the fader position.
        const auto& nameBox = names[(size_t) k].getBounds();
        String tag;
        if (m.glide && share[(size_t) k] > 0.001f)
            tag = String (roundToInt (share[(size_t) k] * 100.0f)) + "%";
        else if (! m.glide && k == applied)
            tag = "now";
        else if (! m.glide && k == next)
            tag = "next";
        if (tag.isNotEmpty())
        {
            const auto chip = Rectangle<float> ((float) nameBox.getRight() + 2.0f, (float) nameBox.getY() + 3.0f, 40.0f, 18.0f);
            g.setColour (theme::accent.withAlpha (tag == "next" ? 0.35f : 0.9f));
            g.fillRoundedRectangle (chip, 9.0f);
            g.setColour (Colour (0xff1a1b1f));
            g.setFont (theme::font (10.0f, true));
            g.drawText (tag, chip, Justification::centred);
        }

        // 8 bars: the stored knob positions, in each slot's colour.
        const auto bars = barsArea (k).toFloat();
        const float bw = bars.getWidth() / kNumSlots;
        for (int s = 0; s < kNumSlots; ++s)
        {
            const auto col = Rectangle<float> (bars.getX() + (float) s * bw + 2.0f, bars.getY(), bw - 4.0f, bars.getHeight());
            g.setColour (theme::well.withAlpha (stored ? 1.0f : 0.5f));
            g.fillRoundedRectangle (col, 2.0f);
            if (stored)
            {
                const float v = m.snapshots[(size_t) k][(size_t) s];
                g.setColour (ctx.slotColour (s));
                g.fillRoundedRectangle (col.withTop (col.getBottom() - col.getHeight() * v), 2.0f);
            }
        }
        if (! stored)
        {
            g.setColour (theme::textDim);
            g.setFont (theme::font (11.0f));
            g.drawText ("Empty: Store, or drag the bars", bars, Justification::centred);
        }
    }
}

void MorphPage::resized()
{
    nowArea = { getWidth() - 16 - 230, 62, 230, 60 };
    auto top = Rectangle<int> (16, 66, nowArea.getX() - 32, 30);
    jumpGrid.setBounds (top.removeFromRight (150));
    top.removeFromRight (6);
    jump.setBounds (top.removeFromRight (60));
    top.removeFromRight (4);
    glide.setBounds (top.removeFromRight (60));
    top.removeFromRight (16);
    morph.setBounds (top);
    rulerArea = { morph.getX(), morph.getBottom() + 2, morph.getWidth(), 22 };

    const auto grid = Rectangle<int> (16, 134, getWidth() - 32, getHeight() - 146);
    const int cw = (grid.getWidth() - 30) / 4, ch = (grid.getHeight() - 30) / 4;
    for (int k = 0; k < kNumMorphSnapshots; ++k)
    {
        const auto card = Rectangle<int> (grid.getX() + (k % 4) * (cw + 10), grid.getY() + (k / 4) * (ch + 10), cw, ch);
        cards[(size_t) k] = card;
        auto title = card.reduced (8, 0).withHeight (30).reduced (0, 4);
        menuButtons[(size_t) k].setBounds (title.removeFromRight (26));
        title.removeFromRight (4);
        storeButtons[(size_t) k].setBounds (title.removeFromRight (52));
        title.removeFromRight (4);
        recall[(size_t) k].setBounds (title.removeFromRight (56));
        title.removeFromLeft (22);
        title.removeFromRight (46); // share chip
        names[(size_t) k].setBounds (title);
    }
}

// ============================================================ SettingsPage

namespace
{
const char* const kPanelTitles[] = { "Audio", "Presets & state", "MIDI", "Display", "About" };
constexpr int kRowStep = 58, kSettingsRowsTop = 40, kLabelWidth = 150;
} // namespace

SettingsPage::SettingsPage (EditorContext& c, std::function<void (float)> onZoom) : Page (c), setZoom (std::move (onZoom))
{
    for (auto* b : { &live, &quality })
    {
        b->setRadioGroupId (30);
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    onSelected (live, [this] { ctx.proc.modifyState ("Live mode", [] (PluginState& s) { s.settings.quality = QualityMode::Live; }); });
    onSelected (quality, [this] { ctx.proc.modifyState ("Quality mode", [] (PluginState& s) { s.settings.quality = QualityMode::Quality; }); });

    auto toggle = [this] (ToggleButton& t, std::function<void (PluginState&, bool)> set) {
        t.onClick = [this, &t, set] {
            const bool on = t.getToggleState();
            ctx.proc.modifyState ("Setting", [set, on] (PluginState& s) { set (s, on); });
        };
        addAndMakeVisible (t);
    };
    toggle (resetKnobs, [] (PluginState& s, bool on) { s.settings.resetKnobsOnLoad = on; });
    toggle (ccLock, [] (PluginState& s, bool on) { s.settings.ccRecallLock = on; });
    toggle (stopWithHost, [] (PluginState& s, bool on) { s.settings.stopWithHost = on; });
    toggle (routingLock, [] (PluginState& s, bool on) { s.settings.routingLock = on; });
    toggle (softTakeover, [] (PluginState& s, bool on) { s.settings.softTakeover = on; });
    toggle (tooltips, [] (PluginState& s, bool on) { s.settings.tooltips = on; });
    openGL.onClick = [this] {
        plugin::GlobalDefaults::setUseOpenGL (openGL.getToggleState());
        repaint();
    };
    addAndMakeVisible (openGL);

    for (int b : { 1, 2, 4, 8 })
        bufferBars.addItem (String (b) + (b == 1 ? " bar" : " bars"), b);
    bufferBars.onChange = [this] {
        const int b = bufferBars.getSelectedId();
        ctx.proc.modifyState ("Buffer length", [b] (PluginState& s) { s.settings.bufferBars = b; });
    };
    for (int n = 0; n < 12; ++n)
        keyRoot.addItem (kNoteNames[n], n + 1);
    keyRoot.onChange = [this] {
        const int r = keyRoot.getSelectedId() - 1;
        ctx.proc.modifyState ("Song key", [r] (PluginState& s) { s.settings.keyRoot = r; });
    };
    for (int n = 0; n < kNumScales; ++n)
        keyScale.addItem (kScaleNames[n], n + 1);
    keyScale.onChange = [this] {
        const int sc = keyScale.getSelectedId() - 1;
        ctx.proc.modifyState ("Song scale", [sc] (PluginState& s) { s.settings.keyScale = sc; });
    };
    for (int z : { 75, 100, 125, 150, 200 })
        zoom.addItem (String (z) + "%", z);
    zoom.onChange = [this] {
        if (zoom.getSelectedId() > 0)
            setZoom ((float) zoom.getSelectedId() / 100.0f);
    };

    limiterRelease.setSliderStyle (Slider::LinearHorizontal);
    limiterRelease.setTextBoxStyle (Slider::TextBoxRight, false, 64, 22);
    limiterRelease.setRange (10.0, 500.0, 1.0);
    limiterRelease.setTextValueSuffix (" ms");
    limiterRelease.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    limiterRelease.setColour (Slider::textBoxBackgroundColourId, theme::well);
    limiterRelease.setColour (Slider::textBoxTextColourId, theme::text);
    limiterRelease.onDragStart = [this] { ctx.proc.beginUndoStep(); };
    limiterRelease.onDragEnd = [this] { ctx.proc.endUndoStep(); };
    limiterRelease.onValueChange = [this] {
        const float v = (float) limiterRelease.getValue();
        ctx.proc.modifyState ("Limiter release", [v] (PluginState& s) { s.settings.limiterReleaseMs = v; });
    };
    resetMidi.setTooltip ("Back to CC 1-8 on the 8 main knobs");
    resetMidi.onClick = [this] {
        ctx.proc.resetMidiMappings();
        repaint();
    };

    openFolder.setTooltip ("Show the preset folder");
    openFolder.onClick = [] {
        const auto dir = plugin::GlobalDefaults::presetRoot();
        dir.createDirectory();
        dir.startAsProcess();
    };
    changeFolder.setTooltip ("Choose another folder for all Mod8 presets and banks");
    changeFolder.onClick = [this] { choosePresetFolder(); };
    defaultFolder.setTooltip ("Back to Documents/Mod8/Presets");
    defaultFolder.onClick = [this] {
        plugin::GlobalDefaults::setPresetRoot ({});
        resized();
        repaint();
    };

    for (Component* comp : std::initializer_list<Component*> { &bufferBars, &keyRoot, &keyScale, &zoom, &limiterRelease, &resetMidi,
                                                                &openFolder, &changeFolder, &defaultFolder })
        addAndMakeVisible (comp);
    rebuild();
}

void SettingsPage::choosePresetFolder()
{
    ctx.chooser = std::make_unique<FileChooser> ("Folder for Mod8 presets", plugin::GlobalDefaults::presetRoot());
    ctx.chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this] (const FileChooser& fc) {
        const auto dir = fc.getResult();
        if (dir.isDirectory())
        {
            plugin::GlobalDefaults::setPresetRoot (dir);
            resized();
            repaint();
        }
    });
}

void SettingsPage::rebuild()
{
    const auto& st = ctx.proc.getState().settings;
    live.setToggleState (st.quality == QualityMode::Live, dontSendNotification);
    quality.setToggleState (st.quality == QualityMode::Quality, dontSendNotification);
    resetKnobs.setToggleState (st.resetKnobsOnLoad, dontSendNotification);
    ccLock.setToggleState (st.ccRecallLock, dontSendNotification);
    stopWithHost.setToggleState (st.stopWithHost, dontSendNotification);
    routingLock.setToggleState (st.routingLock, dontSendNotification);
    softTakeover.setToggleState (st.softTakeover, dontSendNotification);
    tooltips.setToggleState (st.tooltips, dontSendNotification);
    openGL.setToggleState (plugin::GlobalDefaults::useOpenGL(), dontSendNotification);
    bufferBars.setSelectedId (st.bufferBars, dontSendNotification);
    keyRoot.setSelectedId (st.keyRoot + 1, dontSendNotification);
    keyScale.setSelectedId (st.keyScale + 1, dontSendNotification);
    shownZoom = 0;
    refresh();
    if (! limiterRelease.isMouseButtonDown())
        limiterRelease.setValue (st.limiterReleaseMs, dontSendNotification);
    repaint();
}

void SettingsPage::refresh()
{
    // MIDI Learn and dragging the window's corner do not rebuild the page.
    uint32_t midi = 0;
    for (int cc = 0; cc < 128; ++cc)
        midi = midi * 31u + (uint32_t) (ctx.proc.getMidiMapping (cc) + 1);
    if (midi != shownMidi)
    {
        shownMidi = midi;
        repaint();
    }
    const int percent = roundToInt (ctx.proc.getState().settings.zoom * 100.0f);
    if (percent != shownZoom)
    {
        shownZoom = percent;
        zoom.setSelectedId (percent, dontSendNotification);
        if (zoom.getSelectedId() == 0)
            zoom.setText (String (percent) + "%", dontSendNotification);
    }
}

Rectangle<int> SettingsPage::rowLine (Panel p, int row) const
{
    const auto& panel = panels[(size_t) p];
    return { panel.getX() + 14, panel.getY() + kSettingsRowsTop + row * kRowStep, panel.getWidth() - 28, 28 };
}

void SettingsPage::addRow (Panel p, int row, const String& label, const String& help)
{
    rows.push_back ({ rowLine (p, row), label, help });
}

void SettingsPage::paint (Graphics& g)
{
    g.setColour (theme::text);
    g.setFont (theme::font (15.0f, true));
    g.drawText ("Settings", 16, 16, 200, 22, Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f));
    g.drawText ("Preferences you change are remembered for new Mod8 instances; every project still keeps its own.", 16, 38, 900,
                18, Justification::centredLeft);

    for (int p = 0; p < kNumPanels; ++p)
    {
        const auto panel = panels[(size_t) p];
        theme::drawPanel (g, panel.toFloat());
        g.setColour (theme::text);
        g.setFont (theme::font (13.0f, true));
        g.drawText (kPanelTitles[p], panel.getX() + 14, panel.getY() + 10, 300, 20, Justification::centredLeft);
    }

    for (const auto& row : rows)
    {
        if (row.label.isNotEmpty())
        {
            g.setColour (theme::textSoft);
            g.setFont (theme::font (12.5f));
            g.drawText (row.label, row.line.withWidth (kLabelWidth), Justification::centredLeft);
        }
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        const int helpX = row.label.isNotEmpty() ? row.line.getX() : row.line.getX() + 24;
        g.drawFittedText (row.help, helpX, row.line.getBottom() + 2, row.line.getRight() - helpX, 16, Justification::centredLeft, 1, 0.9f);
    }

    // MIDI CC mappings, two columns.
    g.setColour (theme::textSoft);
    g.setFont (theme::font (12.0f, true));
    g.drawText ("CC mappings (right-click any control for MIDI Learn)", midiList.withHeight (18), Justification::centredLeft);
    const int colW = midiList.getWidth() / 2, rowsPerCol = std::max (1, (midiList.getHeight() - 24) / 20);
    int shown = 0, total = 0;
    g.setFont (theme::font (12.0f));
    for (int cc = 0; cc < 128; ++cc)
    {
        const int idx = ctx.proc.getMidiMapping (cc);
        if (idx < 0)
            continue;
        ++total;
        if (shown >= rowsPerCol * 2)
            continue;
        const int x = midiList.getX() + (shown / rowsPerCol) * colW, y = midiList.getY() + 24 + (shown % rowsPerCol) * 20;
        g.setColour (theme::text);
        g.drawText ("CC " + String (cc), x, y, 52, 18, Justification::centredLeft);
        g.setColour (theme::textSoft);
        g.drawText (ctx.layout().all()[(size_t) idx].name, x + 54, y, colW - 60, 18, Justification::centredLeft);
        ++shown;
    }
    g.setColour (theme::textDim);
    if (total == 0)
        g.drawText ("No CC mappings", midiList.withTrimmedTop (24).withHeight (18), Justification::centredLeft);
    else if (total > shown)
        g.drawText ("+ " + String (total - shown) + " more", resetMidi.getRight() + 12, resetMidi.getY(), 120, resetMidi.getHeight(),
                    Justification::centredLeft);

    // About.
    auto about = panels[About].reduced (14, 0).withTrimmedTop (36);
    g.setColour (theme::text);
    g.setFont (theme::font (12.5f, true));
    // Builds are named "Mod8 v2", "Mod8 v2.1" ...: major[.minor] of the version.
    const auto version = StringArray::fromTokens (MOD8_VERSION_STRING, ".", {});
    String shortVersion = "v" + version[0];
    if (version.size() > 1 && version[1] != "0")
        shortVersion << "." << version[1];
    g.drawText ("Mod8 " + shortVersion + "  (" MOD8_VERSION_STRING ")  by AATM", about.removeFromTop (20), Justification::centredLeft);
    g.setColour (theme::textSoft);
    g.setFont (theme::font (11.5f));
    g.drawFittedText ("Free software under the GNU AGPL v3: use, study, change and share it; when you share it, share the source too.",
                      about.removeFromTop (34), Justification::topLeft, 2, 1.0f);
    g.setColour (theme::textDim);
    g.drawFittedText ("Made with JUCE 8 (AGPLv3). Inter typeface by Rasmus Andersson (SIL Open Font Licence 1.1).",
                      about.removeFromTop (34), Justification::topLeft, 2, 1.0f);
}

void SettingsPage::resized()
{
    const int top = 64, bottom = getHeight() - 12;
    panels[Audio] = { 16, top, 400, bottom - top };
    panels[PresetsPanel] = { 428, top, 400, 236 };
    panels[Display] = { 428, top + 248, 400, bottom - top - 248 };
    panels[Midi] = { 840, top, getWidth() - 856, 376 };
    panels[About] = { 840, top + 388, getWidth() - 856, bottom - top - 388 };

    rows.clear();
    auto control = [] (Rectangle<int> line) { return line.withTrimmedLeft (kLabelWidth + 10); };

    // Audio.
    addRow (Audio, 0, "Processing", "Live: zero latency. Quality: 6.8 ms latency (48 kHz) for cleaner processing.");
    {
        auto r = control (rowLine (Audio, 0));
        live.setBounds (r.removeFromLeft (70));
        r.removeFromLeft (4);
        quality.setBounds (r.removeFromLeft (90));
    }
    addRow (Audio, 1, {}, "When playback stops the effects switch off; their tails ring out.");
    stopWithHost.setBounds (rowLine (Audio, 1));
    addRow (Audio, 2, "Shared buffer", "How much recent audio the loop effects can reach.");
    bufferBars.setBounds (control (rowLine (Audio, 2)).withWidth (120));
    addRow (Audio, 3, "Song key", "Used by the effects that pitch to a scale.");
    {
        auto r = control (rowLine (Audio, 3));
        keyRoot.setBounds (r.removeFromLeft (70));
        r.removeFromLeft (6);
        keyScale.setBounds (r);
    }
    addRow (Audio, 4, "Limiter release", "How quickly the output limiter lets go.");
    limiterRelease.setBounds (control (rowLine (Audio, 4)));

    // Presets & state.
    addRow (PresetsPanel, 0, {}, "Presets load with every effect off; turn the knobs up to bring them in.");
    resetKnobs.setBounds (rowLine (PresetsPanel, 0));
    addRow (PresetsPanel, 1, {}, "Loading a preset keeps the current routing (also on the Routing page).");
    routingLock.setBounds (rowLine (PresetsPanel, 1));
    addRow (PresetsPanel, 2, "Preset folder", plugin::GlobalDefaults::presetRoot().getFullPathName());
    {
        auto r = control (rowLine (PresetsPanel, 2));
        openFolder.setBounds (r.removeFromLeft (64));
        r.removeFromLeft (4);
        changeFolder.setBounds (r.removeFromLeft (86));
        r.removeFromLeft (4);
        defaultFolder.setBounds (r.removeFromLeft (70));
    }

    // MIDI.
    addRow (Midi, 0, {}, "Loading a preset keeps your MIDI CC mappings.");
    ccLock.setBounds (rowLine (Midi, 0));
    addRow (Midi, 1, {}, "A controller takes over only once it reaches the parameter's value (no jumps).");
    softTakeover.setBounds (rowLine (Midi, 1));
    midiList = panels[Midi].reduced (14, 0).withTrimmedTop (kSettingsRowsTop + 2 * kRowStep + 4).withTrimmedBottom (48);
    resetMidi.setBounds (panels[Midi].getX() + 14, panels[Midi].getBottom() - 40, 170, 28);

    // Display.
    addRow (Display, 0, "Window size", "You can also drag the window's corner.");
    zoom.setBounds (control (rowLine (Display, 0)).withWidth (120));
    addRow (Display, 1, {}, "Help text when the mouse rests on a control.");
    tooltips.setBounds (rowLine (Display, 1));
    addRow (Display, 2, {}, "Draws with the graphics card. Turn off if the window flickers; applies when it reopens.");
    openGL.setBounds (rowLine (Display, 2));
}

} // namespace mod8::gui
