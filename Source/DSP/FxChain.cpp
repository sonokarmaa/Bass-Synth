#include "FxChain.h"

namespace greco
{
using namespace dsp;

// ============================================================================
// Distortion models
// ============================================================================
static inline float shapeCore (int type, float x, float s) noexcept
{
    switch (type)
    {
        case 0:  return fastTanh (x * (1.0f + s * 2.0f));                                  // Overdrive
        case 1:  { const float p = 1.0f + s * 3.0f;                                          // Soft clip (variable knee)
                   return x / std::pow (1.0f + std::pow (std::abs (x), p), 1.0f / p); }
        case 2:  { const float y = std::clamp (x, -1.0f, 1.0f);                              // Hard clip -> smoothed
                   return lerp (y, 1.5f * y - 0.5f * y * y * y, s); }
        case 3:  return x >= 0.0f ? 1.0f - std::exp (-x)                                     // Tube (asymmetric)
                                  : -(1.0f - std::exp (x)) * (1.0f - 0.5f * s);
        case 4:  return fastTanh (x);                                                        // Tape (LP applied by caller)
        case 5:  { const float t = fastTanh (6.0f * x);                                      // Fuzz (+octave)
                   return lerp (t, 2.0f * std::abs (t) - 1.0f, s * 0.7f); }
        case 6:  { const float t = std::max (0.15f, 1.0f - 0.85f * s);                       // Foldback
                   if (x > t || x < -t) x = std::abs (std::abs (std::fmod (x - t, t * 4.0f)) - t * 2.0f) - t;
                   return x / t; }
        case 7:  return std::sin (x * (1.0f + s * 3.0f) * kPi * 0.5f);                       // Sine fold
        case 8:  { const float t = fastTanh (x);                                             // Rectifier half->full
                   return lerp (std::max (t, 0.0f), std::abs (t), s); }
        case 9:  { const float t = fastTanh (x), t2 = t * t, t3 = t2 * t;                    // Chebyshev T2->T3->T5
                   const float T2 = 2.0f * t2 - 1.0f, T3 = 4.0f * t3 - 3.0f * t, T5 = 16.0f * t3 * t2 - 20.0f * t3 + 5.0f * t;
                   const float w = s < 0.5f ? lerp (T2, T3, s * 2.0f) : lerp (T3, T5, (s - 0.5f) * 2.0f);
                   return 0.5f * t + 0.6f * w; }
        case 10: return x > 0.0f ? x / (1.0f + x) : std::max (x, -(1.0f - 0.7f * s));          // Diode
        default: { const float t = fastTanh (x);                                             // Power
                   return std::copysign (std::pow (std::abs (t), 1.0f / (1.0f + s * 3.0f)), t); }
    }
}

void DistSlot::process (juce::dsp::AudioBlock<float>& blk, const DistParams& p, float rate)
{
    if (! p.on) return;
    const float toneA = 1.0f - std::exp (-kTwoPi * 1200.0f / rate);
    const float tapeA = 0.15f + 0.85f * (1.0f - p.shape) * (1.0f - p.shape);
    const float b = p.bias * 0.8f;
    const float dcOff = shapeCore (p.type, b, p.shape);
    const float autoComp = std::pow (std::max (p.gain, 1.0f), -0.25f);
    const size_t chans = std::min<size_t> (2, blk.getNumChannels());
    const size_t n = blk.getNumSamples();

    for (size_t c = 0; c < chans; ++c)
    {
        float* d = blk.getChannelPointer (c);
        auto& s = st[c];
        for (size_t i = 0; i < n; ++i)
        {
            const float in = d[i];
            float y = shapeCore (p.type, in * p.gain + b, p.shape) - dcOff;
            if (p.type == 4) { s.tape += tapeA * (y - s.tape); y = s.tape; }
            y *= autoComp;
            s.tone += toneA * (y - s.tone);
            y = s.tone * (1.0f - p.tone) + (y - s.tone) * (1.0f + p.tone);
            d[i] = (in * (1.0f - p.mix) + y * p.mix) * p.outGain;
        }
    }
}

// ============================================================================
// Compressor (clean / opto / VCA flavours + colour)
// ============================================================================
void Compressor::process (float* L, float* R, int n, int mode, float thr, float ratio, float attMs, float relMs,
                          float knee, float color, float makeupDb, float mix, float scHz)
{
    const float hpA = 1.0f - std::exp (-kTwoPi * scHz / fs);
    float attT = attMs, relT = relMs;
    if (mode == 1) attT = attMs * 1.5f + 5.0f;
    if (mode == 2) { attT = attMs * 0.6f; relT = relMs * 0.7f; }
    const float attC = std::exp (-1.0f / (std::max (0.05f, attT) * 0.001f * fs));
    const float relC0 = std::exp (-1.0f / (relT * 0.001f * fs));
    const float makeup = dbToGain (makeupDb), slope = 1.0f / ratio - 1.0f, cd = 1.0f + color * 3.0f;

    for (int i = 0; i < n; ++i)
    {
        const float xl = L[i], xr = R[i];
        hp[0] += hpA * (xl - hp[0]);
        hp[1] += hpA * (xr - hp[1]);
        const float det = std::max (std::abs (xl - hp[0]), std::abs (xr - hp[1]));
        const float over = gainToDb (det) - thr;

        float gr;
        if (2.0f * over < -knee)                          gr = 0.0f;
        else if (knee > 0.01f && 2.0f * std::abs (over) <= knee) { const float t = over + knee * 0.5f; gr = slope * t * t / (2.0f * knee); }
        else                                              gr = slope * over;
        const float target = -gr;

        if (target > grDb) grDb = target + (grDb - target) * attC;
        else
        {
            float rc = relC0;
            if (mode == 1)   // opto: program-dependent release, slower when deeply compressed
                rc = std::exp (-1.0f / (std::min (relT * (0.5f + grDb / 12.0f), relT * 6.0f) * 0.001f * fs));
            grDb = target + (grDb - target) * rc;
        }
        const float g = dbToGain (-grDb) * makeup;
        float wl = xl * g, wr = xr * g;
        if (color > 0.0f)
        {
            if (mode == 2) { wl += 0.12f * color * wl * std::abs (wl); wr += 0.12f * color * wr * std::abs (wr); }
            else           { wl = fastTanh (wl * cd) / cd; wr = fastTanh (wr * cd) / cd; }
        }
        L[i] = xl * (1.0f - mix) + wl * mix;
        R[i] = xr * (1.0f - mix) + wr * mix;
    }
}

// ============================================================================
// Look-ahead limiter: min-window + box smoothing guarantees no overshoot
// ============================================================================
void Limiter::prepare (double sr)
{
    fs = (float) sr;
    N = std::max (8, (int) std::ceil (0.0015 * sr));
    tgt.assign ((size_t) N + 1, 1.0f);
    avg.assign ((size_t) N + 1, 1.0f);
    dl[0].assign ((size_t) N, 0.0f);
    dl[1].assign ((size_t) N, 0.0f);
    w = wd = 0; gRel = 1.0f; sum = (double) (N + 1);
}

void Limiter::process (float* L, float* R, int n, bool on, float ceilDb, float relMs)
{
    const float ceil = dbToGain (ceilDb);
    const float relC = std::exp (-1.0f / (std::max (1.0f, relMs) * 0.001f * fs));
    const int W = N + 1;
    for (int i = 0; i < n; ++i)
    {
        const float peak = std::max (std::abs (L[i]), std::abs (R[i]));
        tgt[(size_t) w] = (on && peak > ceil) ? ceil / peak : 1.0f;
        float m = 1.0f;
        for (int k = 0; k < W; ++k) m = std::min (m, tgt[(size_t) k]);
        gRel = (m < gRel) ? m : m + (gRel - m) * relC;
        sum += gRel - avg[(size_t) w];
        avg[(size_t) w] = gRel;
        const float g = (float) (sum / W);
        w = (w + 1) % W;

        const float oL = dl[0][(size_t) wd], oR = dl[1][(size_t) wd];
        dl[0][(size_t) wd] = L[i]; dl[1][(size_t) wd] = R[i];
        wd = (wd + 1) % N;
        L[i] = oL * g; R[i] = oR * g;
    }
}

// ============================================================================
// FxChain
// ============================================================================
FxChain::FxChain (APVTS& a) : apvts (a) {}

Ref FxChain::R (const char* id)
{
    auto it = refs.find (id);
    if (it == refs.end()) it = refs.emplace (id, makeRef (apvts, id)).first;
    return it->second;
}

int FxChain::osLatency (int os) const
{
    if (os == 1 && over2) return (int) std::lround (over2->getLatencyInSamples());
    if (os == 2 && over4) return (int) std::lround (over4->getLatencyInSamples());
    return 0;
}

int FxChain::getLatencySamples() const
{
    const int os = (int) std::lround (apvts.getRawParameterValue ("d_os")->load());
    return osLatency (os) + limiter.getLatency();
}

void FxChain::prepare (double sampleRate, int)
{
    fs = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) kChunk, 2 };
    using OS = juce::dsp::Oversampling<float>;
    over2 = std::make_unique<OS> (2, 1, OS::filterHalfBandFIREquiripple, true, true);
    over4 = std::make_unique<OS> (2, 2, OS::filterHalfBandFIREquiripple, true, true);
    over2->initProcessing (kChunk);
    over4->initProcessing (kChunk);
    lr.prepare (spec);
    lr.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    lowDelay.prepare (spec); bypassDelay.prepare (spec);
    hiBuf.setSize (2, kChunk); loBuf.setSize (2, kChunk);
    chorus.prepare (spec); phaser.prepare (spec);
    comp.prepare (sampleRate);
    limiter.prepare (sampleRate);
    masterGain.reset (sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue (dbToGain (R ("master_db")()));
    reset();
}

