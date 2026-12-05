#pragma once
#include "Theme.h"
#include "../Presets/PresetManager.h"

/** Preset browser + dedicated import/export section. */
class PresetPage : public juce::Component, private juce::ListBoxModel, private juce::ChangeListener
{
public:
    explicit PresetPage (greco::PresetManager&);
    ~PresetPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static void askSaveDialog (greco::PresetManager&, juce::Component* anchor);

private:
    int getNumRows() override { return (int) visible.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { loadRow (row); }
    void returnKeyPressed (int row) override { loadRow (row); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refill(); }

    void refill();
    void loadRow (int row);
    int selectedIndex() const;
    void doImport();
    void doExportSelected();
    void doExportBank (bool userOnly);
    void flash (const juce::String& msg);

    greco::PresetManager& pm;
    juce::ListBox list { "presets", this };
    juce::ComboBox filter;
    juce::TextButton bImport { "Import preset / bank..." }, bExport { "Export selected..." }, bBankUser { "Export user bank..." },
                     bBankAll { "Export all as bank..." }, bSave { "Save current as..." }, bDelete { "Delete user preset" },
                     bFolder { "Open user folder" }, bRescan { "Rescan" }, bLoad { "Load" };
    std::vector<int> visible;      // indices into pm.all()
    juce::String status;
    std::unique_ptr<juce::FileChooser> chooser;
};
