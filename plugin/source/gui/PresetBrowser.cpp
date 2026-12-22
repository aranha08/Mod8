#include "PresetBrowser.h"

namespace mod8::gui
{

using namespace juce;
using plugin::PresetItem;

namespace
{
void drawStar (Graphics& g, Rectangle<float> r, bool filled, Colour colour)
{
    Path star;
    star.addStar (r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.5f, -MathConstants<float>::halfPi * 0.0f);
    g.setColour (colour);
    if (filled)
        g.fillPath (star);
    else
        g.strokePath (star, PathStrokeType (1.2f));
}
} // namespace

struct PresetBrowser::CategoryModel final : public ListBoxModel
{
    explicit CategoryModel (PresetBrowser& b) : owner (b) {}
    int getNumRows() override { return owner.categoryRows.size(); }
    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (selected)
        {
            g.setColour (Colour (0xff2c2f37));
            g.fillRoundedRectangle (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f, 5.0f);
        }
        const auto name = owner.categoryRows[row];
        const bool header = name.startsWith ("--");
        g.setColour (header ? theme::textDim : (selected ? theme::text : theme::textSoft));
        g.setFont (theme::font (header ? 10.5f : 12.5f, selected || header));
        g.drawText (header ? name.substring (2).toUpperCase() : name, 12, 0, w - 16, h, Justification::centredLeft);
    }
    void selectedRowsChanged (int row) override
    {
        if (row >= 0 && ! owner.categoryRows[row].startsWith ("--"))
        {
            owner.category = owner.categoryRows[row];
            owner.refilter();
        }
    }
    PresetBrowser& owner;
};

struct PresetBrowser::PresetModel final : public ListBoxModel
{
    explicit PresetModel (PresetBrowser& b) : owner (b) {}
    int getNumRows() override { return owner.numVisible(); }
    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (row >= owner.numVisible())
            return;
        const auto& item = owner.visibleItem (row);
        if (selected)
        {
            g.setColour (Colour (0xff2c2f37));
            g.fillRoundedRectangle (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f, 5.0f);
        }
        const bool fav = plugin::isFavourite (item.key);
        drawStar (g, Rectangle<float> (8.0f, (float) h * 0.5f - 7.0f, 14.0f, 14.0f), fav, fav ? theme::accent : theme::textDim);
        const bool current = item.key == owner.ctx.proc.getState().presetKey;
        g.setColour (current ? theme::accent : theme::text);
        g.setFont (theme::font (12.5f, current));
        g.drawText (item.name, 30, 0, w - 200, h, Justification::centredLeft);
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        g.drawText (item.category, w - 170, 0, 160, h, Justification::centredRight);
    }
    void listBoxItemClicked (int row, const MouseEvent& e) override
    {
        if (e.x < 28)
            owner.toggleFavourite (row);
        else
            owner.selectRow (row);
    }
    void listBoxItemDoubleClicked (int row, const MouseEvent& e) override
    {
        if (e.x >= 28)
            owner.loadRow (row);
    }
    void returnKeyPressed (int row) override { owner.loadRow (row); }
    PresetBrowser& owner;
};

