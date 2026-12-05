#include "Parameters.h"

namespace greco
{
namespace
{
enum class Fmt { Plain, Percent, Hz, Ms, Db, Semi, Cents, Ratio, Bits, Degrees, HzOff, Width, Seconds };

juce::String fmtValue (Fmt f, float v)
{
    auto sgn = [] (float x) { return x > 0.0f ? "+" : ""; };
    switch (f)
    {
        case Fmt::Percent: return juce::String (juce::roundToInt (v * 100.0f)) + " %";
        case Fmt::Width:   return juce::String (juce::roundToInt (v * 100.0f)) + " %";
        case Fmt::Hz:      return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz"
                                  : (v >= 100.0f ? juce::String (juce::roundToInt (v)) : juce::String (v, 1)) + " Hz";
        case Fmt::HzOff:   return v <= 20.5f ? juce::String ("Off")
                                  : (v >= 100.0f ? juce::String (juce::roundToInt (v)) : juce::String (v, 1)) + " Hz";
        case Fmt::Ms:      return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s"
                                  : (v >= 100.0f ? juce::String (juce::roundToInt (v)) : juce::String (v, 1)) + " ms";
        case Fmt::Seconds: return juce::String (v, 2) + " s";
        case Fmt::Db:      return juce::String (sgn (v)) + juce::String (v, 1) + " dB";
        case Fmt::Semi:    return juce::String (sgn (v)) + juce::String (v, 1) + " st";
        case Fmt::Cents:   return juce::String (sgn (v)) + juce::String (v, 1) + " ct";
        case Fmt::Ratio:   return juce::String (v, 1) + ":1";
        case Fmt::Bits:    return juce::String (v, 1) + " bit";
        case Fmt::Degrees: return juce::String (juce::roundToInt (v * 360.0f)) + " deg";
        default:           return juce::String (v, 2);
    }
}

float parseValue (Fmt f, const juce::String& t)
{
    auto v = t.retainCharacters ("0123456789.-+").getFloatValue();
    auto lower = t.toLowerCase();
    switch (f)
    {
        case Fmt::Percent: case Fmt::Width: return v / 100.0f;
        case Fmt::Hz: case Fmt::HzOff:      return lower.contains ("k") ? v * 1000.0f : v;
        case Fmt::Ms:                       return (lower.contains ("s") && ! lower.contains ("ms")) ? v * 1000.0f : v;
        case Fmt::Degrees:                  return v / 360.0f;
        default:                            return v;
    }
}

struct Builder
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> list;

    void f (const char* id, const char* name, float lo, float hi, float def, Fmt fmt = Fmt::Plain,
            float centre = -1.0f, float step = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        if (centre > lo && centre < hi) r.setSkewForCentre (centre);
        auto attrs = juce::AudioParameterFloatAttributes()
                         .withStringFromValueFunction ([fmt] (float v, int) { return fmtValue (fmt, v); })
                         .withValueFromStringFunction ([fmt] (const juce::String& t) { return parseValue (fmt, t); });
        list.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, attrs));
    }

    void i (const char* id, const char* name, int lo, int hi, int def, Fmt fmt = Fmt::Plain)
    {
        auto attrs = juce::AudioParameterIntAttributes()
                         .withStringFromValueFunction ([fmt, lo] (int v, int) {
                             return fmt == Fmt::Semi ? (v > 0 ? "+" : "") + juce::String (v) + " st"
                                                     : (v > 0 && fmt == Fmt::Plain && lo < 0 ? "+" : "") + juce::String (v); });
        list.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, lo, hi, def, attrs));
    }

    void c (const char* id, const char* name, juce::StringArray choices, int def = 0)
    {
        list.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, choices, def));
    }

    void b (const char* id, const char* name, bool def = false)
    {
        list.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }
};

const juce::StringArray kWaves { "Sine", "Triangle", "Saw", "Square" };
const juce::StringArray kDistTypes { "Overdrive", "Soft Clip", "Hard Clip", "Tube", "Tape", "Fuzz",
                                     "Foldback", "Sine Fold", "Rectifier", "Chebyshev", "Diode", "Power" };

