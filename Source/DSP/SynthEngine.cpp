#include "SynthEngine.h"

namespace greco
{
using namespace dsp;

SynthEngine::SynthEngine (APVTS& a) : apvts (a)
{
    auto R = [&] (const juce::String& id) { return makeRef (apvts, id); };
    r.mode = R ("mode"); r.glide = R ("glide"); r.glideMode = R ("glide_mode"); r.bendRange = R ("bend_range");
    r.tuneSemi = R ("tune_semi"); r.tuneFine = R ("tune_fine"); r.scale = R ("scale"); r.root = R ("root");
    r.uniVoices = R ("uni_voices"); r.uniDetune = R ("uni_detune"); r.uniSpread = R ("uni_spread");
    r.uniCenter = R ("uni_center"); r.uniRand = R ("uni_rand"); r.uniDrift = R ("uni_drift");
    for (int n = 0; n < 2; ++n)
    {
        auto p = juce::String ("o") + juce::String (n + 1) + "_";
        auto& o = r.osc[n];
        o.wave = R (p + "wave"); o.oct = R (p + "oct"); o.semi = R (p + "semi"); o.fine = R (p + "fine");
        o.level = R (p + "level"); o.pwm = R (p + "pwm"); o.phase = R (p + "phase"); o.uni = R (p + "uni");
        auto l = juce::String ("lfo") + juce::String (n + 1) + "_";
        r.lfo[n] = { R (l + "shape"), R (l + "dest"), R (l + "rate"), R (l + "depth"), R (l + "retrig") };
    }
    r.fmAmt = R ("fm_amt"); r.subWave = R ("sub_wave"); r.subOct = R ("sub_oct"); r.subLevel = R ("sub_level");
    r.noiseLevel = R ("noise_level"); r.clickLevel = R ("click_level"); r.clickTone = R ("click_tone");
    r.clickDecay = R ("click_decay"); r.penvAmt = R ("penv_amt"); r.penvDecay = R ("penv_decay");
    r.aAtt = R ("a_att"); r.aDec = R ("a_dec"); r.aSus = R ("a_sus"); r.aRel = R ("a_rel");
    r.fType = R ("f_type"); r.fCut = R ("f_cut"); r.fRes = R ("f_res"); r.fDrive = R ("f_drive");
    r.fKey = R ("f_key"); r.fEnv = R ("f_env"); r.fAtt = R ("f_att"); r.fDec = R ("f_dec");
    r.fSus = R ("f_sus"); r.fRel = R ("f_rel"); r.velAmp = R ("vel_amp"); r.velCut = R ("vel_cut");
    r.mpeOn = R ("mpe_on"); r.mpeRange = R ("mpe_range"); r.mpePressCut = R ("mpe_press_cut");
    r.mpeSlideDrive = R ("mpe_slide_drive");
    int seed = 1;
    for (auto& v : voices) v.rng.seed (0x9E3779B9u * (uint32_t) seed++);
    globalRng.seed (0xC0FFEEu);
}

void SynthEngine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    for (auto& v : voices) { v.ampEnv.setSampleRate (fs); v.fltEnv.setSampleRate (fs); }
    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices) { v.active = false; v.gate = false; v.ampEnv.reset(); v.fltEnv.reset(); v.filter.reset(); }
    heldStack.clear(); sustained.clear(); sustainPedal = false;
    for (int c = 0; c < 16; ++c) { bend[c] = pressure[c] = slide[c] = 0.0f; }
    lastNote = -1.0f;
}

int SynthEngine::snapNote (int note) const
{
    int count = 0;
    const int* iv = scaleIntervals (r.scale.i(), count);
    if (iv == nullptr) return note;
    const int root = r.root.i();
    auto inScale = [&] (int n) {
        const int rel = ((n - root) % 12 + 12) % 12;
        for (int i = 0; i < count; ++i) if (iv[i] == rel) return true;
        return false;
    };
    for (int d = 0; d < 7; ++d)
    {
        if (inScale (note - d)) return std::clamp (note - d, 0, 127);
        if (inScale (note + d)) return std::clamp (note + d, 0, 127);
    }
    return note;
}