PresetBrowser::PresetBrowser (EditorContext& c)
    : ctx (c), categoryModel (std::make_unique<CategoryModel> (*this)), presetModel (std::make_unique<PresetModel> (*this))
{
    for (auto* list : { &categories, &presets })
    {
        list->setColour (ListBox::backgroundColourId, theme::well);
        list->setColour (ListBox::outlineColourId, theme::panelEdge);
        list->setRowHeight (26);
        addAndMakeVisible (*list);
    }
    categories.setModel (categoryModel.get());
    presets.setModel (presetModel.get());

    search.setTextToShowWhenEmpty ("Search presets", theme::textDim);
    search.setColour (TextEditor::backgroundColourId, theme::well);
    search.setColour (TextEditor::outlineColourId, theme::panelEdge);
    search.setColour (TextEditor::textColourId, theme::text);
    search.setFont (theme::font (13.0f));
    search.onTextChange = [this] { refilter(); };
    search.onReturnKey = [this] {
        if (numVisible() > 0)
            loadRow (std::max (0, presets.getSelectedRow()));
    };
    addAndMakeVisible (search);

    loadButton.setColour (TextButton::buttonColourId, theme::accent.withAlpha (0.85f));
    loadButton.setColour (TextButton::textColourOffId, Colour (0xff1a1b1f));
    loadButton.onClick = [this] { loadRow (presets.getSelectedRow()); };
    closeButton.onClick = [this] {
        setVisible (false);
        if (onClose)
            onClose();
    };
    addAndMakeVisible (loadButton);
    addAndMakeVisible (closeButton);
}

PresetBrowser::~PresetBrowser()
{
    categories.setModel (nullptr);
    presets.setModel (nullptr);
}

void PresetBrowser::open()
{
    all = plugin::listGlobalPresets();
    categoryRows.clear();
    categoryRows.add (kAll);
    categoryRows.add (kFavourites);
    categoryRows.add ("--Factory");
    for (const auto& c : plugin::FactoryLibrary::get().categories())
        categoryRows.add (c);
    juce::StringArray user;
    for (const auto& item : all)
        if (! item.factory)
            user.addIfNotAlreadyThere (item.category);
    if (! user.isEmpty())
    {
        categoryRows.add ("--User");
        categoryRows.addArray (user);
    }
    categories.updateContent();
    if (! categoryRows.contains (category))
        category = kAll;
    categories.selectRow (categoryRows.indexOf (category), true, true);
    refilter();
    // Select the current preset.
    for (int row = 0; row < numVisible(); ++row)
        if (visibleItem (row).key == ctx.proc.getState().presetKey)
        {
            selectRow (row);
            presets.scrollToEnsureRowIsOnscreen (row);
        }
    search.grabKeyboardFocus();
}

void PresetBrowser::setCategory (const String& name)
{
    category = name;
    categories.selectRow (categoryRows.indexOf (name), true, true); // the list follows
    refilter();
}

void PresetBrowser::setSearch (const String& text) { search.setText (text, true); }

void PresetBrowser::refilter()
{
    const auto words = StringArray::fromTokens (search.getText().toLowerCase(), true);
    const auto favs = plugin::favourites();
    visible.clear();
    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& item = all[(size_t) i];
        if (category == kFavourites ? ! favs.contains (item.key) : (category != kAll && item.category != category))
            continue;
        const auto haystack = (item.name + " " + item.category + " " + item.description).toLowerCase();
        bool match = true;
        for (const auto& w : words)
            match = match && haystack.contains (w);
        if (match)
            visible.push_back (i);
    }
    presets.updateContent();
    presets.deselectAllRows();
    selected = -1;
    selectedData = juce::var();
    repaint();
}

void PresetBrowser::selectRow (int row)
{
    if (row < 0 || row >= numVisible())
        return;
    presets.selectRow (row, false, true);
    selected = row;
    selectedData = visibleItem (row).load();
    repaint (detailsArea);
}

void PresetBrowser::loadRow (int row)
{
    if (row < 0 || row >= numVisible())
        return;
    const auto& item = visibleItem (row);
    ctx.proc.loadGlobalPreset (item.load(), item.key, item.name);
    selectRow (row);
    presets.repaint();
}

void PresetBrowser::toggleFavourite (int row)
{
    if (row < 0 || row >= numVisible())
        return;
    const auto key = visibleItem (row).key;
    plugin::setFavourite (key, ! plugin::isFavourite (key));
    ++ctx.guiVersion; // the header star follows
    if (category == kFavourites)
        refilter();
    presets.repaint();
}