void FxChain::reset()
{
    slotA.reset(); slotB.reset();
    if (over2) over2->reset();
    if (over4) over4->reset();
    lr.reset(); lowDelay.reset(); bypassDelay.reset();
    chorus.reset(); phaser.reset(); comp.reset();
    for (auto& b : eq) for (auto& c : b) c.reset();
    for (auto& s : sideHp) s.reset();
    for (int c = 0; c < 2; ++c) { dcX[c] = dcY[c] = 0.0f; crHeld[c] = 0.0f; }
    lastOs = -1; lastMfx = -1; eqInit = false; lastMonoBelow = -1.0f;
}

void FxChain::process (juce::AudioBuffer<float>& buffer)
{
    const int total = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0);
    float* Rr = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : buffer.getWritePointer (0);
    for (int pos = 0; pos < total; pos += kChunk)
        processChunk (L + pos, Rr + pos, std::min (kChunk, total - pos));
}

void FxChain::processChunk (float* L, float* Rr, int n)
{
    processDist (L, Rr, n);
    processCrusher (L, Rr, n);
    processModFx (L, Rr, n);
    processEq (L, Rr, n);

    if (R ("c_on").b())
        comp.process (L, Rr, n, R ("c_mode").i(), R ("c_thr")(), R ("c_ratio")(), R ("c_att")(), R ("c_rel")(),
                      R ("c_knee")(), R ("c_color")(), R ("c_makeup")(), R ("c_mix")(), R ("c_sc")());

    processOutput (L, Rr, n);
    processClipper (L, Rr, n);
    limiter.process (L, Rr, n, R ("lim_on").b(), R ("lim_ceil")(), R ("lim_rel")());
}

