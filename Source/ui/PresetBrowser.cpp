// UDIVLAIZER — preset browser implementation.
#include "PresetBrowser.h"

namespace udv
{
PresetBrowser::PresetBrowser (PresetManager& pm) : presets (pm)
{
    catList.setModel (&catModel);
    presetList.setModel (&presetModel);
    for (auto* l : { &catList, &presetList })
    {
        l->setRowHeight (24);
        l->setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (*l);
    }
    for (auto* b : { &saveAsBtn, &renameBtn, &deleteBtn, &folderBtn, &closeBtn }) addAndMakeVisible (*b);

    saveAsBtn.setTooltip ("Save the current settings as a new user preset");
    renameBtn.setTooltip ("Rename the selected user preset (factory presets are read-only)");
    deleteBtn.setTooltip ("Delete the selected user preset (factory presets are read-only)");
    folderBtn.setTooltip (PresetManager::getUserPresetDirectory().getFullPathName());

    saveAsBtn.onClick = [this] { showSaveAsDialog (presets, getParentComponent()); };
    renameBtn.onClick = [this] { showRenameDialog (presets, getParentComponent()); };
    deleteBtn.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Delete preset",
            "Delete \"" + presets.getCurrentName() + "\"?", "Delete", "Cancel", this,
            juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) presets.deleteCurrent(); }));
    };
    folderBtn.onClick = [] { auto d = PresetManager::getUserPresetDirectory(); d.createDirectory(); d.startAsProcess(); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };

    presets.addChangeListener (this);
    rebuild();
}

PresetBrowser::~PresetBrowser() { presets.removeChangeListener (this); }

void PresetBrowser::rebuild()
{
    categories.clear();
    categories.add ("All");
    for (const auto& p : presets.getPresets())
        categories.addIfNotAlreadyThere (p.category);
    categoryIndex = juce::jlimit (0, categories.size() - 1, categoryIndex);
    catList.updateContent();
    catList.selectRow (categoryIndex, false, true);
    filter();
    const bool user = ! presets.isCurrentFactory();
    renameBtn.setEnabled (user);
    deleteBtn.setEnabled (user);
}

void PresetBrowser::filter()
{
    filtered.clear();
    const auto cat = categories[categoryIndex];
    const auto& all = presets.getPresets();
    for (int i = 0; i < (int) all.size(); ++i)
        if (categoryIndex == 0 || all[(size_t) i].category == cat)
            filtered.push_back (i);
    presetList.updateContent();
    presetList.repaint();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    theme::drawGlass (g, getLocalBounds().toFloat().reduced (6.0f), 14.0f);
    auto r = getLocalBounds().reduced (18);
    g.setFont (theme::caps (11.0f, 0.2f));
    g.setColour (theme::amber);
    g.drawText ("PRESETS", r.removeFromTop (20), juce::Justification::left, false);
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f));
    g.drawText ("User presets: " + PresetManager::getUserPresetDirectory().getFullPathName(),
                getLocalBounds().reduced (18).removeFromBottom (14), juce::Justification::left, true);
    g.setColour (theme::line);
    g.drawVerticalLine (catList.getRight() + 8, (float) catList.getY(), (float) catList.getBottom());
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (18);
    r.removeFromTop (28);
    r.removeFromBottom (20);
    auto buttons = r.removeFromBottom (28);
    r.removeFromBottom (10);
    catList.setBounds (r.removeFromLeft (150));
    r.removeFromLeft (16);
    presetList.setBounds (r);
    closeBtn.setBounds (buttons.removeFromRight (80));
    buttons.removeFromRight (8);
    for (auto* b : { &saveAsBtn, &renameBtn, &deleteBtn, &folderBtn })
    {
        b->setBounds (buttons.removeFromLeft (b == &folderBtn ? 100 : 80));
        buttons.removeFromLeft (8);
    }
}

void PresetBrowser::CategoryModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (selected) { g.setColour (theme::amber.withAlpha (0.14f)); g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 8.0f); }
    g.setColour (selected ? theme::amber : theme::text);
    g.setFont (theme::font (13.0f));
    g.drawText (owner.categories[row], 10, 0, w - 12, h, juce::Justification::centredLeft, true);
}

void PresetBrowser::CategoryModel::selectedRowsChanged (int row)
{
    if (row < 0) return;
    owner.categoryIndex = row;
    owner.filter();
}

void PresetBrowser::PresetModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= (int) owner.filtered.size()) return;
    const int idx = owner.filtered[(size_t) row];
    const auto& p = owner.presets.getPresets()[(size_t) idx];
    const bool current = idx == owner.presets.getCurrentIndex();
    if (current) { g.setColour (theme::amber.withAlpha (0.14f)); g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 8.0f); }
    g.setColour (current ? theme::amber : theme::text);
    g.setFont (theme::font (13.0f));
    g.drawText (p.name, 10, 0, w - 140, h, juce::Justification::centredLeft, true);
    g.setColour (p.factory ? theme::textFaint : theme::rose);
    g.setFont (theme::font (11.0f));
    g.drawText (p.factory ? p.category : p.category + "  (user)", w - 140, 0, 130, h, juce::Justification::centredRight, true);
}

void PresetBrowser::PresetModel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < (int) owner.filtered.size())
        owner.presets.loadPreset (owner.filtered[(size_t) row]);
}

//==============================================================================
void PresetBrowser::showSaveAsDialog (PresetManager& pm, juce::Component* parent)
{
    auto* w = new juce::AlertWindow ("Save preset", "Name and category for the new user preset:", juce::MessageBoxIconType::NoIcon, parent);
    w->addTextEditor ("name", pm.isCurrentFactory() ? pm.getCurrentName() + " (user)" : pm.getCurrentName(), "Name");
    auto cats = presetCategories();
    cats.removeString ("Init");
    cats.add ("User");
    w->addComboBox ("category", cats, "Category");
    if (auto* cb = w->getComboBoxComponent ("category"))
    {
        int sel = cats.indexOf (pm.getCurrentIndex() >= 0 ? pm.getPresets()[(size_t) pm.getCurrentIndex()].category : "User");
        cb->setSelectedItemIndex (sel >= 0 ? sel : cats.size() - 1);
    }
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, &pm] (int r)
    {
        if (r == 1)
        {
            const auto name = w->getTextEditorContents ("name");
            const auto cat = w->getComboBoxComponent ("category")->getText();
            if (! pm.saveAs (name, cat))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset", "Could not save the preset.");
        }
    }), true);
}

void PresetBrowser::showRenameDialog (PresetManager& pm, juce::Component* parent)
{
    if (pm.isCurrentFactory())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Rename preset",
                                                "Factory presets are read-only. Use Save As to create your own copy.");
        return;
    }
    auto* w = new juce::AlertWindow ("Rename preset", "New name:", juce::MessageBoxIconType::NoIcon, parent);
    w->addTextEditor ("name", pm.getCurrentName(), "Name");
    w->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, &pm] (int r)
    {
        if (r == 1 && ! pm.renameCurrent (w->getTextEditorContents ("name")))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Rename preset", "Could not rename (name taken or invalid).");
    }), true);
}

} // namespace udv
