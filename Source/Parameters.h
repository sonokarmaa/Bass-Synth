#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

namespace greco
{
using APVTS = juce::AudioProcessorValueTreeState;

/** Builds every automatable parameter of GrecoBass. Single source of truth. */
APVTS::ParameterLayout createParameterLayout();

/** Lightweight lock-free read handle for a parameter's real (denormalised) value. */
struct Ref
{
    const std::atomic<float>* p = nullptr;
    float operator()() const noexcept { return p->load (std::memory_order_relaxed); }
    int   i() const noexcept          { return (int) std::lround ((*this)()); }
    bool  b() const noexcept          { return (*this)() > 0.5f; }
};

/** Looks a parameter up by ID. Asserts (and returns a harmless dummy) on typos. */
Ref makeRef (APVTS& apvts, const juce::String& id);

/** Note name for display, e.g. "C1", "A#2" (MIDI 60 = C3 convention). */
juce::String noteName (int midiNote);

extern const char* const kScaleNames[];
extern const int kNumScales;
const int* scaleIntervals (int scaleIndex, int& count);
}