SynthEngine::Voice* SynthEngine::allocateVoice()
{
    for (auto& v : voices) if (! v.active) return &v;
    Voice* best = nullptr;
    for (auto& v : voices)                                   // steal oldest releasing voice first
        if (! v.gate && (best == nullptr || v.age < best->age)) best = &v;
    if (best != nullptr) return best;
    best = &voices[0];
    for (auto& v : voices) if (v.age < best->age) best = &v;
    return best;
}

void SynthEngine::startVoice (Voice& v, int note, int ch, float vel, bool retrigger, bool glideAllowed)
{
    const float target = (float) note;
    const float glideMs = r.glide();
    const bool wasActive = v.active;
    const float from = wasActive ? v.curNote : (lastNote >= 0.0f ? lastNote : target);

    v.channel = ch; v.note = note; v.velocity = vel; v.gate = true; v.age = ++ageCounter;
    v.targetNote = target;
    if (glideMs > 0.5f && glideAllowed && lastNote >= 0.0f)
    {
        v.curNote = from;
        v.glideLeft = std::max (1, (int) (glideMs * 0.001 * fs));
        v.glideStep = (target - from) / (float) v.glideLeft;
    }
    else { v.curNote = target; v.glideLeft = 0; v.glideStep = 0.0f; }

    if (retrigger || ! wasActive)
    {
        if (! wasActive) { v.filter.reset(); }
        const int u1 = r.osc[0].uni.b() ? r.uniVoices.i() : 1;
        const int u2 = r.osc[1].uni.b() ? r.uniVoices.i() : 1;
        const float rnd = r.uniRand();
        for (int u = 0; u < kMaxUni; ++u)
        {
            v.phase1[u] = r.osc[0].phase() + (u1 > 1 ? v.rng.next01() * rnd : 0.0f);
            v.phase2[u] = r.osc[1].phase() + (u2 > 1 ? v.rng.next01() * rnd : 0.0f);
            v.phase1[u] -= std::floor (v.phase1[u]);
            v.phase2[u] -= std::floor (v.phase2[u]);
        }
        v.subPhase = 0.0f;
        v.ampEnv.noteOn(); v.fltEnv.noteOn();
        v.pitchEnv = 1.0f; v.clickEnv = 1.0f;
        for (int k = 0; k < 2; ++k)
        {
            v.lfo[k].phase = r.lfo[k].retrig.b() ? 0.0f : globalLfoPhase[k];
            v.lfo[k].snh = v.rng.next();
        }
    }
    v.active = true;
    lastNote = target;
    displayNote.store (target);
}

void SynthEngine::noteOn (int ch, int rawNote, float vel)
{
    const int note = snapNote (rawNote);
    snapMap[ch][rawNote] = note;
    const bool mpe = r.mpeOn.b();
    const int mode = mpe ? 2 : r.mode.i();
    const bool glideAlways = r.glideMode.i() == 0;

    if (mode == 2)
    {
        Voice* v = allocateVoice();
        startVoice (*v, note, ch, vel, true, glideAlways);
        return;
    }
    const bool overlapping = ! heldStack.empty();
    heldStack.erase (std::remove_if (heldStack.begin(), heldStack.end(), [&] (const Held& h) { return h.note == note; }), heldStack.end());
    heldStack.push_back ({ note, vel, ch });
    const bool legatoPlay = (mode == 1) && overlapping && voices[0].active;
    startVoice (voices[0], note, ch, vel, ! legatoPlay, glideAlways || legatoPlay);
}

void SynthEngine::noteOff (int ch, int rawNote)
{
    const int note = snapMap[ch][rawNote];
    if (sustainPedal) { sustained.emplace_back (ch, rawNote); return; }

    const bool mpe = r.mpeOn.b();
    const int mode = mpe ? 2 : r.mode.i();
    if (mode == 2)
    {
        for (auto& v : voices)
            if (v.active && v.gate && v.note == note && v.channel == ch)
            {
                v.gate = false; v.ampEnv.noteOff(); v.fltEnv.noteOff();
            }
        return;
    }
    heldStack.erase (std::remove_if (heldStack.begin(), heldStack.end(), [&] (const Held& h) { return h.note == note; }), heldStack.end());
    auto& v = voices[0];
    if (! heldStack.empty())
    {
        const auto h = heldStack.back();
        if (v.note != h.note) startVoice (v, h.note, h.ch, h.vel, mode == 0, true);
    }
    else if (v.active)
    {
        v.gate = false; v.ampEnv.noteOff(); v.fltEnv.noteOff();
    }
}

