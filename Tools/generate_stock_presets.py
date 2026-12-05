#!/usr/bin/env python3
"""Generates .grecopreset files. Only parameters that differ from the plugin defaults need to be listed.
Usage: python3 Tools/generate_stock_presets.py            (writes into Presets/Stock/)
Add your own: append an entry to PRESETS (name, category, dict of param id -> value) and re-run.
Choice parameters take their index (see the name tables below)."""
import os, re, sys

WAVE = dict(sine=0, tri=1, saw=2, square=3)
MODE = dict(mono=0, legato=1, poly=2)
FTYPE = dict(lp24=0, lp12=1, bp=2, hp=3, notch=4)
DEST = dict(off=0, pitch=1, cutoff=2, reso=3, amp=4, pwm=5, detune=6, fm=7, osc2fine=8, drive=9)
SHAPE = dict(sine=0, tri=1, sawup=2, sawdown=3, square=4, sh=5)
DIST = dict(overdrive=0, softclip=1, hardclip=2, tube=3, tape=4, fuzz=5, foldback=6, sinefold=7, rectifier=8, cheby=9, diode=10, power=11)
MFX = dict(off=0, chorus=1, flanger=2, phaser=3)
COMP = dict(clean=0, opto=1, vca=2)
CLIP = dict(soft=0, hard=1, cubic=2)
OS = dict(off=0, x2=1, x4=2)

def reese_base(**kw):
    d = dict(mode=MODE['legato'], glide=45, glide_mode=1,
             o1_wave=WAVE['saw'], o1_level=0.75, o2_wave=WAVE['saw'], o2_level=0.75, o2_fine=11,
             uni_voices=3, uni_detune=14, uni_spread=0.65, uni_center=0.5, uni_rand=1.0, uni_drift=0.15,
             sub_wave=WAVE['sine'], sub_level=0.35, f_type=FTYPE['lp24'], f_cut=900, f_res=0.2, f_env=0.2, f_att=4, f_dec=550, f_sus=0.4,
             a_att=3, a_dec=500, a_sus=1.0, a_rel=240, vel_amp=0.4,
             mfx_type=MFX['chorus'], mfx_rate=0.45, mfx_depth=0.5, mfx_mix=0.3,
             c_on=1, c_mode=COMP['opto'], c_thr=-20, c_ratio=3, c_att=12, c_rel=180, c_color=0.2,
             eq_on=1, eq_lc=30, eq_hs_f=7000, eq_hs_g=-2, lim_on=1, mono_below=120, width=1.1, master_db=-3)
    d.update(kw); return d

def b808(**kw):
    d = dict(mode=MODE['mono'], o1_wave=WAVE['sine'], o1_level=0.9, o1_uni=0, o2_level=0.0,
             penv_amt=14, penv_decay=45, a_att=0.5, a_dec=1400, a_sus=0.0, a_rel=140, vel_amp=0.5,
             f_type=FTYPE['lp24'], f_cut=9000, f_res=0.05, click_level=0.2, click_tone=2500, click_decay=4,
             d_xover=90, c_on=0, eq_on=1, eq_lc=24, lim_on=1, master_db=-3)
    d.update(kw); return d