void addOsc (Builder& b, int n)
{
    auto p = juce::String ("o") + juce::String (n) + "_";
    auto nm = juce::String ("Osc") + juce::String (n) + " ";
    b.c ((p + "wave").toRawUTF8(), (nm + "Wave").toRawUTF8(), kWaves, n == 1 ? 0 : 2);
    b.i (juce::String (p + "oct").toRawUTF8(), (nm + "Octave").toRawUTF8(), -3, 3, 0);
    b.i (juce::String (p + "semi").toRawUTF8(), (nm + "Semi").toRawUTF8(), -12, 12, 0, Fmt::Semi);
    b.f (juce::String (p + "fine").toRawUTF8(), (nm + "Fine").toRawUTF8(), -100.0f, 100.0f, 0.0f, Fmt::Cents);
    b.f (juce::String (p + "level").toRawUTF8(), (nm + "Level").toRawUTF8(), 0.0f, 1.0f, n == 1 ? 0.85f : 0.0f, Fmt::Percent);
    b.f (juce::String (p + "pwm").toRawUTF8(), (nm + "Pulse Width").toRawUTF8(), 0.05f, 0.95f, 0.5f, Fmt::Percent);
    b.f (juce::String (p + "phase").toRawUTF8(), (nm + "Start Phase").toRawUTF8(), 0.0f, 1.0f, 0.0f, Fmt::Degrees);
    b.b (juce::String (p + "uni").toRawUTF8(), (nm + "Unison").toRawUTF8(), true);
}

