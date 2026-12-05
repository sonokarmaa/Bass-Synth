#include "PluginEditor.h"

using namespace greco::theme;

GrecoBassEditor::GrecoBassEditor (GrecoBassAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), vis (p),
      sound (p.apvts), mod (p.apvts), fx (p.apvts), master (p.apvts), presetPage (p.presets)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (content);
    content.painter = [this] (juce::Graphics& g) { paintContent (g); };

    content.addAndMakeVisible (vis);
    buildSound(); buildMod(); buildFx(); buildMaster();
    pages[0] = &sound; pages[1] = &mod; pages[2] = &fx; pages[3] = &master; pages[4] = &presetPage;
    for (auto* pg : pages) content.addChildComponent (*pg);

    const char* names[] = { "SOUND", "MOD", "FX", "MASTER", "PRESETS" };
    for (int i = 0; i < 5; ++i)
    {
        tabs[i].setButtonText (names[i]);
        tabs[i].setClickingTogglesState (true);
        tabs[i].setRadioGroupId (101);
        tabs[i].onClick = [this, i] { showPage (i); };
        content.addAndMakeVisible (tabs[i]);
    }
    for (auto* b : { &bPrev, &bNext, &bPreset, &bSave, &bRandom, &bInit }) content.addAndMakeVisible (*b);
    bPrev.onClick = [this] { proc.presets.loadPrevious(); };
    bNext.onClick = [this] { proc.presets.loadNext(); };
    bPreset.onClick = [this] { showPresetMenu(); };
    bSave.onClick = [this] { PresetPage::askSaveDialog (proc.presets, this); };
    bRandom.onClick = [this] { proc.presets.randomize(); };
    bInit.onClick = [this] { proc.presets.initPreset(); };

    tabs[0].setToggleState (true, juce::dontSendNotification);
    showPage (0);
    changeListenerCallback (nullptr);
    proc.presets.addChangeListener (this);

    setResizable (true, true);
    setResizeLimits (840, 518, 1680, 1035);
    getConstrainer()->setFixedAspectRatio ((double) kW / (double) kH);
    setSize (kW, kH);
    startTimerHz (30);
}

GrecoBassEditor::~GrecoBassEditor()
{
    proc.presets.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void GrecoBassEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    auto cat = proc.presets.getCurrentCategory(), name = proc.presets.getCurrentName();
    bPreset.setButtonText (cat == name || cat == "Init" ? name : cat + "  /  " + name);
}

void GrecoBassEditor::showPage (int index)
{
    for (int i = 0; i < 5; ++i) pages[i]->setVisible (i == index);
    tabs[index].setToggleState (true, juce::dontSendNotification);
}

void GrecoBassEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& all = proc.presets.all();
    const int cur = proc.presets.getCurrentIndex();
    for (auto& cat : proc.presets.getCategories())
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].category == cat)
                sub.addItem ((int) i + 1, all[i].name + (all[i].factory ? "" : "  (user)"), true, (int) i == cur);
        menu.addSubMenu (cat, sub);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&bPreset).withMinimumWidth (bPreset.getWidth()),
                        [this] (int id) { if (id > 0) proc.presets.load (id - 1); });
}

void GrecoBassEditor::timerCallback()
{
    for (int c = 0; c < 2; ++c)
    {
        const float v = (c == 0 ? proc.meterL : proc.meterR).exchange (0.0f);
        meterDisp[c] = std::max (v, meterDisp[c] * 0.86f);
    }
    const float n = proc.getDisplayNote();
    noteText = n < 0.0f ? "--" : greco::noteName ((int) std::lround (n)) + "  " + juce::String (greco::dsp::midiToHz (n), 1) + " Hz";
    content.repaint (juce::Rectangle<int> (kW - 250, 0, 250, 62));
}

void GrecoBassEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, kW, kH);

    bPrev.setBounds (340, 17, 30, 28);
    bPreset.setBounds (374, 17, 250, 28);
    bNext.setBounds (628, 17, 30, 28);
    bSave.setBounds (668, 17, 56, 28);
    bRandom.setBounds (728, 17, 70, 28);
    bInit.setBounds (802, 17, 46, 28);

    vis.setBounds (10, 68, kW - 20, 138);
    int x = 10;
    for (auto& t : tabs) { t.setBounds (x, 214, 100, 28); x += 104; }
    for (auto* pg : pages) pg->setBounds (10, 250, kW - 20, kH - 258);
}

