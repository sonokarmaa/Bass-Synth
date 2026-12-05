#include "PresetPage.h"

using namespace greco::theme;

PresetPage::PresetPage (greco::PresetManager& p) : pm (p)
{
    list.setRowHeight (24);
    addAndMakeVisible (list);
    addAndMakeVisible (filter);
    for (auto* b : { &bImport, &bExport, &bBankUser, &bBankAll, &bSave, &bDelete, &bFolder, &bRescan, &bLoad }) addAndMakeVisible (*b);

    filter.onChange = [this] { refill(); };
    bLoad.onClick = [this] { loadRow (list.getSelectedRow()); };
    bImport.onClick = [this] { doImport(); };
    bExport.onClick = [this] { doExportSelected(); };
    bBankUser.onClick = [this] { doExportBank (true); };
    bBankAll.onClick = [this] { doExportBank (false); };
    bSave.onClick = [this] { askSaveDialog (pm, this); };
    bRescan.onClick = [this] { pm.rescan(); flash ("Library rescanned"); };
    bFolder.onClick = [this] { auto f = pm.getUserFolder(); f.createDirectory(); f.revealToUser(); };
    bDelete.onClick = [this]
    {
        const int idx = selectedIndex();
        if (idx < 0) return;
        if (pm.all()[(size_t) idx].factory) { flash ("Factory presets cannot be deleted"); return; }
        pm.deleteUser (idx);
        flash ("Preset deleted");
    };
    pm.addChangeListener (this);
    refill();
}

PresetPage::~PresetPage() { pm.removeChangeListener (this); }

void PresetPage::refill()
{
    const auto prevSel = filter.getText();
    auto cats = pm.getCategories();
    filter.clear (juce::dontSendNotification);
    filter.addItem ("All categories", 1);
    int id = 2, sel = 1;
    for (auto& c : cats) { filter.addItem (c, id); if (c == prevSel) sel = id; ++id; }
    filter.setSelectedId (sel, juce::dontSendNotification);

    visible.clear();
    const auto cat = sel == 1 ? juce::String() : filter.getText();
    for (size_t i = 0; i < pm.all().size(); ++i)
        if (cat.isEmpty() || pm.all()[i].category == cat) visible.push_back ((int) i);
    list.updateContent();
    list.repaint();
    const int cur = pm.getCurrentIndex();
    for (size_t r = 0; r < visible.size(); ++r) if (visible[r] == cur) list.selectRow ((int) r, true, false);
    repaint();
}

int PresetPage::selectedIndex() const
{
    const int row = list.getSelectedRow();
    return (row >= 0 && row < (int) visible.size()) ? visible[(size_t) row] : -1;
}

void PresetPage::loadRow (int row)
{
    if (row >= 0 && row < (int) visible.size()) pm.load (visible[(size_t) row]);
}

void PresetPage::flash (const juce::String& msg)
{
    status = msg;
    repaint();
    juce::Timer::callAfterDelay (4000, [safe = juce::Component::SafePointer<PresetPage> (this), msg]
    { if (safe != nullptr && safe->status == msg) { safe->status.clear(); safe->repaint(); } });
}

void PresetPage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row >= (int) visible.size()) return;
    const auto& p = pm.all()[(size_t) visible[(size_t) row]];
    const bool current = visible[(size_t) row] == pm.getCurrentIndex();
    if (selected) { g.setColour (accentDim); g.fillRect (0, 0, w, h); }
    else if (row % 2) { g.setColour (juce::Colours::white.withAlpha (0.02f)); g.fillRect (0, 0, w, h); }
    g.setColour (current ? accent : text);
    g.setFont (font (13.0f, current));
    g.drawText (p.name, 10, 0, w / 2, h, juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (font (11.0f));
    g.drawText (p.category, w / 2, 0, w / 4, h, juce::Justification::centredLeft);
    g.drawText (p.factory ? "Factory" : "User", w * 3 / 4, 0, w / 4 - 10, h, juce::Justification::centredRight);
}

void PresetPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    g.setColour (panel); g.fillRoundedRectangle (r, 7.0f);
    g.setColour (border); g.drawRoundedRectangle (r, 7.0f, 1.0f);
    g.setColour (accent); g.fillRect (juce::Rectangle<float> (14.0f, 14.0f, 3.0f, 9.0f));
    g.setColour (text); g.setFont (font (11.5f, true));
    g.drawText ("PRESET LIBRARY", 22, 11, 300, 15, juce::Justification::centredLeft);

    auto side = juce::Rectangle<int> (getWidth() - 280, 12, 262, 16);
    g.setColour (textDim); g.setFont (font (10.0f, true));
    g.drawText ("IMPORT / EXPORT", side, juce::Justification::centredLeft);

    g.setColour (accent); g.setFont (font (11.5f));
    g.drawText (status, 22, getHeight() - 30, getWidth() - 320, 20, juce::Justification::centredLeft);
    g.setColour (textDim); g.setFont (font (10.0f));
    g.drawText ("User folder: " + pm.getUserFolder().getFullPathName(), 22, getHeight() - 16, getWidth() - 320, 14, juce::Justification::centredLeft);
}

void PresetPage::resized()
{
    auto r = getLocalBounds().reduced (14);
    r.removeFromTop (16);
    auto right = r.removeFromRight (250);
    r.removeFromRight (10);
    filter.setBounds (r.removeFromTop (26).removeFromLeft (220));
    r.removeFromTop (6);
    list.setBounds (r.withTrimmedBottom (34));

    right.removeFromTop (22);
    for (auto* b : { &bLoad, &bSave, &bImport, &bExport, &bBankUser, &bBankAll, &bDelete, &bFolder, &bRescan })
    {
        b->setBounds (right.removeFromTop (32));
        right.removeFromTop (6);
    }
}

void PresetPage::askSaveDialog (greco::PresetManager& pm, juce::Component*)
{
    auto* aw = new juce::AlertWindow ("Save preset", "Name and category for the new user preset", juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor ("name", pm.getCurrentName() == "Init" ? "" : pm.getCurrentName(), "Name");
    aw->addTextEditor ("category", pm.getCurrentCategory() == "Init" ? "User" : pm.getCurrentCategory(), "Category (e.g. Reese, 808, Distorted)");
    aw->addTextEditor ("author", "", "Author (optional)");
    aw->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([&pm, aw] (int result)
    {
        if (result == 1 && aw->getTextEditorContents ("name").trim().isNotEmpty())
            pm.saveUser (aw->getTextEditorContents ("name"), aw->getTextEditorContents ("category"), aw->getTextEditorContents ("author"));
    }), true);
}

void PresetPage::doImport()
{
    chooser = std::make_unique<juce::FileChooser> ("Import presets or banks", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   "*.grecopreset;*.grecobank");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectMultipleItems | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        auto files = fc.getResults();
        if (files.isEmpty()) return;
        const int n = pm.importFiles (files);
        flash (n > 0 ? "Imported " + juce::String (n) + " preset(s) into the User library" : "No valid GrecoBass presets found");
    });
}

void PresetPage::doExportSelected()
{
    const int idx = selectedIndex();
    if (idx < 0) { flash ("Select a preset first"); return; }
    const auto name = pm.all()[(size_t) idx].name;
    chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                       .getChildFile (juce::File::createLegalFileName (name) + ".grecopreset"), "*.grecopreset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, idx] (const juce::FileChooser& fc)
    {
        if (fc.getResult() == juce::File()) return;
        flash (pm.exportPreset (idx, fc.getResult()) ? "Preset exported" : "Export failed");
    });
}

void PresetPage::doExportBank (bool userOnly)
{
    chooser = std::make_unique<juce::FileChooser> ("Export bank", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                       .getChildFile (userOnly ? "GrecoBass User Bank.grecobank" : "GrecoBass Full Bank.grecobank"), "*.grecobank");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, userOnly] (const juce::FileChooser& fc)
    {
        if (fc.getResult() == juce::File()) return;
        flash (pm.exportBank (fc.getResult(), userOnly) ? "Bank exported" : "Export failed (no user presets?)");
    });
}
