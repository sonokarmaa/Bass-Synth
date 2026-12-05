#pragma once
#include "Theme.h"
#include "../Parameters.h"

namespace greco::ui
{
constexpr int kCellW = 66, kCellH = 96, kSecPad = 8, kSecHeader = 22;

class KnobControl : public juce::Component
{
public:
    KnobControl (greco::APVTS&, const juce::String& id, const juce::String& label);
    void resized() override;
    juce::Slider slider;
private:
    juce::Label name;
    std::unique_ptr<greco::APVTS::SliderAttachment> att;
};

class ComboControl : public juce::Component
{
public:
    ComboControl (greco::APVTS&, const juce::String& id, const juce::String& label);
    void resized() override;
    juce::ComboBox box;
private:
    juce::Label name;
    std::unique_ptr<greco::APVTS::ComboBoxAttachment> att;
};

class ToggleControl : public juce::Component
{
public:
    ToggleControl (greco::APVTS&, const juce::String& id, const juce::String& label);
    void resized() override { button.setBounds (getLocalBounds()); }
    juce::ToggleButton button;
private:
    std::unique_ptr<greco::APVTS::ButtonAttachment> att;
};

/** A titled panel holding one row of controls (owns them). */
class Section : public juce::Component
{
public:
    Section (greco::APVTS& a, juce::String t) : apvts (a), title (std::move (t)) {}

    void knob (const juce::String& id, const juce::String& label);
    void combo (const juce::String& id, const juce::String& label, int span = 1);
    void toggle (const juce::String& id, const juce::String& label);

    int cells() const noexcept { int n = 0; for (auto sp : spans) n += sp; return n; }
    int preferredWidth() const noexcept { return cells() * kCellW + 2 * kSecPad; }
    int preferredHeight() const noexcept { return kCellH + kSecHeader + kSecPad + 4; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    greco::APVTS& apvts;
    juce::String title;
    std::vector<std::unique_ptr<juce::Component>> items;
    std::vector<int> spans;
};

/** Page = wrapping flow of sections. */
class Page : public juce::Component
{
public:
    explicit Page (greco::APVTS& a) : apvts (a) {}
    Section& add (const juce::String& title);
    void resized() override;
protected:
    greco::APVTS& apvts;
    std::vector<std::unique_ptr<Section>> sections;
};
}
