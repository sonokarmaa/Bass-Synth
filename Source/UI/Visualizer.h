#pragma once
#include "Theme.h"
#include <juce_dsp/juce_dsp.h>

class GrecoBassAudioProcessor;

/** Oscilloscope (triggered waveform) + log-frequency spectrum. Click to switch mode. */
class Visualizer : public juce::Component, private juce::Timer
{
public:
    explicit Visualizer (GrecoBassAudioProcessor&);
    ~Visualizer() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { mode = 1 - mode; repaint(); }
private:
    void timerCallback() override;

    static constexpr int kScope = 2048, kFftOrder = 12, kFft = 1 << kFftOrder;
    GrecoBassAudioProcessor& proc;
    int mode = 0;
    std::vector<float> data, scopeSnap;
    std::vector<float> fftBuf, smooth;
    float scale = 1.0f;
    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFft, juce::dsp::WindowingFunction<float>::hann };
};