DistParams FxChain::readDist (const char* pfx)
{
    const juce::String p (pfx);
    auto id = [&] (const char* s) { return (p + s); };
    DistParams d;
    d.on     = R (id ("on").toRawUTF8()).b();
    d.type   = R (id ("type").toRawUTF8()).i();
    d.gain   = dbToGain (R (id ("drive").toRawUTF8())() * 42.0f);
    d.shape  = R (id ("shape").toRawUTF8())();
    d.bias   = R (id ("bias").toRawUTF8())();
    d.tone   = R (id ("tone").toRawUTF8())();
    d.mix    = R (id ("mix").toRawUTF8())();
    d.outGain = dbToGain (R (id ("out").toRawUTF8())());
    return d;
}

void FxChain::processDist (float* L, float* Rr, int n)
{
    const auto a = readDist ("da_"), b = readDist ("db_");
    const int os = std::clamp (R ("d_os").i(), 0, 2);
    const int lat = osLatency (os);

    if (os != lastOs)
    {
        lastOs = os;
        if (over2) over2->reset();
        if (over4) over4->reset();
        lowDelay.reset(); bypassDelay.reset();
        lowDelay.setDelay ((float) lat); bypassDelay.setDelay ((float) lat);
    }

    float* io[2] = { L, Rr };
    if (! a.on && ! b.on)
    {
        if (lat > 0)
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i) { bypassDelay.pushSample (c, io[c][i]); io[c][i] = bypassDelay.popSample (c); }
        return;
    }

    const float xover = R ("d_xover")();
    const bool split = xover > 20.5f;
    if (split) lr.setCutoffFrequency (xover);
    for (int c = 0; c < 2; ++c)
    {
        float* hi = hiBuf.getWritePointer (c);
        float* lo = loBuf.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            if (split) { float l, h; lr.processSample (c, io[c][i], l, h); lo[i] = l; hi[i] = h; }
            else       { hi[i] = io[c][i]; lo[i] = 0.0f; }
        }
    }

    juce::dsp::AudioBlock<float> full (hiBuf);
    auto sub = full.getSubBlock (0, (size_t) n);
    if (os == 0)
    {
        slotA.process (sub, a, (float) fs);
        slotB.process (sub, b, (float) fs);
    }
    else
    {
        auto& o = (os == 1) ? *over2 : *over4;
        auto up = o.processSamplesUp (sub);
        const float rate = (float) fs * (os == 1 ? 2.0f : 4.0f);
        slotA.process (up, a, rate);
        slotB.process (up, b, rate);
        o.processSamplesDown (sub);
    }

    const float rdc = 1.0f - kTwoPi * 7.0f / (float) fs;
    for (int c = 0; c < 2; ++c)
    {
        const float* hi = hiBuf.getReadPointer (c);
        float* lo = loBuf.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            float low = lo[i];
            if (split && lat > 0) { lowDelay.pushSample (c, low); low = lowDelay.popSample (c); }
            const float x = hi[i] + low;
            const float y = x - dcX[c] + rdc * dcY[c];
            dcX[c] = x; dcY[c] = y;
            io[c][i] = y;
        }
    }
}

