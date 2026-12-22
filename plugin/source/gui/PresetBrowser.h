#pragma once

#include "Pages.h"

#include "../FactoryLibrary.h"

namespace mod8::gui
{

// The preset browser (round 20): categories on the left (All, Favourites,
// the factory categories, the user's folders), a search box and the list in
// the middle, details of the selected preset on the right. Click the star
// to mark a favourite, double-click or Load to load (the browser stays open
// for auditioning).
class PresetBrowser final : public juce::Component
{
public:
    explicit PresetBrowser (EditorContext& c);
    ~PresetBrowser() override;

    void open(); // refresh the lists and select the current preset
    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void resized() override;

    // For tests.
    void setCategory (const juce::String& name);
    void setSearch (const juce::String& text);
    int numVisible() const noexcept { return (int) visible.size(); }
    const plugin::PresetItem& visibleItem (int row) const { return all[(size_t) visible[(size_t) row]]; }
    void loadRow (int row);
    void toggleFavourite (int row);
    void selectRow (int row);

    static constexpr const char* kAll = "All presets";
    static constexpr const char* kFavourites = "Favourites";

private:
    struct CategoryModel;
    struct PresetModel;
    void refilter();
    void showDetails();

    EditorContext& ctx;
    std::vector<plugin::PresetItem> all;
    std::vector<int> visible;
    juce::StringArray categoryRows;
    juce::String category { kAll };
    int selected = -1;
    juce::var selectedData;

    std::unique_ptr<CategoryModel> categoryModel;
    std::unique_ptr<PresetModel> presetModel;
    juce::ListBox categories, presets;
    juce::TextEditor search;
    juce::TextButton loadButton { "Load" }, closeButton { "Close" };
    juce::Rectangle<int> detailsArea;
};

} // namespace mod8::gui
