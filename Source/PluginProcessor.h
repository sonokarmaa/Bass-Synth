#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "DSP/SynthEngine.h"
#include "DSP/FxChain.h"
#include "Presets/PresetManager.h"

class GrecoBassAudioProcessor : public juce::AudioProcessor
{
public:
    GrecoBassAudioProcessor();
    ~GrecoBassAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "GrecoBass"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- shared with the editor ---------------------------------------------
    greco::APVTS apvts;
    greco::PresetManager presets;

    static constexpr int kVisSize = 16384;
    void readVisualiser (float* dest, int num) const;     // copies the most recent `num` samples
    std::atomic<float> meterL { 0.0f }, meterR { 0.0f };
    float getDisplayNote() const noexcept { return synth.getDisplayNote(); }
    double getCurrentSampleRate() const noexcept { return sampleRateHz; }

private:
    greco::SynthEngine synth;
    greco::FxChain fx;
    double sampleRateHz = 44100.0;
    int reportedLatency = -1;

    std::array<float, kVisSize> visBuf {};
    std::atomic<int> visWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrecoBassAudioProcessor)
};