void FxChain::processCrusher (float* L, float* Rr, int n)
{
    if (! R ("bc_on").b()) return;
    const float bits = R ("bc_bits")(), rate = R ("bc_rate")(), jit = R ("bc_jitter")(), mix = R ("bc_mix")();
    const float factor = 1.0f + rate * 63.0f, levels = std::pow (2.0f, bits - 1.0f);
    float* io[2] = { L, Rr };
    for (int i = 0; i < n; ++i)
    {
        crCount += 1.0f;
        if (crCount >= crThr)
        {
            crCount -= crThr;
            crHeld[0] = io[0][i]; crHeld[1] = io[1][i];
            crThr = std::max (1.0f, factor * (1.0f + jit * rng.next() * 0.9f));
        }
        for (int c = 0; c < 2; ++c)
        {
            const float q = std::round (crHeld[c] * levels) / levels;
            io[c][i] = io[c][i] * (1.0f - mix) + q * mix;
        }
    }
}

void FxChain::processModFx (float* L, float* Rr, int n)
{
    const int type = R ("mfx_type").i();
    if (type == 0) { lastMfx = 0; return; }
    if (type != lastMfx) { chorus.reset(); phaser.reset(); lastMfx = type; }
    const float rate = R ("mfx_rate")(), depth = R ("mfx_depth")(), fb = R ("mfx_fb")(), mix = R ("mfx_mix")();
    float* chans[2] = { L, Rr };
    juce::dsp::AudioBlock<float> blk (chans, 2, (size_t) n);
    juce::dsp::ProcessContextReplacing<float> ctx (blk);

    if (type == 3)
    {
        phaser.setRate (rate); phaser.setDepth (depth); phaser.setCentreFrequency (350.0f);
        phaser.setFeedback (fb); phaser.setMix (mix);
        phaser.process (ctx);
    }
    else
    {
        chorus.setRate (rate); chorus.setDepth (depth); chorus.setMix (mix);
        chorus.setCentreDelay (type == 1 ? 7.0f : 2.0f);
        chorus.setFeedback (type == 1 ? fb * 0.5f : fb);
        chorus.process (ctx);
    }
}