void GrecoBassEditor::paintContent (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgLight, 0, 0, bg, 0, (float) kH, false));
    g.fillAll();

    // header plate
    juce::Rectangle<float> hdr (0, 0, (float) kW, 62.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3d43), 0, 0, juce::Colour (0xff1c1d20), 0, 62.0f, false));
    g.fillRect (hdr);
    g.setColour (juce::Colours::black); g.drawHorizontalLine (61, 0.0f, (float) kW);
    g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawHorizontalLine (0, 0.0f, (float) kW);

    // screws
    for (float sx : { 12.0f, (float) kW - 12.0f })
        for (float sy : { 12.0f, 50.0f })
        {
            g.setColour (juce::Colour (0xff0e0f10)); g.fillEllipse (sx - 4, sy - 4, 8, 8);
            g.setColour (juce::Colour (0xff6a6e77)); g.drawEllipse (sx - 4, sy - 4, 8, 8, 1.0f);
            g.drawLine (sx - 2.5f, sy + 2.5f, sx + 2.5f, sy - 2.5f, 1.0f);
        }

    // logo
    g.setColour (text);
    g.setFont (font (30.0f, true));
    g.drawText ("GRECO", 34, 8, 140, 34, juce::Justification::centredLeft);
    g.setColour (accent);
    g.drawText ("BASS", 128, 8, 110, 34, juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (font (9.5f, true));
    g.drawText ("808  /  REESE  /  SUB SYNTH", 36, 40, 220, 12, juce::Justification::centredLeft);
    g.drawText ("GRECOPLUGIN", 254, 40, 90, 12, juce::Justification::centredLeft);

    // note display
    g.setColour (juce::Colour (0xff0b0c0e));
    g.fillRoundedRectangle ((float) kW - 232.0f, 12.0f, 120.0f, 38.0f, 5.0f);
    g.setColour (border); g.drawRoundedRectangle ((float) kW - 232.0f, 12.0f, 120.0f, 38.0f, 5.0f, 1.0f);
    g.setColour (accent); g.setFont (font (15.0f, true));
    g.drawText (noteText.isEmpty() ? "--" : noteText, kW - 232, 12, 120, 38, juce::Justification::centred);

    // meters
    for (int c = 0; c < 2; ++c)
    {
        const float x = (float) kW - 96.0f + (float) c * 16.0f;
        g.setColour (juce::Colour (0xff0b0c0e)); g.fillRoundedRectangle (x, 12.0f, 10.0f, 38.0f, 2.0f);
        const float lvl = juce::jlimit (0.0f, 1.0f, (greco::dsp::gainToDb (meterDisp[c]) + 48.0f) / 48.0f);
        g.setColour (meterDisp[c] > 0.99f ? juce::Colours::red : accent);
        g.fillRoundedRectangle (x + 1.5f, 12.0f + 38.0f * (1.0f - lvl), 7.0f, 38.0f * lvl, 1.5f);
    }
}

// ============================================================================ pages
void GrecoBassEditor::buildSound()
{
    auto& o1 = sound.add ("Oscillator 1");
    o1.combo ("o1_wave", "Wave"); o1.knob ("o1_oct", "Octave"); o1.knob ("o1_semi", "Semi"); o1.knob ("o1_fine", "Fine");
    o1.knob ("o1_level", "Level"); o1.knob ("o1_pwm", "PWM"); o1.knob ("o1_phase", "Phase"); o1.toggle ("o1_uni", "Unison");

    auto& sub = sound.add ("Sub / Noise");
    sub.combo ("sub_wave", "Sub Wave"); sub.combo ("sub_oct", "Sub Oct"); sub.knob ("sub_level", "Sub Lvl"); sub.knob ("noise_level", "Noise");

    auto& ck = sound.add ("Click");
    ck.knob ("click_level", "Level"); ck.knob ("click_tone", "Tone"); ck.knob ("click_decay", "Decay");

    auto& o2 = sound.add ("Oscillator 2");
    o2.combo ("o2_wave", "Wave"); o2.knob ("o2_oct", "Octave"); o2.knob ("o2_semi", "Semi"); o2.knob ("o2_fine", "Fine");
    o2.knob ("o2_level", "Level"); o2.knob ("o2_pwm", "PWM"); o2.knob ("o2_phase", "Phase"); o2.toggle ("o2_uni", "Unison");
    o2.knob ("fm_amt", "FM 1>2");

    auto& pe = sound.add ("808 Pitch Env");
    pe.knob ("penv_amt", "Amount"); pe.knob ("penv_decay", "Decay");

    auto& vel = sound.add ("Velocity");
    vel.knob ("vel_amp", "To Amp"); vel.knob ("vel_cut", "To Cutoff");

    auto& f = sound.add ("Filter");
    f.combo ("f_type", "Type"); f.knob ("f_cut", "Cutoff"); f.knob ("f_res", "Reso"); f.knob ("f_drive", "Drive");
    f.knob ("f_key", "Key Trk"); f.knob ("f_env", "Env Amt");

    auto& fe = sound.add ("Filter Env");
    fe.knob ("f_att", "Attack"); fe.knob ("f_dec", "Decay"); fe.knob ("f_sus", "Sustain"); fe.knob ("f_rel", "Release");

    auto& ae = sound.add ("Amp Env");
    ae.knob ("a_att", "Attack"); ae.knob ("a_dec", "Decay"); ae.knob ("a_sus", "Sustain"); ae.knob ("a_rel", "Release");
}

