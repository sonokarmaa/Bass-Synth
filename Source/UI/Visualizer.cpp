#include "Visualizer.h"
#include "../PluginProcessor.h"

using namespace greco::theme;

Visualizer::Visualizer (GrecoBassAudioProcessor& p) : proc (p)
{
    data.assign ((size_t) kFft, 0.0f);
    scopeSnap.assign ((size_t) kScope, 0.0f);
    fftBuf.assign ((size_t) kFft * 2, 0.0f);
    smooth.assign ((size_t) kFft / 2, -100.0f);
    startTimerHz (30);
}

void Visualizer::timerCallback()
{
    proc.readVisualiser (data.data(), kFft);

    if (mode == 0)
    {
        // rising zero-crossing trigger in the first half, so low notes stay locked on screen
        int start = 0;
        for (int i = 1; i < kFft - kScope; ++i)
            if (data[(size_t) i - 1] < 0.0f && data[(size_t) i] >= 0.0f) { start = i; break; }
        float peak = 0.05f;
        for (int i = 0; i < kScope; ++i) { scopeSnap[(size_t) i] = data[(size_t) (start + i)]; peak = std::max (peak, std::abs (scopeSnap[(size_t) i])); }
        const float target = 0.85f / std::max (0.25f, peak);
        scale += (target - scale) * 0.15f;
    }
    else
    {
        std::copy (data.begin(), data.end(), fftBuf.begin());
        std::fill (fftBuf.begin() + kFft, fftBuf.end(), 0.0f);
        window.multiplyWithWindowingTable (fftBuf.data(), (size_t) kFft);
        fft.performFrequencyOnlyForwardTransform (fftBuf.data());
        for (int i = 0; i < kFft / 2; ++i)
        {
            const float db = juce::Decibels::gainToDecibels (fftBuf[(size_t) i] / (kFft * 0.25f), -100.0f);
            smooth[(size_t) i] = db > smooth[(size_t) i] ? db : smooth[(size_t) i] * 0.85f + db * 0.15f;
        }
    }
    repaint();
}

void Visualizer::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0c0e), 0, 0, juce::Colour (0xff15171a), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    auto area = r.reduced (10.0f, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) i / 4.0f), area.getX(), area.getRight());

    g.setFont (font (10.0f, true));
    g.setColour (textDim);
    g.drawText (mode == 0 ? "SCOPE  (click: spectrum)" : "SPECTRUM  (click: scope)", area.toNearestInt(), juce::Justification::topLeft, false);

    juce::Path path;
    if (mode == 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());
        for (int i = 0; i < kScope; ++i)
        {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (kScope - 1);
            const float y = area.getCentreY() - scopeSnap[(size_t) i] * scale * area.getHeight() * 0.5f;
            i == 0 ? path.startNewSubPath (x, y) : path.lineTo (x, y);
        }
        g.setColour (scope.withAlpha (0.18f));
        g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved));
        g.setColour (scope);
        g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
    }
    else
    {
        const float sr = (float) proc.getCurrentSampleRate();
        const float lo = std::log (20.0f), hi = std::log (20000.0f);
        const int W = (int) area.getWidth();
        path.startNewSubPath (area.getX(), area.getBottom());
        for (int px = 0; px <= W; ++px)
        {
            const float f = std::exp (lo + (hi - lo) * (float) px / (float) W);
            const float bin = f / sr * (float) kFft;
            const int b0 = std::clamp ((int) bin, 0, kFft / 2 - 2);
            const float frac = bin - (float) b0;
            const float db = smooth[(size_t) b0] * (1.0f - frac) + smooth[(size_t) b0 + 1] * frac;
            const float y = area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f) * area.getHeight();
            path.lineTo (area.getX() + (float) px, y);
        }
        juce::Path fill (path);
        fill.lineTo (area.getRight(), area.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.45f), 0, area.getY(), accent.withAlpha (0.02f), 0, area.getBottom(), false));
        g.fillPath (fill);
        g.setColour (accent);
        g.strokePath (path, juce::PathStrokeType (1.4f));

        g.setColour (textDim);
        g.setFont (font (9.5f));
        for (float f : { 50.0f, 100.0f, 500.0f, 1000.0f, 5000.0f, 10000.0f })
        {
            const float x = area.getX() + area.getWidth() * (std::log (f) - lo) / (hi - lo);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.setColour (textDim);
            g.drawText (f >= 1000.0f ? juce::String (f / 1000.0f, 0) + "k" : juce::String ((int) f), (int) x + 2, (int) area.getBottom() - 12, 30, 12, juce::Justification::left, false);
        }
    }
}
