#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

// Small, allocation-free DSP building blocks used by the synth engine and the FX chain.
namespace greco::dsp
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float dbToGain (float db) noexcept   { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept    { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float midiToHz (float n) noexcept    { return 440.0f * std::exp2 ((n - 69.0f) / 12.0f); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }

/** Pade approximation of tanh, clamped so it never exceeds +-1. */
inline float fastTanh (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

struct Rng
{
    uint32_t s = 0x1234567u;
    void seed (uint32_t v) noexcept { s = v ? v : 0x1234567u; }
    float next() noexcept   // -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }
    float next01() noexcept { return next() * 0.5f + 0.5f; }
};

/** PolyBLEP residual for band-limited discontinuities (see Valimaki/Huovilainen). */
inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)         { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt)  { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

/** 0 sine, 1 triangle, 2 saw, 3 square (pw = pulse width). phase in [0,1). */
inline float oscWave (int type, float p, float dt, float pw) noexcept
{
    switch (type)
    {
        case 0:  return std::sin (kTwoPi * p);
        case 1:  return 4.0f * std::abs (p - 0.5f) - 1.0f;
        case 2:  return 2.0f * p - 1.0f - polyBlep (p, dt);
        default:
        {
            float v = p < pw ? 1.0f : -1.0f;
            v += polyBlep (p, dt);
            float q = p - pw; if (q < 0.0f) q += 1.0f;
            v -= polyBlep (q, dt);
            return v;
        }
    }
}

/** Analog-style ADSR: linear attack, exponential decay/release (time = about -60 dB). */
class Adsr
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };

    void setSampleRate (double sr) noexcept { fs = (float) sr; }

    void set (float attMs, float decMs, float sus, float relMs) noexcept
    {
        attInc  = 1.0f / std::max (8.0f, attMs * 0.001f * fs);
        decCoef = std::exp (-6.9f / std::max (8.0f, decMs * 0.001f * fs));
        relCoef = std::exp (-6.9f / std::max (8.0f, relMs * 0.001f * fs));
        sustain = sus;
    }
    void noteOn() noexcept  { stage = Attack; }
    void noteOff() noexcept { if (stage != Idle) stage = Release; }
    void reset() noexcept   { stage = Idle; level = 0.0f; }
    bool isIdle() const noexcept { return stage == Idle; }
    Stage getStage() const noexcept { return stage; }

    float tick() noexcept
    {
        switch (stage)
        {
            case Attack:  level += attInc; if (level >= 1.0f) { level = 1.0f; stage = Decay; } break;
            case Decay:
                level = sustain + (level - sustain) * decCoef;
                if (level - sustain < 1.0e-4f)
                {
                    level = sustain;
                    stage = sustain <= 1.0e-5f ? Idle : Sustain;
                    if (stage == Idle) level = 0.0f;
                }
                break;
            case Sustain: level += (sustain - level) * 0.002f; break;
            case Release: level *= relCoef; if (level < 1.0e-5f) { level = 0.0f; stage = Idle; } break;
            default: break;
        }
        return level;
    }

private:
    float fs = 44100.0f, attInc = 0.01f, decCoef = 0.999f, relCoef = 0.999f, sustain = 1.0f, level = 0.0f;
    Stage stage = Idle;
};

struct Lfo
{
    float phase = 0.0f, snh = 0.0f;

    float value (int shape) const noexcept
    {
        switch (shape)
        {
            case 0:  return std::sin (kTwoPi * phase);
            case 1:  return 4.0f * std::abs (phase - 0.5f) - 1.0f;
            case 2:  return 2.0f * phase - 1.0f;
            case 3:  return 1.0f - 2.0f * phase;
            case 4:  return phase < 0.5f ? 1.0f : -1.0f;
            default: return snh;
        }
    }
    void advance (float inc, Rng& rng) noexcept
    {
        phase += inc;
        if (phase >= 1.0f) { phase -= std::floor (phase); snh = rng.next(); }
    }
};

/** Zero-delay-feedback (TPT) filters. Stereo. Types: 0 LP24 ladder, 1 LP12 SVF, 2 BP, 3 HP, 4 Notch. */
class VoiceFilter
{
public:
    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c) { ic1[c] = ic2[c] = 0.0f; for (auto& s : st[c]) s = 0.0f; }
    }

    void setup (int t, float cutHz, float res, float drive, float fs) noexcept
    {
        type = t;
        cutHz = std::clamp (cutHz, 16.0f, std::min (20000.0f, fs * 0.45f));
        g = std::tan (kPi * cutHz / fs);
        driveGain = 1.0f + drive * 8.0f;
        useDrive  = drive > 0.001f;
        outComp   = 1.0f / (1.0f + drive * 1.5f);
        if (type == 0)
        {
            G = g / (1.0f + g);
            k = std::clamp (res, 0.0f, 1.0f) * 3.98f;
            G2 = G * G; G3 = G2 * G; G4 = G3 * G;
            invOnePlusG = 1.0f / (1.0f + g);
            ladDen = 1.0f / (1.0f + k * G4);
        }
        else
        {
            k = 2.0f - 1.98f * std::clamp (res, 0.0f, 1.0f);
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
    }

    void process (float& l, float& r) noexcept { l = tick (0, l); r = tick (1, r); }

private:
    float tick (int c, float in) noexcept
    {
        float x = useDrive ? fastTanh (in * driveGain) : in;

        if (type == 0)
        {
            auto* s = st[c];
            const float S = (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]) * invOnePlusG;   // see Zavalishin, "The Art of VA Filter Design"
            float u = (x - k * S) * ladDen;
            u = fastTanh (u);
            float yin = u;
            for (int i = 0; i < 4; ++i)
            {
                const float v = (yin - s[i]) * G;
                const float y = v + s[i];
                s[i] = y + v;
                yin = y;
            }
            return yin * outComp;
        }

        const float v3 = x - ic2[c];
        const float v1 = a1 * ic1[c] + a2 * v3;
        const float v2 = ic2[c] + a2 * ic1[c] + a3 * v3;
        ic1[c] = 2.0f * v1 - ic1[c];
        ic2[c] = 2.0f * v2 - ic2[c];
        switch (type)
        {
            case 1:  return v2 * outComp;
            case 2:  return k * v1 * outComp;
            case 3:  return (x - k * v1 - v2) * outComp;
            default: return (x - k * v1) * outComp;
        }
    }

    int type = 0;
    float g = 0.1f, G = 0.1f, G2 = 0, G3 = 0, G4 = 0, k = 0, a1 = 0, a2 = 0, a3 = 0;
    float invOnePlusG = 1.0f, ladDen = 1.0f, driveGain = 1.0f, outComp = 1.0f;
    bool useDrive = false;
    float ic1[2] {}, ic2[2] {}, st[2][4] {};
};

