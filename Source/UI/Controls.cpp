#include "Controls.h"

namespace greco::ui
{
using namespace greco::theme;

static void styleLabel (juce::Label& l, const juce::String& t)
{
    l.setText (t, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (font (10.5f, true));
    l.setColour (juce::Label::textColourId, textDim);
    l.setMinimumHorizontalScale (0.7f);
    l.setInterceptsMouseClicks (false, false);
}

KnobControl::KnobControl (greco::APVTS& apvts, const juce::String& id, const juce::String& label)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, kCellW, 15);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);
    styleLabel (name, label.toUpperCase());
    addAndMakeVisible (name);
    att = std::make_unique<greco::APVTS::SliderAttachment> (apvts, id, slider);
    if (auto* p = apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void KnobControl::resized()
{
    auto r = getLocalBounds();
    name.setBounds (r.removeFromTop (14));
    slider.setBounds (r);
}

ComboControl::ComboControl (greco::APVTS& apvts, const juce::String& id, const juce::String& label)
{
    styleLabel (name, label.toUpperCase());
    addAndMakeVisible (name);
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
        box.addItemList (p->choices, 1);
    addAndMakeVisible (box);
    att = std::make_unique<greco::APVTS::ComboBoxAttachment> (apvts, id, box);
}

void ComboControl::resized()
{
    auto r = getLocalBounds();
    name.setBounds (r.removeFromTop (14));
    box.setBounds (r.withSizeKeepingCentre (getWidth() - 6, 24).translated (0, -8));
}

ToggleControl::ToggleControl (greco::APVTS& apvts, const juce::String& id, const juce::String& label)
{
    button.setButtonText (label.toUpperCase());
    button.setClickingTogglesState (true);
    addAndMakeVisible (button);
    att = std::make_unique<greco::APVTS::ButtonAttachment> (apvts, id, button);
}

void Section::knob (const juce::String& id, const juce::String& label)   { items.push_back (std::make_unique<KnobControl> (apvts, id, label)); spans.push_back (1); addAndMakeVisible (*items.back()); }
void Section::combo (const juce::String& id, const juce::String& label, int span) { items.push_back (std::make_unique<ComboControl> (apvts, id, label)); spans.push_back (span); addAndMakeVisible (*items.back()); }
void Section::toggle (const juce::String& id, const juce::String& label) { items.push_back (std::make_unique<ToggleControl> (apvts, id, label)); spans.push_back (1); addAndMakeVisible (*items.back()); }

void Section::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (panelHi.withAlpha (0.55f), 0, 0, panel, 0, (float) getHeight(), false));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawLine (8.0f, 1.5f, (float) getWidth() - 8.0f, 1.5f);

    g.setColour (accent);
    g.fillRect (juce::Rectangle<float> (10.0f, 8.0f, 3.0f, 9.0f));
    g.setColour (text);
    g.setFont (font (11.5f, true));
    g.drawText (title.toUpperCase(), 18, 5, getWidth() - 24, 15, juce::Justification::centredLeft, false);
}

void Section::resized()
{
    auto r = getLocalBounds().reduced (kSecPad, 0).withTrimmedTop (kSecHeader + 2);
    for (size_t i = 0; i < items.size(); ++i) items[i]->setBounds (r.removeFromLeft (kCellW * spans[i]).withHeight (kCellH));
}

Section& Page::add (const juce::String& title)
{
    sections.push_back (std::make_unique<Section> (apvts, title));
    addAndMakeVisible (*sections.back());
    return *sections.back();
}

void Page::resized()
{
    juce::FlexBox fb;
    fb.flexWrap = juce::FlexBox::Wrap::wrap;
    fb.justifyContent = juce::FlexBox::JustifyContent::flexStart;
    fb.alignContent = juce::FlexBox::AlignContent::flexStart;
    for (auto& s : sections)
        fb.items.add (juce::FlexItem (*s).withWidth ((float) s->preferredWidth()).withHeight ((float) s->preferredHeight())
                          .withMargin (juce::FlexItem::Margin (4.0f)));
    fb.performLayout (getLocalBounds().toFloat());
}
}