void addLfo (Builder& b, int n)
{
    auto p = juce::String ("lfo") + juce::String (n) + "_";
    auto nm = juce::String ("LFO") + juce::String (n) + " ";
    b.c (juce::String (p + "shape").toRawUTF8(), (nm + "Shape").toRawUTF8(),
         { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H" });
    b.c (juce::String (p + "dest").toRawUTF8(), (nm + "Dest").toRawUTF8(),
         { "Off", "Pitch", "Cutoff", "Resonance", "Amp", "PWM", "Uni Detune", "FM", "Osc2 Fine", "Drive" });
    b.f (juce::String (p + "rate").toRawUTF8(), (nm + "Rate").toRawUTF8(), 0.05f, 40.0f, 2.0f, Fmt::Hz, 2.0f);
    b.f (juce::String (p + "depth").toRawUTF8(), (nm + "Depth").toRawUTF8(), 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.b (juce::String (p + "retrig").toRawUTF8(), (nm + "Retrigger").toRawUTF8(), true);
}

void addDist (Builder& b, const char* pfx, const char* nm)
{
    juce::String p (pfx), n (nm);
    b.b (juce::String (p + "on").toRawUTF8(), (n + " On").toRawUTF8(), false);
    b.c (juce::String (p + "type").toRawUTF8(), (n + " Type").toRawUTF8(), kDistTypes);
    b.f (juce::String (p + "drive").toRawUTF8(), (n + " Drive").toRawUTF8(), 0.0f, 1.0f, 0.3f, Fmt::Percent);
    b.f (juce::String (p + "shape").toRawUTF8(), (n + " Shape").toRawUTF8(), 0.0f, 1.0f, 0.5f, Fmt::Percent);
    b.f (juce::String (p + "bias").toRawUTF8(), (n + " Bias").toRawUTF8(), -1.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f (juce::String (p + "tone").toRawUTF8(), (n + " Tone").toRawUTF8(), -1.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f (juce::String (p + "mix").toRawUTF8(), (n + " Mix").toRawUTF8(), 0.0f, 1.0f, 1.0f, Fmt::Percent);
    b.f (juce::String (p + "out").toRawUTF8(), (n + " Output").toRawUTF8(), -24.0f, 12.0f, 0.0f, Fmt::Db);
}
} // namespace

const char* const kScaleNames[] = { "Off", "Major", "Minor", "H.Minor", "Phrygian", "Dorian", "Pent Min", "Pent Maj", "Blues" };
const int kNumScales = 9;

const int* scaleIntervals (int s, int& count)
{
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minor[] = { 0, 2, 3, 5, 7, 8, 10 },
                     hmin[] = { 0, 2, 3, 5, 7, 8, 11 },  phr[] = { 0, 1, 3, 5, 7, 8, 10 },
                     dor[] = { 0, 2, 3, 5, 7, 9, 10 },   pmin[] = { 0, 3, 5, 7, 10 },
                     pmaj[] = { 0, 2, 4, 7, 9 },         blues[] = { 0, 3, 5, 6, 7, 10 };
    switch (s)
    {
        case 1: count = 7; return major;
        case 2: count = 7; return minor;
        case 3: count = 7; return hmin;
        case 4: count = 7; return phr;
        case 5: count = 7; return dor;
        case 6: count = 5; return pmin;
        case 7: count = 5; return pmaj;
        case 8: count = 6; return blues;
        default: count = 0; return nullptr;
    }
}

juce::String noteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (n < 0 || n > 127) return "--";
    return juce::String (names[n % 12]) + juce::String (n / 12 - 2);
}

Ref makeRef (APVTS& apvts, const juce::String& id)
{
    static std::atomic<float> dummy { 0.0f };
    Ref r;
    r.p = apvts.getRawParameterValue (id);
    if (r.p == nullptr)
    {
        DBG ("GrecoBass: unknown parameter id " << id);
        jassertfalse;
        r.p = &dummy;
    }
    return r;
}

APVTS::ParameterLayout createParameterLayout()
{
    Builder b;

    // ---- Voice / global -----------------------------------------------------
    b.c ("mode", "Voice Mode", { "Mono", "Legato", "Poly" }, 0);
    b.f ("glide", "Glide Time", 0.0f, 2000.0f, 0.0f, Fmt::Ms, 200.0f);
    b.c ("glide_mode", "Glide Mode", { "Always", "Legato" }, 1);
    b.i ("bend_range", "Pitch Bend Range", 0, 24, 2, Fmt::Semi);
    b.i ("tune_semi", "Tune Semitones", -24, 24, 0, Fmt::Semi);
    b.f ("tune_fine", "Tune Fine", -100.0f, 100.0f, 0.0f, Fmt::Cents);
    juce::StringArray scales; for (int s = 0; s < kNumScales; ++s) scales.add (kScaleNames[s]);
    b.c ("scale", "Snap Scale", scales, 0);
    b.c ("root", "Snap Root", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    b.f ("master_db", "Master", -36.0f, 6.0f, -3.0f, Fmt::Db);

    // ---- Unison -------------------------------------------------------------
    b.i ("uni_voices", "Unison Voices", 1, 7, 1);
    b.f ("uni_detune", "Unison Detune", 0.0f, 100.0f, 20.0f, Fmt::Cents, 25.0f);
    b.f ("uni_spread", "Unison Stereo Spread", 0.0f, 1.0f, 0.7f, Fmt::Percent);
    b.f ("uni_center", "Unison Center Emphasis", 0.0f, 1.0f, 0.3f, Fmt::Percent);
    b.f ("uni_rand", "Unison Phase Random", 0.0f, 1.0f, 1.0f, Fmt::Percent);
    b.f ("uni_drift", "Analog Drift", 0.0f, 1.0f, 0.0f, Fmt::Percent);

    // ---- Oscillators --------------------------------------------------------
    addOsc (b, 1);
    addOsc (b, 2);
    b.f ("fm_amt", "FM Osc1>Osc2", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.c ("sub_wave", "Sub Wave", { "Sine", "Triangle", "Square" }, 0);
    b.c ("sub_oct", "Sub Octave", { "-1 Oct", "-2 Oct" }, 0);
    b.f ("sub_level", "Sub Level", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("noise_level", "Noise", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("click_level", "Click Level", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("click_tone", "Click Tone", 500.0f, 12000.0f, 3000.0f, Fmt::Hz, 3000.0f);
    b.f ("click_decay", "Click Decay", 1.0f, 30.0f, 6.0f, Fmt::Ms);

    // ---- Envelopes ----------------------------------------------------------
    b.f ("penv_amt", "Pitch Env Amount", -48.0f, 48.0f, 0.0f, Fmt::Semi);
    b.f ("penv_decay", "Pitch Env Decay", 1.0f, 2000.0f, 60.0f, Fmt::Ms, 120.0f);
    b.f ("a_att", "Amp Attack", 0.1f, 3000.0f, 1.0f, Fmt::Ms, 40.0f);
    b.f ("a_dec", "Amp Decay", 5.0f, 10000.0f, 800.0f, Fmt::Ms, 600.0f);
    b.f ("a_sus", "Amp Sustain", 0.0f, 1.0f, 1.0f, Fmt::Percent);
    b.f ("a_rel", "Amp Release", 5.0f, 8000.0f, 150.0f, Fmt::Ms, 300.0f);

    // ---- Filter -------------------------------------------------------------
    b.c ("f_type", "Filter Type", { "LP 24", "LP 12", "BP", "HP", "Notch" }, 0);
    b.f ("f_cut", "Cutoff", 20.0f, 20000.0f, 8000.0f, Fmt::Hz, 1000.0f);
    b.f ("f_res", "Resonance", 0.0f, 1.0f, 0.1f, Fmt::Percent);
    b.f ("f_drive", "Filter Drive", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("f_key", "Key Track", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("f_env", "Filter Env Amount", -1.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("f_att", "Filter Attack", 0.1f, 3000.0f, 1.0f, Fmt::Ms, 40.0f);
    b.f ("f_dec", "Filter Decay", 5.0f, 10000.0f, 300.0f, Fmt::Ms, 500.0f);
    b.f ("f_sus", "Filter Sustain", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("f_rel", "Filter Release", 5.0f, 8000.0f, 200.0f, Fmt::Ms, 300.0f);
    b.f ("vel_amp", "Velocity > Amp", 0.0f, 1.0f, 0.5f, Fmt::Percent);
    b.f ("vel_cut", "Velocity > Cutoff", 0.0f, 1.0f, 0.0f, Fmt::Percent);

    // ---- LFOs / MPE ---------------------------------------------------------
    addLfo (b, 1);
    addLfo (b, 2);
    b.b ("mpe_on", "MPE", false);
    b.i ("mpe_range", "MPE Bend Range", 1, 96, 48, Fmt::Semi);
    b.f ("mpe_press_cut", "MPE Pressure > Cutoff", -1.0f, 1.0f, 0.5f, Fmt::Percent);
    b.f ("mpe_slide_drive", "MPE Slide > Drive", -1.0f, 1.0f, 0.0f, Fmt::Percent);

    // ---- Distortion ---------------------------------------------------------
    addDist (b, "da_", "Dist A");
    addDist (b, "db_", "Dist B");
    b.f ("d_xover", "Dist Low Keep", 20.0f, 500.0f, 20.0f, Fmt::HzOff, 120.0f);
    b.c ("d_os", "Oversampling", { "Off", "2x", "4x" }, 1);
    b.b ("bc_on", "Crusher On", false);
    b.f ("bc_bits", "Crusher Bits", 1.0f, 16.0f, 8.0f, Fmt::Bits);
    b.f ("bc_rate", "Crusher Rate Reduction", 0.0f, 1.0f, 0.3f, Fmt::Percent);
    b.f ("bc_jitter", "Crusher Jitter", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("bc_mix", "Crusher Mix", 0.0f, 1.0f, 1.0f, Fmt::Percent);

    // ---- Mod FX -------------------------------------------------------------
    b.c ("mfx_type", "Mod FX Type", { "Off", "Chorus", "Flanger", "Phaser" }, 0);
    b.f ("mfx_rate", "Mod FX Rate", 0.05f, 10.0f, 0.6f, Fmt::Hz, 0.8f);
    b.f ("mfx_depth", "Mod FX Depth", 0.0f, 1.0f, 0.5f, Fmt::Percent);
    b.f ("mfx_fb", "Mod FX Feedback", -0.95f, 0.95f, 0.0f, Fmt::Percent);
    b.f ("mfx_mix", "Mod FX Mix", 0.0f, 1.0f, 0.3f, Fmt::Percent);

    // ---- Master: EQ / Comp / Clip / Limit / Output -------------------------
    b.b ("eq_on", "EQ On", false);
    b.f ("eq_lc", "EQ Low Cut", 20.0f, 400.0f, 20.0f, Fmt::HzOff, 60.0f);
    b.f ("eq_ls_f", "EQ Low Shelf Freq", 30.0f, 400.0f, 100.0f, Fmt::Hz, 100.0f);
    b.f ("eq_ls_g", "EQ Low Shelf Gain", -15.0f, 15.0f, 0.0f, Fmt::Db);
    b.f ("eq_p1_f", "EQ Peak 1 Freq", 60.0f, 2000.0f, 250.0f, Fmt::Hz, 300.0f);
    b.f ("eq_p1_g", "EQ Peak 1 Gain", -15.0f, 15.0f, 0.0f, Fmt::Db);
    b.f ("eq_p1_q", "EQ Peak 1 Q", 0.3f, 10.0f, 1.0f, Fmt::Plain, 1.0f);
    b.f ("eq_p2_f", "EQ Peak 2 Freq", 400.0f, 8000.0f, 1500.0f, Fmt::Hz, 2000.0f);
    b.f ("eq_p2_g", "EQ Peak 2 Gain", -15.0f, 15.0f, 0.0f, Fmt::Db);
    b.f ("eq_p2_q", "EQ Peak 2 Q", 0.3f, 10.0f, 1.0f, Fmt::Plain, 1.0f);
    b.f ("eq_hs_f", "EQ High Shelf Freq", 2000.0f, 16000.0f, 8000.0f, Fmt::Hz, 6000.0f);
    b.f ("eq_hs_g", "EQ High Shelf Gain", -15.0f, 15.0f, 0.0f, Fmt::Db);

    b.b ("c_on", "Comp On", false);
    b.c ("c_mode", "Comp Mode", { "Clean", "Opto", "VCA" }, 0);
    b.f ("c_thr", "Comp Threshold", -60.0f, 0.0f, -18.0f, Fmt::Db);
    b.f ("c_ratio", "Comp Ratio", 1.0f, 20.0f, 3.0f, Fmt::Ratio, 4.0f);
    b.f ("c_att", "Comp Attack", 0.1f, 100.0f, 10.0f, Fmt::Ms, 10.0f);
    b.f ("c_rel", "Comp Release", 10.0f, 1000.0f, 150.0f, Fmt::Ms, 150.0f);
    b.f ("c_knee", "Comp Knee", 0.0f, 24.0f, 6.0f, Fmt::Db);
    b.f ("c_color", "Comp Color", 0.0f, 1.0f, 0.0f, Fmt::Percent);
    b.f ("c_makeup", "Comp Makeup", 0.0f, 24.0f, 0.0f, Fmt::Db);
    b.f ("c_mix", "Comp Mix", 0.0f, 1.0f, 1.0f, Fmt::Percent);
    b.f ("c_sc", "Comp Sidechain HPF", 20.0f, 300.0f, 60.0f, Fmt::Hz, 80.0f);

    b.b ("clip_on", "Clipper On", false);
    b.c ("clip_type", "Clipper Type", { "Soft", "Hard", "Cubic" }, 0);
    b.f ("clip_drive", "Clipper Drive", 0.0f, 24.0f, 0.0f, Fmt::Db);
    b.f ("clip_ceil", "Clipper Ceiling", -12.0f, 0.0f, 0.0f, Fmt::Db);

    b.b ("lim_on", "Limiter On", true);
    b.f ("lim_ceil", "Limiter Ceiling", -12.0f, 0.0f, -0.3f, Fmt::Db);
    b.f ("lim_rel", "Limiter Release", 10.0f, 500.0f, 80.0f, Fmt::Ms, 80.0f);

    b.f ("width", "Stereo Width", 0.0f, 2.0f, 1.0f, Fmt::Width);
    b.f ("mono_below", "Mono Below", 0.0f, 300.0f, 0.0f, Fmt::HzOff, 100.0f);

    return { b.list.begin(), b.list.end() };
}
} // namespace greco