void GrecoBassEditor::buildMod()
{
    auto& v = mod.add ("Voice / Pitch");
    v.combo ("mode", "Mode"); v.knob ("glide", "Glide"); v.combo ("glide_mode", "Glide On"); v.knob ("bend_range", "Bend");
    v.knob ("tune_semi", "Tune St"); v.knob ("tune_fine", "Tune Ct"); v.combo ("scale", "Snap"); v.combo ("root", "Root");

    auto& u = mod.add ("Unison (Reese engine)");
    u.knob ("uni_voices", "Voices"); u.knob ("uni_detune", "Detune"); u.knob ("uni_spread", "Spread");
    u.knob ("uni_center", "Center"); u.knob ("uni_rand", "Phase Rnd"); u.knob ("uni_drift", "Drift");

    for (int n = 1; n <= 2; ++n)
    {
        auto p = juce::String ("lfo") + juce::String (n) + "_";
        auto& l = mod.add ("LFO " + juce::String (n));
        l.combo (p + "shape", "Shape"); l.combo (p + "dest", "Dest"); l.knob (p + "rate", "Rate"); l.knob (p + "depth", "Depth");
        l.toggle (p + "retrig", "Retrig");
    }
    auto& m = mod.add ("MPE");
    m.toggle ("mpe_on", "MPE On"); m.knob ("mpe_range", "Bend Rng"); m.knob ("mpe_press_cut", "Press>Cut"); m.knob ("mpe_slide_drive", "Slide>Drv");
}

void GrecoBassEditor::buildFx()
{
    for (auto pfx : { "da_", "db_" })
    {
        const juce::String p (pfx);
        auto& d = fx.add (p == "da_" ? "Distortion A" : "Distortion B");
        d.toggle (p + "on", "On"); d.combo (p + "type", "Type", 2); d.knob (p + "drive", "Drive"); d.knob (p + "shape", "Shape");
        d.knob (p + "bias", "Bias"); d.knob (p + "tone", "Tone"); d.knob (p + "mix", "Mix"); d.knob (p + "out", "Output");
        if (p == "da_")
        {
            auto& c = fx.add ("Bit Crusher");
            c.toggle ("bc_on", "On"); c.knob ("bc_bits", "Bits"); c.knob ("bc_rate", "Rate Red."); c.knob ("bc_jitter", "Jitter"); c.knob ("bc_mix", "Mix");
        }
    }
    auto& g = fx.add ("Dist Global");
    g.knob ("d_xover", "Low Keep"); g.combo ("d_os", "Oversmp");
    auto& m = fx.add ("Mod FX");
    m.combo ("mfx_type", "Type"); m.knob ("mfx_rate", "Rate"); m.knob ("mfx_depth", "Depth"); m.knob ("mfx_fb", "Feedback"); m.knob ("mfx_mix", "Mix");
}

void GrecoBassEditor::buildMaster()
{
    auto& c = master.add ("Compressor");
    c.toggle ("c_on", "On"); c.combo ("c_mode", "Mode"); c.knob ("c_thr", "Thresh"); c.knob ("c_ratio", "Ratio"); c.knob ("c_att", "Attack");
    c.knob ("c_rel", "Release"); c.knob ("c_knee", "Knee"); c.knob ("c_color", "Color"); c.knob ("c_makeup", "Makeup");
    c.knob ("c_mix", "Mix"); c.knob ("c_sc", "SC HPF");

    auto& l = master.add ("Limiter");
    l.toggle ("lim_on", "On"); l.knob ("lim_ceil", "Ceiling"); l.knob ("lim_rel", "Release");

    auto& e = master.add ("Equalizer");
    e.toggle ("eq_on", "On"); e.knob ("eq_lc", "Low Cut"); e.knob ("eq_ls_f", "LS Freq"); e.knob ("eq_ls_g", "LS Gain");
    e.knob ("eq_p1_f", "P1 Freq"); e.knob ("eq_p1_g", "P1 Gain"); e.knob ("eq_p1_q", "P1 Q");
    e.knob ("eq_p2_f", "P2 Freq"); e.knob ("eq_p2_g", "P2 Gain"); e.knob ("eq_p2_q", "P2 Q");
    e.knob ("eq_hs_f", "HS Freq"); e.knob ("eq_hs_g", "HS Gain");

    auto& k = master.add ("Clipper");
    k.toggle ("clip_on", "On"); k.combo ("clip_type", "Type"); k.knob ("clip_drive", "Drive"); k.knob ("clip_ceil", "Ceiling");

    auto& o = master.add ("Output");
    o.knob ("master_db", "Master"); o.knob ("width", "Width"); o.knob ("mono_below", "Mono Below");
}
