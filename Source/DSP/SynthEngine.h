#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters.h"
#include "Dsp.h"
#include <vector>

namespace greco
{
/** Mono/legato/poly bass engine: 2 unison oscillators (PolyBLEP) + sub + noise/click,
    ZDF filter, 3 envelopes, 2 LFOs, glide, MPE and scale snapping. */
class SynthEngine
{
public:
    explicit SynthEngine (APVTS& apvts);

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi);

    /** Last note played (MIDI float) for the UI's note display, -1 if none. */
    float getDisplayNote() const noexcept { return displayNote.load(); }

private:
    static constexpr int kMaxVoices = 8;
    static constexpr int kMaxUni    = 7;
    static constexpr int kTick      = 16;

    struct OscRefs { Ref wave, oct, semi, fine, level, pwm, phase, uni; };
    struct LfoRefs { Ref shape, dest, rate, depth, retrig; };

    struct Refs
    {
        Ref mode, glide, glideMode, bendRange, tuneSemi, tuneFine, scale, root;
        Ref uniVoices, uniDetune, uniSpread, uniCenter, uniRand, uniDrift;
        OscRefs osc[2];
        Ref fmAmt, subWave, subOct, subLevel, noiseLevel, clickLevel, clickTone, clickDecay;
        Ref penvAmt, penvDecay, aAtt, aDec, aSus, aRel;
        Ref fType, fCut, fRes, fDrive, fKey, fEnv, fAtt, fDec, fSus, fRel, velAmp, velCut;
        LfoRefs lfo[2];
        Ref mpeOn, mpeRange, mpePressCut, mpeSlideDrive;
    };

    struct Voice
    {
        bool active = false, gate = false;
        int note = -1, channel = 0;
        float velocity = 1.0f;
        uint64_t age = 0;
        float curNote = 60.0f, targetNote = 60.0f, glideStep = 0.0f;
        int glideLeft = 0;
        float phase1[kMaxUni] {}, phase2[kMaxUni] {}, subPhase = 0.0f;
        float driftA[kMaxUni] {}, driftB[kMaxUni] {};
        dsp::Adsr ampEnv, fltEnv;
        float pitchEnv = 0.0f, clickEnv = 0.0f, clickLp = 0.0f;
        dsp::Lfo lfo[2];
        dsp::VoiceFilter filter;
        dsp::Rng rng;
    };

    struct Held { int note; float vel; int ch; };

    void handleMessage (const juce::MidiMessage& m);
    void noteOn (int ch, int note, float vel);
    void noteOff (int ch, int note);
    void allNotesOff();
    void startVoice (Voice& v, int note, int ch, float vel, bool retrigger, bool glideAllowed);
    Voice* allocateVoice();
    int snapNote (int note) const;
    void renderChunk (float* L, float* R, int n);
    void renderVoice (Voice& v, float* L, float* R, int n);
    float bendSemis (const Voice& v) const;

    APVTS& apvts;
    Refs r;
    double fs = 44100.0;
    Voice voices[kMaxVoices];
    std::vector<Held> heldStack;
    std::vector<std::pair<int, int>> sustained;
    int snapMap[16][128] {};
    bool sustainPedal = false;
    float bend[16] {}, pressure[16] {}, slide[16] {};
    float lastNote = -1.0f;
    float globalLfoPhase[2] {};
    uint64_t ageCounter = 0;
    dsp::Rng globalRng;
    std::atomic<float> displayNote { -1.0f };
};
}
