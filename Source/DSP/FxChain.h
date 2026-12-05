#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../Parameters.h"
#include "Dsp.h"
#include <memory>
#include <string>
#include <unordered_map>

namespace greco
{
struct DistParams { bool on = false; int type = 0; float gain = 1, shape = 0.5f, bias = 0, tone = 0, mix = 1, outGain = 1; };

/** One distortion slot: 12 waveshaper models + bias + tone tilt + mix. Runs at the (oversampled) rate it's given. */
class DistSlot
{
public:
    void reset() { for (auto& s : st) s = {}; }
    void process (juce::dsp::AudioBlock<float>& block, const DistParams& p, float rate);
private:
    struct State { float tone = 0, tape = 0; };
    State st[2];
};

class Compressor
{
public:
    void prepare (double sr) { fs = (float) sr; reset(); }
    void reset() { grDb = 0; hp[0] = hp[1] = 0; }
    void process (float* L, float* R, int n, int mode, float thr, float ratio, float attMs, float relMs,
                  float kneeDb, float color, float makeupDb, float mix, float scHz);
private:
    float fs = 44100.0f, grDb = 0.0f, hp[2] {};
};

class Limiter
{
public:
    void prepare (double sr);
    int  getLatency() const noexcept { return N; }
    void process (float* L, float* R, int n, bool on, float ceilDb, float relMs);
private:
    int N = 64, w = 0, wd = 0;
    float gRel = 1.0f;
    double sum = 0.0;
    std::vector<float> tgt, avg, dl[2];
    float fs = 44100.0f;
};

class FxChain
{
public:
    explicit FxChain (APVTS& apvts);
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer);
    int  getLatencySamples() const;

private:
    static constexpr int kChunk = 512;
    void processChunk (float* L, float* R, int n);
    void processDist (float* L, float* R, int n);
    void processCrusher (float* L, float* R, int n);
    void processModFx (float* L, float* R, int n);
    void processEq (float* L, float* R, int n);
    void processOutput (float* L, float* R, int n);
    void processClipper (float* L, float* R, int n);
    DistParams readDist (const char* pfx);
    int osLatency (int osIndex) const;

    APVTS& apvts;
    double fs = 44100.0;
    std::unordered_map<std::string, Ref> refs;
    Ref R (const char* id);

    // distortion
    DistSlot slotA, slotB;
    juce::dsp::LinkwitzRileyFilter<float> lr;
    std::unique_ptr<juce::dsp::Oversampling<float>> over2, over4;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> lowDelay { 2048 }, bypassDelay { 2048 };
    juce::AudioBuffer<float> hiBuf, loBuf;
    float dcX[2] {}, dcY[2] {};
    int lastOs = -1;

    // crusher
    float crHeld[2] {}, crCount = 0.0f, crThr = 1.0f;
    dsp::Rng rng;

    // mod fx
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Phaser<float> phaser;
    int lastMfx = -1;

    // eq
    dsp::Biquad eq[5][2];
    float eqLast[12] {};
    bool eqInit = false;

    Compressor comp;
    Limiter limiter;

    // output
    dsp::Biquad sideHp[2];
    float lastMonoBelow = -1.0f;
    juce::SmoothedValue<float> masterGain;
};
}