void PresetBrowser::paint (Graphics& g)
{
    g.fillAll (theme::background);
    g.setColour (theme::text);
    g.setFont (theme::font (15.0f, true));
    g.drawText ("Presets", 16, 12, 200, 24, Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f));
    g.drawText ("Click the star to mark a favourite. Double-click to load; the browser stays open so you can try the next one.",
                120, 12, 800, 24, Justification::centredLeft);

    theme::drawPanel (g, detailsArea.toFloat());
    auto r = detailsArea.reduced (16, 14);
    if (selected < 0 || selected >= numVisible())
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (12.0f));
        g.drawText ("Select a preset to see what it does.", r, Justification::centredTop);
        return;
    }
    const auto& item = visibleItem (selected);
    g.setColour (theme::text);
    g.setFont (theme::font (16.0f, true));
    g.drawText (item.name, r.removeFromTop (24), Justification::centredLeft);
    g.setColour (theme::accent);
    g.setFont (theme::font (12.0f, true));
    g.drawText (item.category + (item.factory ? "  -  Factory (read-only)" : ""), r.removeFromTop (20), Justification::centredLeft);
    r.removeFromTop (8);
    g.setColour (theme::textSoft);
    g.setFont (theme::font (12.5f));
    const auto description = item.description.isNotEmpty() ? item.description : String ("No description.");
    g.drawFittedText (description, r.removeFromTop (54), Justification::topLeft, 3, 1.0f);

    // What it uses: effects per slot, routing steps, Morph scenes.
    const auto state = selectedData["state"];
    StringArray effects;
    if (auto* slots = state["slots"].getArray())
        for (int s = 0; s < slots->size(); ++s)
        {
            const int e = ctx.layout().effectIndex ((*slots)[s]["effect"].toString());
            if (e >= 0)
                effects.add (String (s + 1) + "  " + ctx.layout().effectInfo (e).displayName);
        }
    StringArray scenes;
    if (auto* names = state["morph"]["names"].getArray())
        if (auto* stored = state["morph"]["stored"].getArray())
            for (int k = 0; k < std::min (names->size(), stored->size()); ++k)
                if ((bool) (*stored)[k])
                    scenes.add ((*names)[k].toString().isNotEmpty() ? (*names)[k].toString() : String (k + 1));

    auto section = [&g, &r] (const String& title, const StringArray& lines) {
        if (lines.isEmpty())
            return;
        r.removeFromTop (6);
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f, true));
        g.drawText (title.toUpperCase(), r.removeFromTop (18), Justification::centredLeft);
        g.setColour (theme::text);
        g.setFont (theme::font (12.5f));
        for (const auto& line : lines)
            g.drawText (line, r.removeFromTop (20), Justification::centredLeft);
    };
    section ("Slots", effects);
    if (! scenes.isEmpty())
    {
        r.removeFromTop (6);
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f, true));
        g.drawText ("MORPH SCENES (LEFT TO RIGHT)", r.removeFromTop (18), Justification::centredLeft);
        g.setColour (theme::text);
        g.setFont (theme::font (12.5f));
        g.drawFittedText (scenes.joinIntoString ("  >  "), r.removeFromTop (40), Justification::topLeft, 2, 1.0f);
    }
    if (! item.factory)
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        g.drawFittedText (item.file.getFullPathName(), r.removeFromBottom (32), Justification::bottomLeft, 2);
    }
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (16).withTrimmedTop (32);
    categories.setBounds (r.removeFromLeft (210));
    r.removeFromLeft (12);
    detailsArea = r.removeFromRight (380);
    r.removeFromRight (12);
    search.setBounds (r.removeFromTop (30));
    r.removeFromTop (8);
    auto buttons = r.removeFromBottom (34);
    closeButton.setBounds (buttons.removeFromRight (90).withTrimmedTop (6));
    buttons.removeFromRight (8);
    loadButton.setBounds (buttons.removeFromRight (90).withTrimmedTop (6));
    presets.setBounds (r);
}

} // namespace mod8::gui
