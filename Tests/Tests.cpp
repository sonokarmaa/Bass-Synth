// Headless smoke tests: every stock preset renders finite, non-silent audio; parameters are all
// reachable; random-parameter fuzzing never produces NaN/Inf. Run: GrecoBassTests
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <chrono>
#include <iostream>

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "FAIL: " << msg << std::endl; } } while (0)

struct Stats { double rms = 0, peak = 0; bool finite = true; };

static Stats run (GrecoBassAudioProcessor& p, juce::MidiBuffer first, int blocks, int bs = 512)
{
    Stats s; double sum = 0; long n = 0;
    juce::AudioBuffer<float> buf (2, bs);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer m;
        if (b == 0) m = first;
        p.processBlock (buf, m);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bs; ++i)
            {
                const float v = buf.getSample (c, i);
                if (! std::isfinite (v)) s.finite = false;
                s.peak = std::max (s.peak, (double) std::abs (v)); sum += (double) v * v; ++n;
            }
    }
    s.rms = std::sqrt (sum / (double) n);
    return s;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    GrecoBassAudioProcessor p;
    p.setPlayConfigDetails (0, 2, 44100.0, 512);
    p.prepareToPlay (44100.0, 512);

    if (argc > 2 && juce::String (argv[1]) == "--screenshot")
    {
        // usage: GrecoBassTests --screenshot out.png [presetIndex] [page]
        if (argc > 3) p.presets.load (juce::String (argv[3]).getIntValue());
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1120, 690);
        juce::MidiBuffer on; on.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 110), 0);
        run (p, on, 30);
        if (argc > 4)
            if (auto* e = dynamic_cast<GrecoBassEditor*> (ed.get())) e->showPage (juce::String (argv[4]).getIntValue());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File (argv[2]).deleteFile();
        juce::FileOutputStream os { juce::File (argv[2]) };
        juce::PNGImageFormat().writeImageToStream (img, os);
        return 0;
    }

    auto& pm = p.presets;
    std::cout << "Stock presets found: " << pm.all().size() << std::endl;
    CHECK (pm.all().size() >= 10, "expected >= 10 stock presets");

    for (size_t i = 0; i < pm.all().size(); ++i)
    {
        pm.load ((int) i);
        CHECK (pm.lastUnknownCount() == 0, pm.all()[i].name + " contains unknown parameter ids");
        juce::MidiBuffer on; on.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 110), 0);
        p.prepareToPlay (44100.0, 512);
        auto a = run (p, on, 60);
        juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 36), 0);
        auto b = run (p, off, 30);
        std::cout << pm.all()[i].name << ": rms=" << a.rms << " peak=" << a.peak << std::endl;
        CHECK (a.finite && b.finite, pm.all()[i].name + " produced NaN/Inf");
        CHECK (a.rms > 1.0e-3, pm.all()[i].name + " is silent");
        CHECK (a.peak <= 1.0, pm.all()[i].name + " exceeds 0 dBFS");
    }

    // fuzz
    juce::Random rnd (42);
    for (int it = 0; it < 150; ++it)
    {
        for (auto* par : p.getParameters()) par->setValueNotifyingHost (rnd.nextFloat());
        p.prepareToPlay (it % 2 ? 48000.0 : 44100.0, 512);
        juce::MidiBuffer m;
        for (int k = 0; k < 3; ++k) m.addEvent (juce::MidiMessage::noteOn (1 + (it % 3), 28 + rnd.nextInt (40), (juce::uint8) (30 + rnd.nextInt (97))), k * 40);
        auto s = run (p, m, 24, 256 + 128 * (it % 3));
        CHECK (s.finite, "fuzz iteration " + juce::String (it) + " produced NaN/Inf");
        juce::MidiBuffer off; off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        run (p, off, 4);
    }

    // preset round trip: save -> load keeps values
    pm.load (0);
    const float before = p.apvts.getRawParameterValue ("f_cut")->load();
    juce::MemoryBlock mb; p.getStateInformation (mb);
    pm.initPreset();
    p.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (std::abs (p.apvts.getRawParameterValue ("f_cut")->load() - before) < 1.0e-3f, "state round-trip changed f_cut");

    // CPU benchmark: heaviest case (poly, 7x unison, 4x OS, all fx on)
    for (auto* par : p.getParameters()) par->setValueNotifyingHost (par->getDefaultValue());
    auto set = [&] (const char* id, float real) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (real)); };
    set ("mode", 2); set ("uni_voices", 7); set ("o2_level", 0.8f); set ("da_on", 1); set ("db_on", 1); set ("d_os", 2); set ("bc_on", 1);
    set ("mfx_type", 1); set ("c_on", 1); set ("eq_on", 1); set ("clip_on", 1); set ("a_sus", 1.0f);
    p.prepareToPlay (44100.0, 512);
    juce::MidiBuffer chord; for (int n : { 36, 40, 43, 47, 48, 52, 55, 59 }) chord.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    auto t0 = std::chrono::steady_clock::now();
    auto s = run (p, chord, 861); // ~10 s of audio
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::cout << "Worst-case load: " << (secs / 10.0 * 100.0) << " % of one core (8 voices x 7 unison x2 osc, 4x OS)" << std::endl;
    CHECK (s.finite, "worst case NaN");

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