/** RBJ biquad, double precision (stable at low frequencies). */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() noexcept { z1 = z2 = 0.0; }
    float process (float x) noexcept
    {
        const double in = x, y = b0 * in + z1;
        z1 = b1 * in - a1 * y + z2;
        z2 = b2 * in - a2 * y;
        return (float) y;
    }

    void setRaw (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }

    void highpass (double fs, double f, double q = 0.70710678) noexcept
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * std::min (f, fs * 0.45) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setRaw ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void lowpass (double fs, double f, double q = 0.70710678) noexcept
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * std::min (f, fs * 0.45) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setRaw ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak (double fs, double f, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * std::min (f, fs * 0.45) / fs,
                     c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setRaw (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (double fs, double f, double gainDb, double q = 0.70710678) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * std::min (f, fs * 0.45) / fs,
                     c = std::cos (w), beta = 2.0 * std::sqrt (A) * (std::sin (w) / (2.0 * q));
        setRaw (A * ((A + 1) - (A - 1) * c + beta), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - beta),
                (A + 1) + (A - 1) * c + beta, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - beta);
    }
    void highShelf (double fs, double f, double gainDb, double q = 0.70710678) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * std::min (f, fs * 0.45) / fs,
                     c = std::cos (w), beta = 2.0 * std::sqrt (A) * (std::sin (w) / (2.0 * q));
        setRaw (A * ((A + 1) + (A - 1) * c + beta), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - beta),
                (A + 1) - (A - 1) * c + beta, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - beta);
    }
};
} // namespace greco::dsp
