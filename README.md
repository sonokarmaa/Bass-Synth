# GrecoBass

**808 / Reese / sub-bass synthesizer plugin (AU + VST3) by GrecoPlugin.** Open source, GPLv3.

> Italiano: guida rapida in fondo al file.

## Features
- **Voice modes:** Mono, Legato (glide only on overlapping notes) and Poly (8 voices). Constant-time glide, last-note priority, sustain pedal.
- **Oscillators:** 2 band-limited oscillators (PolyBLEP saw/square, sine, triangle) with octave/semi/fine/PWM/start phase, FM osc1→osc2, sub oscillator (sine/tri/square, -1/-2 oct), noise and a dedicated 808 **click** transient.
- **808 engine:** exponential pitch envelope (±48 st), long amp decay, velocity, tuning in semitones/cents, live **note + Hz display**, **Snap-to-scale** (8 scales, any root).
- **Reese engine:** up to 7 unison voices per oscillator, detune, stereo spread, center emphasis, phase randomisation, analog drift, 2 LFOs (10 destinations, S&H, retrigger), **Mono Below** (keeps the sub mono, the rest wide) and **Dist Low Keep** (distortion only above a crossover → fat but clean sub).
- **Filter:** zero-delay-feedback LP24 ladder (with drive/saturation), LP12/BP/HP/Notch SVF, key tracking, filter ADSR.
- **Distortion:** two serial slots, 12 models each (Overdrive, Soft/Hard clip, Tube, Tape, Fuzz, Foldback, Sine Fold, Rectifier, Chebyshev, Diode, Power) with drive/shape/bias/tone/mix/out, bit crusher (bits, rate reduction, jitter), 2x/4x oversampling (linear-phase, latency reported to host).
- **Dynamics & EQ:** compressor (Clean / Opto / VCA flavours + colour, sidechain HPF, parallel mix), 5-band EQ, clipper (soft/hard/cubic), look-ahead limiter (no overshoot), chorus/flanger/phaser.
- **MPE:** per-note pitch bend, pressure → cutoff, slide (CC74) → drive. Forces polyphony.
- **Visualiser:** triggered oscilloscope and log spectrum (click to switch), output meters.
- **Presets:** 10 stock (Reese + 808). Dedicated **PRESETS** tab: browse, save, **import/export** single presets (`.grecopreset`) or banks (`.grecobank`), delete, open user folder. User presets live in `~/Library/Audio/Presets/GrecoPlugin/GrecoBass/`.

## Build the macOS installer (.pkg) on GitHub — no Mac needed
1. Create a public repo and push this folder (`git init && git add . && git commit -m "GrecoBass" && git push`).
2. Open **Actions → "Build macOS PKG (AU + VST3)"**. It runs automatically on every push; you can also launch it with *Run workflow*.
3. When finished, download the artifact **GrecoBass-macOS-pkg** → `GrecoBass-1.0.0-macOS-unsigned.pkg` (universal arm64 + Intel, macOS 11+). The installer lets you choose AU and/or VST3.
4. **Release:** `git tag v1.0.0 && git push --tags` attaches the .pkg to a GitHub Release.

The pkg is **not notarized** (no Apple Developer account). On first launch macOS may warn: right-click the .pkg → *Open*, or *System Settings → Privacy & Security → Open Anyway*. If a DAW does not see the AU, run `killall -9 AudioComponentRegistrar` or rescan plugins. If you later get an Apple Developer ID, add the secrets listed at the top of `.github/workflows/build-macos.yml` and the same workflow signs and notarizes automatically.

## Build locally (macOS)
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GrecoBass_AU GrecoBass_VST3
# bundles are in build/GrecoBass_artefacts/Release/{AU,VST3}
```
Requirements: Xcode command line tools, CMake ≥ 3.22. JUCE 8.0.8 is downloaded automatically.

## Tests
`cmake -S . -B build -DGRECO_BUILD_TESTS=ON && cmake --build build --target GrecoBassTests` then run `GrecoBassTests`: every stock preset must render finite, non-silent audio below 0 dBFS, every parameter id used by presets must exist, 150 random-parameter fuzz runs must never produce NaN/Inf. Also runs on Linux in CI (`tests.yml`).

## Adding presets
Edit `Tools/generate_stock_presets.py` (only changed parameters are listed) and run it, or save from the plugin and share the `.grecopreset`. Stock presets are embedded at build time from `Presets/Stock/`.

## Project layout
```
Source/Parameters.*        all ~190 parameters (single source of truth)
Source/DSP/SynthEngine.*   voices, unison, glide, MPE, MIDI
Source/DSP/FxChain.*       distortion, crusher, mod-fx, EQ, comp, clipper, limiter, output
Source/DSP/Dsp.h           PolyBLEP, ADSR, ZDF filters, biquads
Source/Presets/            preset manager, import/export
Source/UI/                 look & feel, controls, visualiser, preset page
```

## DSP references
Valimaki & Huovilainen (PolyBLEP / anti-aliasing), V. Zavalishin *The Art of VA Filter Design* (ZDF/TPT filters), R. Bristow-Johnson Audio EQ Cookbook (biquads), Martin Russ *Sound Synthesis and Sampling* (oscillator, filter, envelope, waveshaping and sampling fundamentals).

## License
GPLv3 (see `LICENSE`). Built with [JUCE](https://juce.com) (AGPLv3 / commercial); the VST3 SDK is bundled by JUCE. "VST" is a trademark of Steinberg Media Technologies GmbH.

---
## Guida rapida (IT)
1. Crea un repository **pubblico** su GitHub e carica tutti i file di questa cartella.
2. Vai su **Actions** → *Build macOS PKG*: parte da sola a ogni push. Scarica l'artifact `GrecoBass-macOS-pkg` (il `.pkg`).
3. Installa il `.pkg` (tasto destro → Apri, perché non è notarizzato). Installa AU in `/Library/Audio/Plug-Ins/Components` e VST3 in `/Library/Audio/Plug-Ins/VST3`.
4. Nel plugin: tab **SOUND** (oscillatori, filtro, inviluppi, pitch env 808), **MOD** (voce/glide/unison/LFO/MPE), **FX** (distorsioni, crusher, modulazione), **MASTER** (comp, EQ, clipper, limiter, output), **PRESETS** (import/export).
5. Per reese: Mode Legato, Unison 3–7 voci, Detune 10–25 ct, Osc2 Fine ±8–14 ct, filtro LP24 ~500–1200 Hz, Dist A (Foldback/Chebyshev) con *Low Keep* 100–120 Hz e *Mono Below* 120–150 Hz.
6. Per 808: Osc1 sine, Pitch Env 12–20 st / 35–50 ms, Amp Decay 1–3 s con Sustain 0, Glide 80–110 ms in Legato per gli slide, Dist A Overdrive/Tube con Low Keep ~90 Hz.
