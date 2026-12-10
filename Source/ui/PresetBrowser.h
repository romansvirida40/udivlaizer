// UDIVLAIZER — preset browser overlay (categories, list, save as / rename / delete).
#pragma once

#include "../presets/PresetManager.h"
#include "Theme.h"

namespace udv
{
class PresetBrowser : public juce::Component, private juce::ChangeListener
{
public:
    explicit PresetBrowser (PresetManager& pm);
    ~PresetBrowser() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { if (isVisible()) rebuild(); }

    std::function<void()> onClose;

    static void showSaveAsDialog (PresetManager& pm, juce::Component* parent);
    static void showRenameDialog (PresetManager& pm, juce::Component* parent);

private:
    struct CategoryModel : juce::ListBoxModel
    {
        PresetBrowser& owner;
        explicit CategoryModel (PresetBrowser& o) : owner (o) {}
        int getNumRows() override { return owner.categories.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged (int row) override;
    };
    struct PresetModel : juce::ListBoxModel
    {
        PresetBrowser& owner;
        explicit PresetModel (PresetBrowser& o) : owner (o) {}
        int getNumRows() override { return (int) owner.filtered.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }
    void rebuild();
    void filter();

    PresetManager& presets;
    juce::StringArray categories;
    std::vector<int> filtered;
    int categoryIndex = 0;

    CategoryModel catModel { *this };
    PresetModel presetModel { *this };
    juce::ListBox catList, presetList;
    juce::TextButton saveAsBtn { "Save As" }, renameBtn { "Rename" }, deleteBtn { "Delete" },
                     folderBtn { "Open Folder" }, closeBtn { "Close" };
};
} // namespace udv
