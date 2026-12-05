#include "PluginProcessor.h"
#include "PluginEditor.h"

GrecoBassAudioProcessor::GrecoBassAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GRECOBASS", greco::createParameterLayout()),
      presets (apvts),
      synth (apvts),
      fx (apvts)
{
}

bool GrecoBassAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GrecoBassAudioProcessor::prepareToPlay (double sr, int block)
{
    sampleRateHz = sr;
    synth.prepare (sr, block);
    fx.prepare (sr, block);
    reportedLatency = fx.getLatencySamples();
    setLatencySamples (reportedLatency);
}

void GrecoBassAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    buffer.clear();

    synth.render (buffer, midi);
    fx.process (buffer);

    if (const int lat = fx.getLatencySamples(); lat != reportedLatency)
    {
        reportedLatency = lat;
        setLatencySamples (lat);
    }

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (buffer.getNumChannels() > 1 ? 1 : 0);
    float pl = 0.0f, pr = 0.0f;
    int w = visWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];
        if (! std::isfinite (l)) l = 0.0f;                 // never let a NaN/Inf escape to the host
        if (! std::isfinite (r)) r = 0.0f;
        l = juce::jlimit (-4.0f, 4.0f, l);
        r = juce::jlimit (-4.0f, 4.0f, r);
        L[i] = l; R[i] = r;
        pl = std::max (pl, std::abs (l)); pr = std::max (pr, std::abs (r));
        visBuf[(size_t) (w & (kVisSize - 1))] = 0.5f * (l + r);
        ++w;
    }
    visWrite.store (w, std::memory_order_release);
    meterL.store (std::max (pl, meterL.load()));
    meterR.store (std::max (pr, meterR.load()));
}

void GrecoBassAudioProcessor::readVisualiser (float* dest, int num) const
{
    const int w = visWrite.load (std::memory_order_acquire);
    for (int i = 0; i < num; ++i)
        dest[i] = visBuf[(size_t) ((w - num + i) & (kVisSize - 1))];
}

juce::AudioProcessorEditor* GrecoBassAudioProcessor::createEditor() { return new GrecoBassEditor (*this); }

void GrecoBassAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("presetName", presets.getCurrentName());
    xml->setAttribute ("presetCategory", presets.getCurrentCategory());
    copyXmlToBinary (*xml, dest);
}

void GrecoBassAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            presets.setCurrent (xml->getStringAttribute ("presetName", "Init"), xml->getStringAttribute ("presetCategory", "Init"));
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GrecoBassAudioProcessor(); }