PRESETS = [
    ("Reese Classic", "Reese", reese_base(da_on=1, da_type=DIST['overdrive'], da_drive=0.2, da_shape=0.4, da_mix=0.45, d_xover=120)),
    ("Reese Growl", "Reese", reese_base(uni_voices=5, uni_detune=18, f_cut=600, f_res=0.45, f_env=0.0,
        lfo1_dest=DEST['cutoff'], lfo1_shape=SHAPE['sine'], lfo1_rate=3.2, lfo1_depth=0.55, lfo1_retrig=1,
        da_on=1, da_type=DIST['foldback'], da_drive=0.5, da_shape=0.45, da_mix=0.6, d_xover=110, d_os=OS['x2'], mfx_type=MFX['off'])),
    ("Reese Neuro", "Reese", reese_base(o2_wave=WAVE['square'], o2_pwm=0.4, o2_fine=-9, fm_amt=0.22, uni_voices=3, uni_detune=20,
        f_cut=500, f_res=0.55, f_env=0.6, f_dec=250, f_sus=0.0, lfo2_dest=DEST['pwm'], lfo2_rate=0.4, lfo2_depth=0.5,
        da_on=1, da_type=DIST['cheby'], da_drive=0.35, da_shape=0.6, da_mix=0.6,
        db_on=1, db_type=DIST['sinefold'], db_drive=0.3, db_shape=0.4, db_mix=0.5, d_xover=100, c_mode=COMP['vca'], c_ratio=2.5, c_color=0.3)),
    ("Reese Dark Sub", "Reese", reese_base(o1_level=0.6, o2_level=0.6, o2_fine=8, uni_detune=9, uni_spread=0.35, sub_level=0.6,
        f_cut=350, f_res=0.12, f_env=0.1, da_on=1, da_type=DIST['tape'], da_drive=0.2, da_shape=0.5, da_mix=0.5, mono_below=150, mfx_mix=0.2)),
    ("Reese Wide Rave", "Reese", reese_base(uni_voices=7, uni_detune=28, uni_spread=1.0, uni_center=0.4, o2_fine=-9, f_cut=1400, f_res=0.25,
        mfx_type=MFX['chorus'], mfx_depth=0.6, mfx_mix=0.45, da_on=1, da_type=DIST['softclip'], da_drive=0.3, da_mix=0.5, eq_hs_g=2, width=1.3)),
    ("808 Classic", "808", b808(da_on=1, da_type=DIST['tube'], da_drive=0.15, da_mix=0.6, clip_on=1, clip_type=CLIP['soft'], clip_drive=1.5)),
    ("808 Long Boom", "808", b808(a_dec=3200, a_rel=400, penv_amt=10, penv_decay=80, mode=MODE['legato'], glide=80, glide_mode=1,
        da_on=1, da_type=DIST['tape'], da_drive=0.2, da_mix=0.6, o2_wave=WAVE['tri'], o2_oct=1, o2_level=0.08)),
    ("808 Glide Trap", "808", b808(mode=MODE['legato'], glide=110, glide_mode=1, penv_amt=14, penv_decay=35, a_dec=1500,
        da_on=1, da_type=DIST['overdrive'], da_drive=0.4, da_shape=0.4, da_mix=0.6, d_xover=100, click_level=0.3)),
    ("808 Distorted", "Distorted", b808(da_on=1, da_type=DIST['overdrive'], da_drive=0.5, da_shape=0.4, da_mix=0.7, d_xover=90,
        db_on=1, db_type=DIST['diode'], db_drive=0.25, db_mix=0.35, clip_on=1, clip_type=CLIP['soft'], clip_drive=3, clip_ceil=-1,
        c_on=1, c_mode=COMP['vca'], c_thr=-14, c_ratio=4, c_att=8, c_rel=120)),
    ("808 Crushed", "Distorted", b808(penv_amt=20, penv_decay=50, da_on=1, da_type=DIST['fuzz'], da_drive=0.6, da_shape=0.4, da_mix=0.5, d_xover=100,
        bc_on=1, bc_bits=9, bc_rate=0.22, bc_mix=0.4, clip_on=1, clip_type=CLIP['hard'], clip_drive=6, clip_ceil=-2)),
]

def write(path, name, cat, params):
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<GrecoPreset formatVersion="1" plugin="GrecoBass" name="%s" category="%s" author="GrecoPlugin">' % (name, cat)]
    for k, v in params.items():
        lines.append('  <Param id="%s" value="%s"/>' % (k, repr(float(v)) if not float(v).is_integer() else str(int(v))))
    lines.append('</GrecoPreset>')
    open(path, 'w').write('\n'.join(lines) + '\n')

if __name__ == '__main__':
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Presets', 'Stock')
    os.makedirs(out, exist_ok=True)
    for name, cat, params in PRESETS:
        fn = re.sub(r'[^A-Za-z0-9]+', '_', name) + '.grecopreset'
        write(os.path.join(out, fn), name, cat, params)
        print('wrote', fn)
