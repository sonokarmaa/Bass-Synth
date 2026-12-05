#pragma once
#include "PluginProcessor.h"
#include "UI/GrecoLookAndFeel.h"
#include "UI/Controls.h"
#include "UI/Visualizer.h"
#include "UI/PresetPage.h"

class GrecoBassEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit GrecoBassEditor (GrecoBassAudioProcessor&);
    ~GrecoBassEditor() override;
    void resized() override;
    void showPage (int index);

private:
    static constexpr int kW = 1120, kH = 690;
    struct Content : juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    };

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void paintContent (juce::Graphics&);
    void showPresetMenu();
    void buildSound(); void buildMod(); void buildFx(); void buildMaster();

    GrecoBassAudioProcessor& proc;
    GrecoLookAndFeel laf;
    Content content;
    Visualizer vis;
    greco::ui::Page sound, mod, fx, master;
    PresetPage presetPage;
    juce::TextButton tabs[5];
    juce::TextButton bPrev { "<" }, bNext { ">" }, bPreset, bSave { "SAVE" }, bRandom { "RANDOM" }, bInit { "INIT" };
    juce::Component* pages[5] {};
    float meterDisp[2] {};
    juce::String noteText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrecoBassEditor)
};