void SynthEngine::allNotesOff()
{
    heldStack.clear(); sustained.clear();
    for (auto& v : voices) if (v.active) { v.gate = false; v.ampEnv.noteOff(); v.fltEnv.noteOff(); }
}

void SynthEngine::handleMessage (const juce::MidiMessage& m)
{
    const bool mpe = r.mpeOn.b();
    const int ch = m.getChannel() - 1;
    const int idx = mpe ? ch : 0;

    if (m.isNoteOn())            noteOn (ch, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())      noteOff (ch, m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) allNotesOff();
    else if (m.isPitchWheel())   bend[idx] = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isChannelPressure()) pressure[idx] = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), val = m.getControllerValue();
        if (cc == 74) slide[idx] = (float) val / 127.0f;
        else if (cc == 64)
        {
            const bool down = val >= 64;
            if (sustainPedal && ! down)
            {
                sustainPedal = false;
                auto pending = sustained; sustained.clear();
                for (auto& p : pending) noteOff (p.first, p.second);
            }
            sustainPedal = down;
        }
    }
}

float SynthEngine::bendSemis (const Voice& v) const
{
    if (r.mpeOn.b())
    {
        const float master = bend[0] * (float) r.bendRange.i();
        const float per = v.channel > 0 ? bend[v.channel] * (float) r.mpeRange.i() : 0.0f;
        return master + per;
    }
    return bend[0] * (float) r.bendRange.i();
}

void SynthEngine::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : buffer.getWritePointer (0);
    int pos = 0;
    for (const auto meta : midi)
    {
        const int ev = std::clamp (meta.samplePosition, 0, n);
        if (ev > pos) { renderChunk (L + pos, R + pos, ev - pos); pos = ev; }
        handleMessage (meta.getMessage());
    }
    if (pos < n) renderChunk (L + pos, R + pos, n - pos);
}

void SynthEngine::renderChunk (float* L, float* R, int n)
{
    for (auto& v : voices)
        if (v.active) renderVoice (v, L, R, n);
    for (int k = 0; k < 2; ++k)
    {
        globalLfoPhase[k] += r.lfo[k].rate() * (float) n / (float) fs;
        globalLfoPhase[k] -= std::floor (globalLfoPhase[k]);
    }
}