void FxChain::processEq (float* L, float* Rr, int n)
{
    if (! R ("eq_on").b()) return;
    const float v[11] = { R ("eq_lc")(), R ("eq_ls_f")(), R ("eq_ls_g")(), R ("eq_p1_f")(), R ("eq_p1_g")(), R ("eq_p1_q")(),
                          R ("eq_p2_f")(), R ("eq_p2_g")(), R ("eq_p2_q")(), R ("eq_hs_f")(), R ("eq_hs_g")() };
    bool changed = ! eqInit;
    for (int i = 0; i < 11; ++i) if (v[i] != eqLast[i]) changed = true;
    if (changed)
    {
        for (int i = 0; i < 11; ++i) eqLast[i] = v[i];
        eqInit = true;
        Biquad t[5];
        if (v[0] > 20.5f) t[0].highpass (fs, v[0]);
        if (std::abs (v[2]) > 0.01f) t[1].lowShelf (fs, v[1], v[2]);
        if (std::abs (v[4]) > 0.01f) t[2].peak (fs, v[3], v[5], v[4]);
        if (std::abs (v[7]) > 0.01f) t[3].peak (fs, v[6], v[8], v[7]);
        if (std::abs (v[10]) > 0.01f) t[4].highShelf (fs, v[9], v[10]);
        for (int b = 0; b < 5; ++b)
            for (int c = 0; c < 2; ++c)
            { auto& d = eq[b][c]; d.b0 = t[b].b0; d.b1 = t[b].b1; d.b2 = t[b].b2; d.a1 = t[b].a1; d.a2 = t[b].a2; }
    }
    float* io[2] = { L, Rr };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            float x = io[c][i];
            for (int b = 0; b < 5; ++b) x = eq[b][c].process (x);
            io[c][i] = x;
        }
}

void FxChain::processOutput (float* L, float* Rr, int n)
{
    const float width = R ("width")(), mb = R ("mono_below")();
    masterGain.setTargetValue (dbToGain (R ("master_db")()));
    if (mb != lastMonoBelow)
    {
        lastMonoBelow = mb;
        if (mb > 20.5f) sideHp[0].highpass (fs, mb);
    }
    const bool mono = mb > 20.5f;
    for (int i = 0; i < n; ++i)
    {
        const float m = 0.5f * (L[i] + Rr[i]);
        float s = 0.5f * (L[i] - Rr[i]) * width;
        if (mono) s = sideHp[0].process (s);
        const float g = masterGain.getNextValue();
        L[i] = (m + s) * g;
        Rr[i] = (m - s) * g;
    }
}

void FxChain::processClipper (float* L, float* Rr, int n)
{
    if (! R ("clip_on").b()) return;
    const int type = R ("clip_type").i();
    const float drive = dbToGain (R ("clip_drive")()), ceil = dbToGain (R ("clip_ceil")());
    float* io[2] = { L, Rr };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            const float x = io[c][i] * drive;
            float y;
            if (type == 0)      y = fastTanh (x);
            else if (type == 1) y = std::clamp (x, -1.0f, 1.0f);
            else { const float xc = std::clamp (x, -1.5f, 1.5f); y = std::clamp (xc - 0.148148f * xc * xc * xc, -1.0f, 1.0f); }
            io[c][i] = y * ceil;
        }
}
} // namespace greco
