#include "GrecoLookAndFeel.h"

using namespace greco::theme;

GrecoLookAndFeel::GrecoLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, accent);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, accentDim);
    setColour (juce::ComboBox::backgroundColourId, knobDark);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, border);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accentDim);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, panelHi);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::ListBox::backgroundColourId, bgLight);
    setColour (juce::ListBox::outlineColourId, border);
    setColour (juce::TextEditor::backgroundColourId, knobDark);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, border);
    setColour (juce::ScrollBar::thumbColourId, knobMid);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
}

juce::Label* GrecoLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (11.0f, true));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::textColourId, accent);
    l->setColour (juce::Label::backgroundWhenEditingColourId, knobDark);
    l->setColour (juce::Label::textWhenEditingColourId, text);
    l->setColour (juce::Label::outlineWhenEditingColourId, accent);
    return l;
}

void GrecoLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float d = std::min (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float R = d * 0.5f, arcR = R - 2.5f, bodyR = R - 7.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (knobDark.brighter (0.15f));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zero = bipolar ? (float) s.valueToProportionOfLength (0.0) : 0.0f;
    const float a0 = startAngle + zero * (endAngle - startAngle);
    juce::Path val;
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, std::min (a0, angle), std::max (a0, angle), true);
    if (std::abs (angle - a0) > 0.01f)
    {
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (val, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // body: brushed-metal style radial gradient + rim
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - bodyR + 1.0f, c.y - bodyR + 2.5f, bodyR * 2.0f, bodyR * 2.0f);
    g.setGradientFill (juce::ColourGradient (knobLight, c.x - bodyR * 0.5f, c.y - bodyR * 0.6f, knobDark, c.x + bodyR * 0.8f, c.y + bodyR * 0.9f, true));
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.2f);
    const float capR = bodyR * 0.72f;
    g.setGradientFill (juce::ColourGradient (knobMid.brighter (0.1f), c.x, c.y - capR, knobDark.darker (0.2f), c.x, c.y + capR, false));
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

    // pointer
    juce::Path p;
    const float len = bodyR * 0.62f;
    p.addRoundedRectangle (-1.6f, -bodyR + 3.0f, 3.2f, len, 1.5f);
    g.setColour (s.isEnabled() ? accent : textDim);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void GrecoLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (knobDark.brighter (0.08f), 0, 0, knobDark.darker (0.3f), 0, (float) h, false));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (true) ? accent : border);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 10.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 3.0f, ay - 2.0f, ax + 3.0f, ay - 2.0f, ax, ay + 2.5f);
    g.setColour (accent);
    g.fillPath (arrow);
}

void GrecoLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const float led = 12.0f;
    juce::Rectangle<float> l (r.getCentreX() - led * 0.5f, r.getCentreY() - led * 0.5f - 6.0f, led, led);
    if (on)
    {
        g.setColour (accent.withAlpha (0.3f));
        g.fillEllipse (l.expanded (4.0f));
    }
    g.setGradientFill (juce::ColourGradient (on ? accent.brighter (0.4f) : knobDark, l.getX(), l.getY(),
                                             on ? accent.darker (0.3f) : knobDark.darker (0.4f), l.getRight(), l.getBottom(), false));
    g.fillEllipse (l);
    g.setColour (highlighted ? accent : border);
    g.drawEllipse (l, 1.2f);
    g.setColour (on ? text : textDim);
    g.setFont (font (10.5f, true));
    g.drawText (b.getButtonText(), r.withTop (l.getBottom() + 3.0f), juce::Justification::centredTop, false);
}

void GrecoLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto base = on ? accent : panelHi;
    if (down) base = base.darker (0.25f); else if (highlighted) base = base.brighter (0.12f);
    g.setGradientFill (juce::ColourGradient (base.brighter (0.1f), 0, r.getY(), base.darker (0.25f), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? accent.brighter (0.3f) : border);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void GrecoLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (3, 1, box.getWidth() - 17, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.6f);
    label.setJustificationType (juce::Justification::centredLeft);
}