void SynthEngine::renderVoice (Voice& v, float* outL, float* outR, int n)
{
    const float sr = (float) fs;
    const int mono = r.mpeOn.b() ? 2 : r.mode.i();
    (void) mono;

    // --- block-constant settings --------------------------------------------
    v.ampEnv.set (r.aAtt(), r.aDec(), r.aSus(), r.aRel());
    v.fltEnv.set (r.fAtt(), r.fDec(), r.fSus(), r.fRel());
    const float pitchCoefPerSample = std::exp (-6.9f / std::max (8.0f, r.penvDecay() * 0.001f * sr));
    const int wave[2] = { r.osc[0].wave.i(), r.osc[1].wave.i() };
    const float level[2] = { r.osc[0].level(), r.osc[1].level() };
    const int U[2] = { r.osc[0].uni.b() ? std::clamp (r.uniVoices.i(), 1, kMaxUni) : 1,
                       r.osc[1].uni.b() ? std::clamp (r.uniVoices.i(), 1, kMaxUni) : 1 };
    const float uniDetune = r.uniDetune(), uniSpread = r.uniSpread(), uniCenter = r.uniCenter(), uniDrift = r.uniDrift();
    const float fm = r.fmAmt(), subLevel = r.subLevel(), noiseLevel = r.noiseLevel(), clickLevel = r.clickLevel();
    const int subWave = r.subWave.i(), subOct = r.subOct.i() + 1;
    const float clickCoef = 1.0f - std::exp (-kTwoPi * r.clickTone() / sr);
    const float clickDecayCoef = std::exp (-6.9f / std::max (8.0f, r.clickDecay() * 0.001f * sr));
    const float velGain = 1.0f - r.velAmp() * (1.0f - v.velocity);
    const float outScale = 0.9f;

    int pos = 0;
    while (pos < n)
    {
        const int len = std::min (kTick, n - pos);

        // --- glide -----------------------------------------------------------
        if (v.glideLeft > 0)
        {
            const int s = std::min (len, v.glideLeft);
            v.curNote += v.glideStep * (float) s;
            v.glideLeft -= s;
            if (v.glideLeft <= 0) v.curNote = v.targetNote;
        }

        // --- LFOs --------------------------------------------------------------
        float mPitch = 0, mCut = 0, mRes = 0, mAmp = 1.0f, mPwm = 0, mDet = 0, mFm = 0, mFine2 = 0, mDrive = 0;
        for (int k = 0; k < 2; ++k)
        {
            const float val = v.lfo[k].value (r.lfo[k].shape.i()) * r.lfo[k].depth();
            switch (r.lfo[k].dest.i())
            {
                case 1: mPitch += val * 12.0f; break;
                case 2: mCut += val * 4.0f; break;
                case 3: mRes += val * 0.5f; break;
                case 4: mAmp *= 1.0f - r.lfo[k].depth() * 0.5f * (1.0f - v.lfo[k].value (r.lfo[k].shape.i())); break;
                case 5: mPwm += val * 0.4f; break;
                case 6: mDet += val * 50.0f; break;
                case 7: mFm += val; break;
                case 8: mFine2 += val * 50.0f; break;
                case 9: mDrive += val; break;
                default: break;
            }
            v.lfo[k].advance (r.lfo[k].rate() * (float) len / sr, v.rng);
        }

        // --- envelopes ---------------------------------------------------------
        float fenv = 0.0f;
        for (int i = 0; i < len; ++i) fenv = v.fltEnv.tick();
        const float penv = v.pitchEnv;
        v.pitchEnv *= std::pow (pitchCoefPerSample, (float) len);

        // --- MPE ---------------------------------------------------------------
        const bool mpe = r.mpeOn.b();
        const int ci = mpe ? v.channel : 0;
        const float press = pressure[ci], sld = slide[ci];

        // --- pitch ---------------------------------------------------------------
        const float baseNote = v.curNote + r.tuneSemi() + r.tuneFine() * 0.01f + bendSemis (v)
                               + r.penvAmt() * penv + mPitch;
        float dt[2][kMaxUni], gL[2][kMaxUni], gR[2][kMaxUni];
        for (int o = 0; o < 2; ++o)
        {
            const float oscNote = baseNote + (float) (r.osc[o].oct.i() * 12 + r.osc[o].semi.i())
                                  + (r.osc[o].fine() + (o == 1 ? mFine2 : 0.0f)) * 0.01f;
            const float freq = std::clamp (midiToHz (oscNote), 0.5f, sr * 0.45f);
            const int Uo = U[o];
            float sumSq = 0.0f, w[kMaxUni], pan[kMaxUni];
            for (int u = 0; u < Uo; ++u)
            {
                const float nrm = Uo > 1 ? (2.0f * (float) u / (float) (Uo - 1)) - 1.0f : 0.0f;
                float drift = (o == 0 ? v.driftA[u] : v.driftB[u]);
                drift += (v.rng.next() - drift) * 0.002f;
                (o == 0 ? v.driftA[u] : v.driftB[u]) = drift;
                const float cents = (uniDetune + mDet) * nrm + uniDrift * 12.0f * drift;
                dt[o][u] = std::clamp (freq * std::exp2 (cents / 1200.0f) / sr, 1.0e-6f, 0.45f);
                w[u] = 1.0f - uniCenter * 0.9f * std::abs (nrm);
                pan[u] = nrm * uniSpread;
                sumSq += w[u] * w[u];
            }
            const float norm = level[o] / std::sqrt (std::max (sumSq, 1.0e-6f));
            for (int u = 0; u < Uo; ++u)
            {
                const float a = (pan[u] + 1.0f) * kPi * 0.25f;
                gL[o][u] = w[u] * norm * std::cos (a);
                gR[o][u] = w[u] * norm * std::sin (a);
            }
        }
        const float pw1 = std::clamp (r.osc[0].pwm() + mPwm, 0.05f, 0.95f);
        const float pw2 = std::clamp (r.osc[1].pwm() + mPwm, 0.05f, 0.95f);
        const float fmAmt = std::clamp (fm + mFm, 0.0f, 1.0f) * 0.75f;
        const float subFreq = std::clamp (midiToHz (baseNote - 12.0f * (float) subOct), 0.5f, sr * 0.45f);
        const float subDt = subFreq / sr;

        // --- filter ----------------------------------------------------------------
        const float velCut = (v.velocity - 1.0f) * r.velCut() * 4.0f;
        const float cutOct = r.fEnv() * 7.0f * fenv + r.fKey() * (v.curNote - 60.0f) / 12.0f + mCut + velCut
                             + press * r.mpePressCut() * 4.0f;
        const float cutHz = r.fCut() * std::exp2 (cutOct);
        const float res = std::clamp (r.fRes() + mRes, 0.0f, 1.0f);
        const float drive = std::clamp (r.fDrive() + mDrive + sld * r.mpeSlideDrive(), 0.0f, 1.0f);
        v.filter.setup (r.fType.i(), cutHz, res, drive, sr);

        // --- audio ---------------------------------------------------------------
        for (int i = 0; i < len; ++i)
        {
            float sL = 0.0f, sR = 0.0f, s1u[kMaxUni] = {};

            if (level[0] > 0.0f || fmAmt > 0.0f)
                for (int u = 0; u < U[0]; ++u)
                {
                    float p = v.phase1[u];
                    const float s = oscWave (wave[0], p, dt[0][u], pw1);
                    s1u[u] = s;
                    sL += s * gL[0][u]; sR += s * gR[0][u];
                    p += dt[0][u]; if (p >= 1.0f) p -= 1.0f;
                    v.phase1[u] = p;
                }
            if (level[1] > 0.0f)
                for (int u = 0; u < U[1]; ++u)
                {
                    float p = v.phase2[u];
                    float pp = p;
                    if (fmAmt > 0.0f) { pp += fmAmt * s1u[std::min (u, U[0] - 1)]; pp -= std::floor (pp); }
                    const float s = oscWave (wave[1], pp, dt[1][u], pw2);
                    sL += s * gL[1][u]; sR += s * gR[1][u];
                    p += dt[1][u]; if (p >= 1.0f) p -= 1.0f;
                    v.phase2[u] = p;
                }
            if (subLevel > 0.0f)
            {
                float s;
                if (subWave == 0)      s = std::sin (kTwoPi * v.subPhase);
                else if (subWave == 1) s = 4.0f * std::abs (v.subPhase - 0.5f) - 1.0f;
                else                   s = (v.subPhase < 0.5f ? 1.0f : -1.0f) + polyBlep (v.subPhase, subDt)
                                           - polyBlep (std::fmod (v.subPhase + 0.5f, 1.0f), subDt);
                sL += s * subLevel; sR += s * subLevel;
                v.subPhase += subDt; if (v.subPhase >= 1.0f) v.subPhase -= 1.0f;
            }
            if (noiseLevel > 0.0f)
            {
                const float nz = v.rng.next() * noiseLevel * 0.5f;
                sL += nz; sR += nz;
            }

            v.filter.process (sL, sR);

            const float env = v.ampEnv.tick();
            const float g = env * velGain * mAmp * outScale;
            float oL = sL * g, oR = sR * g;

            if (clickLevel > 0.0f && v.clickEnv > 1.0e-4f)
            {
                v.clickLp += (v.rng.next() - v.clickLp) * clickCoef;
                const float c = v.clickLp * v.clickEnv * clickLevel * velGain * outScale;
                oL += c; oR += c;
                v.clickEnv *= clickDecayCoef;
            }
            outL[pos + i] += oL;
            outR[pos + i] += oR;
        }
        pos += len;
    }
    if (v.ampEnv.isIdle()) { v.active = false; v.gate = false; }
}
} // namespace greco
