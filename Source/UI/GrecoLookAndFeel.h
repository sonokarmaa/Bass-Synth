#pragma once
#include "Theme.h"

class GrecoLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GrecoLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return greco::theme::font (11.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return greco::theme::font (12.0f, true); }
    juce::Font getLabelFont (juce::Label&) override { return greco::theme::font (11.0f); }
    juce::Font getPopupMenuFont() override { return greco::theme::font (13.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};
