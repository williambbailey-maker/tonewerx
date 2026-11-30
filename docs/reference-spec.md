# Pressing Plant — Plugin Suite Build Spec

Reference spec for building 22 original audio plugins whose control surfaces and behaviour closely follow the Goodhertz catalogue (manuals v3.15, read November 2026). Written to be handed to Claude as build context.

## 0. How to read this document

**Evidence tags.** Every value carries one of three sources:

- **(M)** stated in the Goodhertz manual or product page (control names, defaults, option lists, any range the text gives).
- **(P)** observed in factory-preset values published in the manual. Proves the value is reachable; does not prove it is the limit.
- **(I)** my inference or a design recommendation. Includes every URL-key → parameter mapping (keys were matched to controls by preset name and value, not from a published table) and every DSP approach. The manuals describe behaviour, never algorithms.

All **defaults** in the tables are (M). All **keys** are (I) unless a preset makes them unambiguous. A range with no tag is (I).

**What the manuals do not give you:** hard min/max for most sliders, filter topologies, time constants, saturation curves. Where a range is missing, the spec proposes one; adjust by ear.

**Ground rules for the build**

1. Original DSP only. Nothing here is derived from Goodhertz code or measurements of their binaries.
2. Ship under our own plugin names, UI, and preset names. Do not use Goodhertz names, logos, artwork, or manual text in the product. Suggested working names are given per plugin.
3. Keep parameter *keys* compatible so a settings string like `cm=95&wf=9` can be pasted in. Treat that as an interchange convenience, not a claim of identical sound.
4. "Similar neighbourhood, not identical" is the acceptance bar.

## 1. Target and architecture

- **Format:** JUCE 8, VST3 + AU. No AAX target. Hosted in Pro Tools through Blue Cat PatchWork (insert and AudioSuite). Add AAX later as one more export target.
- **Repo layout:** `dsp/` header-only C++ library, no JUCE dependency (so it can also compile to WASM for the web rack); `plugins/<name>/` thin JUCE wrappers; `shared/` UI kit, preset/URL codec, metering.
- **Processing:** double precision internally; all state lives in class members and persists across `processBlock` calls; no allocation on the audio thread.
- **Parameters:** `AudioProcessorValueTreeState`; parameter ID = the URL key in the tables.
- **Wrapper caveats (PatchWork):** report latency accurately via `setLatencySamples`; external sidechain needs a sidechain bus on the VST3/AU and PatchWork's sidechain routing; host tempo arrives through PatchWork's playhead — test BPM-synced plugins early.

### 1.1 Conventions shared by every plugin (M)

| Convention | Behaviour |
|---|---|
| Master On/Off | Internal bypass that crossfades (~10–20 ms) instead of hard-switching. Default On. |
| Preprocess Input Gain / Postprocess Output Gain | Hidden utility gains before and after everything, default 0.0 dB. Keys `ppig`, `ppog` (P). |
| Click-free automation | Every parameter, including switches, is smoothed. Enum switches crossfade between two processing paths. |
| HQ Mode | Higher-quality path at 2–4× CPU, about 50 ms extra latency in some plugins, not automatable. Implement as oversampling (4–8×) plus longer filters. Key `hq`. |
| Settings URL | Full state serialises to `key=value&key=value`; only non-default values are written. Old form `key:value/key:value` also parses. |
| A/B, undo/redo, per-control lock when switching presets | UI kit features. |
| Typed entry | Accept `4k`, fractions, note values (`1/8T`, `1/4D`) for time/rate, note names (`A#5`) for frequency. Tap tempo on time/rate/BPM controls. |
| Meters in sliders | Peak meter drawn inside gain sliders; red at ≥ 0 dBFS. Optional, GUI thread only. |

### 1.2 Shared DSP blocks (I)

Build these once in `dsp/`; the plugin sections refer to them by name.

| Block | Used by | Suggested implementation |
|---|---|---|
| `SmoothedParam` | all | One-pole or linear ramp per block; enum crossfader. |
| `Oversampler` | HQ mode, all nonlinear stages | Polyphase half-band IIR, 2×/4×/8×. |
| `TiltEQ` | Tiltshift, Midside, VCME/Vulf sidechain | Chain of very gentle first-order shelves spread log-spaced between Range Low and Range High so slope is ~constant dB/oct; loudness modes re-reference gain. |
| `BaxShelf` | Tone Control, CanOpener | Baxandall-style first-order shelves with a slope control that morphs toward second-order. |
| `VarSlopeFilter` | Lohi, Tiltshift, Tone Control, Lossy, Mega Pre | Cascade of first/second-order sections with fractional-order blending so slope is continuous in dB/oct; separate resonance gain at the corner. |
| `LadderShelfFilter` | Tupe, Tupe Wow, VCME sidechain, VCME Soft Clip emphasis | Low + high bands, each with freq, slope (−100…+100 %: positive = shelf boost, negative = shelf cut morphing to full cut) and independent resonance (± dB, self-oscillates above ~+18 dB), plus tilt and trim. |
| `TubeStage` | Tupe, Tupe Wow, Trem Control, VCME Soft Clip, LA-210 | Asymmetric waveshaper (bias offset → even harmonics) with pre/de-emphasis, slew limiting, signal-dependent noise. Model variants = different curve/bias/EQ sets. |
| `TapeStage` | Tupe, Tupe Wow, Wow Control, DC19, LA-210 | Odd-dominant soft saturation (tanh/arctan with hysteresis-like memory), head-bump low shelf, speed-dependent HF roll-off, modulated noise, optional hum at 50/60 Hz. |
| `WowFlutter` | Wow Control, Tupe Wow, Vulf Comp, DC19 | Modulated fractional delay (Hermite/sinc interpolation). LFO = slow wow + faster flutter + smoothed random; stereo phase offset. |
| `OptoComp` | Tupe, Tupe Wow, LA-210 | Feed-forward detector with two-stage program-dependent release; limiter variant is much faster. |
| `FeedbackComp` | Vulf Comp, VCME | Feedback-topology vari-mu style compressor; ratio rises with level; unitless attack/release scalers. |
| `XfmrLimSat` | Faraday, Lohi | Multi-stage limiter with frequency-dependent detector ("warmth") and transformer-style saturation ("color"). |
| `SoftClipLimiter` | VCME, VCME Soft Clip, LA-210 | Saturation chain + transient/steady-state split limiter with slew control and brickwall guarantee. |
| `LofiConverter` | Megaverb, Mega Pre, Vulf Comp | Analog hard-clip stage + bit-depth/headroom reduction with optional aliasing (decimate without anti-alias filter). |
| `MSMatrix` | Midside, Midside Matrix, Tone Control, Trem Control, Faraday, VCME | M = (L+R)/2, S = (L−R)/2 with inverse; click-free mode switches. |
| `Crossfeed` | CanOpener, Midside presets | Low-passed, delayed opposite-channel bleed with compensating direct-path EQ. |
| `LoudnessMeter` | Loudness, Faraday, VCME | ITU-R BS.1770 K-weighting, momentary/short/integrated, LRA, 4× true peak. |
| `Dither` | Good Dither, CanOpener | TPDF + error-feedback noise shaper, per-sample-rate coefficient sets. |
| `GlideDelay` | DC19, Megaverb predelay | Delay line with tape-style glide (read-head slew) or crossfaded jump. |
| `Goniometer` / `Spectroscope` | Midside, Midside Matrix, CanOpener, Loudness | GUI-only visualisers fed by a lock-free FIFO. |

### 1.3 Recommended build order (I)

1. Shared blocks + Midside Matrix (smallest plugin; proves the wrapper, URL codec, bypass crossfade).
2. Tiltshift, Tone Control, Lohi (filters).
3. Wow Control, then Tupe, then Tupe Wow and LA-210 (reuse).
4. Vulf Comp (port existing Squash), Faraday, VCME Soft Clip, VCME.
5. Megaverb, Mega Pre, Lossy, DC19, Trem Control.
6. Midside, Panpot, CanOpener, Loudness, Good Dither.

---

# Part A — Dynamics and analog colour

## A1. Vulf Compressor → working name "Squash"

**What it is (M):** Three-knob character compressor descended from the Boss SP-303 "Vinyl Sim" compression: extreme attack emphasis, pumping, plus vinyl wow/flutter and a lo-fi stage. Never fully off — at 0 % compression it still colours. I/O: mono→mono, mono→stereo, stereo→stereo.

**Signal flow (I):** Input Gain → ref-level shift → [sidechain: internal/external blend → tilt] → feedback compressor → lo-fi (distortion, HF loss, noise) → wow/flutter (with own wet/dry) → Master Mix against the post-input-gain dry → Output Gain. Input and Output Gain sit outside the Master Mix (M).

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Input Gain | `in` (I) | 0.0 dB | ±24 dB (I) | Pre-compression. |
| Compression Amount | `cm` | 50 % | 0–100 (P) | Drives threshold and ratio together. |
| Wow/Flutter Amount | `wf` | 15 % | 0–100; presets use 0–50 | Depth of pitch modulation. |
| Lo-Fi Amount | `lf` | 50 % | 0–100 (P) | More THD, less HF, more noise. |
| Output Gain | `out` | 0.0 dB | −11…+12 seen (P); use ±24 | Post. |
| Master Mix | `mix` | 100 % | 0–100 | Bypasses comp, wow, lo-fi at 0 %. |
| Comp Attack Time Constant | `cat` | 1.0x | 0.1–8x (P) | Unitless scaler; small = clamps fast. |
| Comp Release Time Constant | `cre` | 1.0x | 0.1–8x (P) | Small = fast, pumping, can distort. |
| Comp Stereo Link | `csl` (I) | On | Off / On | Off = dual mono. |
| Wow/Flutter Mix | `wfm` | 100 % | 0–100 | Mid values flange. |
| Wow/Flutter Phase | `wfp` | 0° | 0–180° (I: allow 360) | Stereo offset of modulation. |
| Wow/Flutter Speed | `wfs` | 33.3 RPM | 0 = 33.3, 1 = 45, 2 = 78 RPM | Base rates 0.556 / 0.75 / 1.3 Hz (I, rotation frequency). |
| Lo-Fi Noise Gain | `lfng` | 0.0 dB | −96…+12 (P); −96 = off | |
| Lo-Fi Crunch | `lfc` | 0 % | 0–100 (P) | Extra THD. |
| Lo-Fi Type | `lft` | Analog | 0 Analog, 1 1990s Digital, 2 1980s Digital | Digital types alias: moderate / harsh. |
| Sidechain Listen | `scl` (I) | Off | Off / On | Outputs detector signal. |
| Sidechain External | `sce` (I) | 0 % | 0–100 | Blend internal ↔ external detector. Makeup behaves differently for external (M). |
| Sidechain Tilt | `sct` | 0 % | −100…+100 (P) | Negative = more bass in detector. |
| Digital Ref Level | `drl` | −18.0 dB | −36…0 (P) | Lower = input up / output down by same amount. 0 = snappiest; −36 = crushed. |
| HQ Mode | `hq` | Off | | |

**DSP approach (I):** Reuse the existing Squash code. Feedback detector (output-sensed) gives the attack overshoot; program-dependent release; auto makeup tied to `cm`. Lo-fi: `LofiConverter` with three flavours. Wow: `WowFlutter` at turntable rates.

**Calibration presets (P):** Default `{}` · Sad Wurli `cm:95 wf:9 lf:97 out:-11 lfng:-96 drl:0` · Master Bump `cm:64 wf:0 lf:0 out:-9 lfng:-96 drl:0` · 2-Bus Glue (parallel) `cm:65 wf:0 lf:0 out:3 mix:35 cat:2 lfng:-96 drl:-9` · Dangerous Attack `cm:90 wf:0 out:-9 cat:8 drl:0` · Slam `cm:65 wf:0 out:6 drl:-27` · Crush `cm:70 wf:0 out:-4.5 cre:0.1 drl:-12`.

## A2. VCME (Vulf Compressor Mastering Edition) → "Squash Master"

**What it is (M):** Same vari-mu compression family as A1 but with conventional controls (ratio, threshold, makeup, ms-labelled attack/release), a release-style morph (opto ↔ FET), a tiltable/filterable sidechain, and a Soft Clip section (saturation + limiter). Designed to work with thresholds far below peaks (−30 dB and lower). Goodhertz supports mono through 9.1.6; build mono/stereo first.

**Signal flow (I):** In → Compression (detector: source blend → sidechain filter → trim → link matrix) → Makeup → Soft Clip (Input → Saturation → Limiter → Output, own Mix) → Master Mix.

### Primary

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Ratio | `rat` | 3.0:1 | 1–20 (P: 1.2–20) | Nominal; effective ratio varies with programme. 1:1 = none. |
| Threshold | `th` | 0.0 dB | 0…−60 (P) | Lower threshold also makes the compressor act faster. |
| Makeup Gain | `mup` | 0.0 dB | 0–30 (P) | |
| Apply | — | Off | momentary | Sets makeup to measured loudness-matched value. |
| Comp Listen | — | Off | | Delta: outputs what compression removes. |
| Attack Time | `cat` | 50 ms | 5–250 (P: 5–200) | Guide value; faster at higher GR. |
| Release Time | `cre` | 250 ms | 1–2000 (P) | |
| Release Style | `sre` | 0 % | −100 (opto: fast then slow, GR-dependent) … +100 (FET: constant rate) | |
| Master Mix | `mix` | 100 % | 0–100 | |
| Compression On/Off | `cmpoo` | On | | |
| Soft Clip On/Off | `scoo` (I) | On | | |
| GR Meter Range | `grmr` | 10 dB | enum, 3 steps seen (P) | Display. |
| VU Meter Mode | `vumm` | COMP | LMTR, DRIVE (THD %), OUT (VU), COMP | Display. |
| VU Meter Ref Level | — | 0.0 dBFS | 0…−24 (I) | |

### Soft Clip (advanced page 1) — identical in A3

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Saturation On/Off | `scsoo` | On | | |
| Soft Clip Mode | `scmo` | Chino | 0 Chino (hi-fi tube), 1 Rødovre (round, smooth tube), 2 Detroit (grungy, warm), 3 Melbourn (punchy, transformer) | All four are flat in their linear range. |
| Sat Slew | `scss` | 100 % | 0–200 (P) | 200 = slow: transients pass, bass harmonics. 0 = fast: bright, more obvious distortion. |
| Limiter On/Off | `scloo` (I) | On | | |
| Limiter Brickwall | `sclbw` | Brickwall | 0 Follows Mix, 1 Brickwall | Brickwall forces limiter to 100 % near full scale regardless of mix. |
| Limiter Slew | `scls` | 100 % | 0–200 (P) | 0 = converter-style fast clip; 200 = cleaner, softer transients. |
| Soft Clip Input | `sci` | 0.0 dB | 0–30 (P) | |
| In/Out Link | `sciol` | Off | | Output = −Input. |
| Soft Clip Drive | `scd` | 100 % | 0–200 (P) | 0 = clean, limiter only above −3 dBFS. 100 = soft knee. |
| Gain Comp | `scgc` | Auto | 0 Auto, 1 Manual | Auto raises gain with drive; Manual only ever reduces. |
| Soft Clip Mix | `scmx` | 100 % | 0–100 | |
| Soft Clip Output | `sco` | 0.0 dB | −15…0 seen (P) | Post-limiter. |
| Readout | — | LMTR GR | LMTR GR, LUFS (LT), LRA | Display. |

### Sidechain (page 2)

| Parameter | Key | Default | Range | Behaviour |
|---|---|---|---|---|
| Sidechain Filter On/Off | — | On | | |
| Sidechain Tilt | `sctl` | 0.0 dB | −9…+30 (P) | Positive = less bass in detector. |
| Freq Low / Resonance Low / Slope Low | `scfl` / `scrl` / `scsl` | 125 Hz / 0 dB / 0 % | 35–125 Hz seen; slope −100…+100 % | `LadderShelfFilter` low band. |
| Freq High / Resonance High / Slope High | `scfh` / `scrh` / `scsh` (I) | 4.00 kHz / 0 dB / 0 % | | High band. |
| Sidechain Trim | `sctr` | 0.0 dB | −15…+1.5 seen (P) | Pre-threshold. |
| Sidechain Source | — | Internal | Internal / External | |
| Sidechain Blend | — | 100 % | 0–100 | Share of external when Source = External. |
| Sidechain Listen | — | Off | | |

### Linking (page 3)

| Parameter | Key | Default | Notes |
|---|---|---|---|
| Comp Link Mode | `clm` | Left/Right | 0 L/R, 1 Mid/Side |
| Comp Link Side Gain | `clsg` | 0.0 dB | Detector only; active in both modes. |
| Comp Link Stereo | `cls` | 50 % | 100 = identical GR on both channels. |
| Soft Clip Limiter Link | `scll` | Hybrid | 0 Off (loudest), 1 Hybrid, 2 Full (image-preserving) |
| Soft Clip Link Side Gain | — | 0.0 dB | Detector only. |
| Surround links (L/R, Front/Back, LFE, Center amounts and trims) | — | 0 % / 0 dB | Skip for the stereo build. |

**DSP approach (I):** `FeedbackComp` with explicit threshold/ratio; release = crossfade between a two-stage GR-dependent release and a linear-in-dB release. Stereo link = interpolate per-channel GR toward max GR. Soft Clip = `SoftClipLimiter` (see A3).

**Calibration presets (P):** Mastering Starter `th:-18 mup:3` · Classic master `rat:2 th:-24 mup:5.5 cat:125 cre:150 sre:-100 sci:4.5 scd:110 scss:100 scmo:1 sctl:6` · Snappy master `rat:3.7 th:-25 mup:6 cat:100 cre:50 sre:100 sci:4.5 scd:120 sctl:-3` · 60s Opto `rat:3.8 th:-21 mup:3 cat:200 cre:200 sre:-100 scmo:1 sctl:10.5` · Slow glue `rat:4 th:-18.5 mup:4 cat:35 cre:190 sre:-100` · Fast bus `rat:4 th:-21 mup:5 cat:35 cre:50 sre:-100 scd:110`.

## A3. VCME Soft Clip → "Clip"

**What it is (M):** The Soft Clip section of A2 on its own, plus an Emphasis filter that shapes what the saturator reacts to, and external sidechain for the saturator. Lower latency and CPU than A2.

**Controls:** the Soft Clip table in A2, plus VU Meter Mode (LMTR default / DRIVE / OUT), VU Ref Level, and:

| Parameter | Key | Default | Range | Behaviour |
|---|---|---|---|---|
| Emphasis Filter On/Off | — | On | | |
| Emphasis Tilt | `emtl` | 0.0 dB | 0…+30 seen (P); use ±30 | Positive = saturator less sensitive to bass. |
| Emphasis Freq Low / Res Low / Slope Low | `emfl` / `emrl` / `emsl` | 125 Hz / 0 dB / 0 % | 31–630 Hz, −6…+15 dB, −100…0 % seen (P) | |
| Emphasis Freq High / Res High / Slope High | `emfh` / `emrh` / `emsh` | 4.00 kHz / 0 dB / 0 % | 315–2500 Hz, −11.4…+15 dB, −100…−40 % seen (P) | |
| Emphasis Trim | `emtr` | 0.0 dB | −6…+24 (P) | |
| Emphasis Source | `emsc` | Internal | 0 Internal, 1 External | External = another signal decides how the input saturates. |
| Emphasis Blend | — | 100 % | | |
| Emphasis Listen | — | Off | | |
| Limiter Link, Link Side Gain | `scll` | Hybrid, 0 dB | as A2 | |

**DSP approach (I):**
- *Saturation:* dynamic waveshaper whose drive is controlled by an envelope of the emphasis-filtered detector, so the audio path stays flat when not saturating. Slew control = smoothing time on that envelope (fast → HF harmonics, slow → bass harmonics). Four curve sets: Chino (mild asymmetric tube), Rødovre (softer knee, more 2nd), Detroit (earlier onset, strong low-order), Melbourn (odd-dominant transformer with LF emphasis).
- *Limiter:* split signal into transient and steady-state parts (envelope-difference detector); clip the transient part instantaneously, gain-ride the steady-state part with look-ahead; recombine; final hard ceiling when Brickwall is on. Limiter Slew crossfades between pure sample-wise soft clip and the gain-riding path. 4× oversample both stages.

**Calibration presets (P):** Smooth analog clipper `scmo:3 scss:150 scls:150 sci:6 scd:150 scgc:1 emtl:30 emfl:400 emsl:-50 emtr:6` · Midrange cruncher `scmo:1 scss:50 scd:150 emfl:400 emrl:9 emsl:-60 emfh:1000 emrh:-11.4 emsh:-50 emtr:-6` · Warm tube preamp `scmo:1 scss:150 scd:150 scll:0` · Overdriven tube `scmo:1 scss:110 scd:200 emtl:12 scll:0`.

## A4. Faraday Limiter → "Iron"

**What it is (M):** A coloured limiter/compressor, not a transparent brickwall. Analog-modelled input/output transformers; pumps hard; frequency-dependent detector. Latency ~50 ms only in HQ. I/O: mono, mono→stereo, stereo.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Threshold | `th` | 0.0 dB | 0…−36 (P) | Also where saturation becomes pronounced. |
| Ratio | `rt` | 20:1 | 0 = 2:1, 1 = 4:1, 2 = 8:1, 3 = 20:1 (options M; index I) | |
| Color | `co` | 100 % | 0–200 (M) | 0 clean, 100 analog middle, 200 full transformer growl. More tape-like (odd harmonics) as threshold drops. |
| Warmth | `wm` | 0 % | −100…+100 (M) | Detector voicing, not an EQ: +100 thicker/punchier, −100 quick and bright. Changes attack/release per frequency. |
| Attack Time Constant | `cat` | 1.0x | 0.125–8x (P) | Unitless. |
| Release Time Constant | `cre` | 1.0x | 0.3–8x (P) | Unitless. |
| Output Gain | `out` (I) | 0.0 dB | ±24 | |
| Auto Gain | `auto` | 0.0 dB | −20…0 (M) | Reference peak level. 0 = max compensation, −20 = off. Computed from Threshold, Ratio and this value only — never from the signal. |
| Master Mix | `mix` | 100 % | 0–100 | Parallel compression. |
| Sidechain Listen | — | Off | | |
| Sidechain Source | — | Internal | Internal / External | |
| Sidechain Trim | `sct` | 0.0 dB | ±12 (I) | |
| Sidechain HPF | `scf` | 20 Hz | 20–250+ Hz (P) | Detector only. |
| Link Mode | `lm` | Left/Right | 0 L/R, 1 Mid/Side | |
| Link Side Gain | `lsg` | 6.0 dB | −18…+6 (P) | Detector only, M/S mode only. |
| Link Amount | `la` | 50 % | 0–100 | |
| Top Bar Readout | — | Max GR | Max GR, LUFS (LT), Loudness Range | |
| HQ Mode | `hq` | Off | | |

**DSP approach (I):** `XfmrLimSat`. Detector split into low/high bands with different time constants; Warmth shifts weighting between them. Gain computer: soft knee, selected ratio. Color: input transformer (LF-weighted odd saturation, level-dependent) → gain cell → output transformer; scale drive with Color and with (−Threshold). Auto gain = f(threshold, ratio, auto) closed form.

**Calibration presets (P):** Punchy Warmth `th:-20 rt:2 wm:100 cat:4 auto:-12 lm:1 la:100 scf:80` · Transformer Growl `th:-20 co:200 wm:100 cat:8 auto:-12 lm:1` · Tamed Transients `th:-21 co:0 cat:0.125 cre:1.5 auto:-15` · Fast & Bright `th:-18 wm:-100 auto:-12` · Slow Auto-Leveling `th:-18 rt:2 wm:100 cre:8 auto:-12` · More Room Sound `th:-30 wm:-50 cat:0.5 cre:0.5 auto:-12 lm:1 lsg:3 mix:62`.

## A5. Wow Control → "Wobble"

**What it is (M):** Wow and flutter pitch modulation plus a three-machine tape colour section. Successor to the wow section in A1 with shape control, beat sync, and a randomiser.

**Signal flow (I):** Input Gain → Analog (colour EQ + saturation + noise) → wow/flutter delay (+ Wet Delay) → Wet/Dry → Output Gain.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Rate Mode | `rm` | Hz | 0 Hz, 1 BPM | |
| Speed | `wfs` | 0.55 Hz | 0.1–18 Hz (P) | |
| Note | `n` | 1/4 | 16 steps: 1, 1/2D, 1T, 1/2, 1/4D, 1/2T, 1/4, 1/8D, 1/4T, 1/8, 1/16D, 1/8T, 1/16, 1/32D, 1/16T, 1/32 (M) | BPM mode. |
| BPM | `tmp` | 120.0 | 30–300 (I) | |
| Tempo Sync | `sync` (I) | Synced | Manual / Synced | |
| Amount | `a` | 15 % | 0–100 | Depth. |
| Amount Multiplier | `am` | 1x | 1–8 (P) | Scales max depth. |
| Shape | `s` | 0 % | 0–100 (P) | Morphs square ↔ sine ↔ triangle. |
| Wet/Dry | `wd` | 100 % | 0–100 | 50 % = flanging/comb. |
| Analog On/Off | `aoo` | On | | |
| Analog Color | `aco` | 100 % | 0–200 (P) | Frequency-response colouration; 0 = flat. |
| Analog Saturation | `asa` | 100 % | 0–200 (P) | |
| Analog Mode | `amo` | 15 IPS | 0 15 IPS, 1 7.5 IPS, 2 Cassette | Specs (M): 20 Hz–20 kHz ±3 dB, −68 dB SNR(A) / 18 Hz–13 kHz, −67 dB / 24 Hz–10 kHz, −61 dB. |
| Input Gain / Output Gain | `ig` / `og` | 0.0 dB | +4…+12 / −12…−2 seen (P) | |
| Stereo Phase | `sp` | 0° | 0–180° (P) | |
| Phase Offset | `po` | 0° | 0–360° | Downbeat aligns with start of downward modulation (zero delay on downbeats). |
| Wet Delay | `wdly` | 0 ms | 0–500 (P) | Static delay on the wet path. |
| Flutter Amount | `fa` | 50 % | 0–100 | Share of fast component. |
| Analog Noise Gain | `ang` | −6.0 dB | −96…+7 (P) | 0 dB = modelled machine's real noise. Noise is modulated by signal. |
| Random Mode | `rmo` | Off | 0 Off, 1 Speed, 2 Amount, 3 Shape, 4 Stereo Phase, 5 Phase Offset, 6 Amount + Speed, 7 Wet Delay | |
| Random Speed | `rsp` | 1.00 Hz | 0.5–10 (P) | |
| Random Amount | `ram` | 100 % | 1–200 (P) | 100 % = ±50 % of the control's value. |
| Random Smoothing | `rsm` | 100 % | 25–200 (P) | 200 smoothest. |
| Random Seed | — | 0 | 0 = none | Non-zero = repeatable pattern. |
| HQ Mode | `hq` | Off | | Better interpolation. |

**DSP approach (I):** `WowFlutter`: delay modulation d(t) = depth × [wow(φ) + flutterAmt × flutter(≈ 6–10 × rate) ]; convert requested pitch deviation to delay slope so depth is rate-independent. Sinc or 4-point Hermite interpolation; HQ = longer sinc + oversampling. Random = sample-and-hold at Random Speed, low-passed by Smoothing, seeded PRNG keyed to transport position. `TapeStage` with three EQ/saturation/noise sets.

**Calibration presets (P):** 33.3 RPM `{}` · 45 RPM `a:30 wfs:0.75` · 78 RPM `a:45 wfs:1.3` · Keys vibro `a:22 wfs:6.5` · Leslie-ish stereo `a:40 s:50 wd:57 wfs:6.18 amo:1 sp:170` · Wobbly 7.5 IPS `a:30 s:25 wfs:2.35 amo:1 rmo:2 rsp:1.5 ram:40`.

## A6. Tupe → "Valve & Reel"

**What it is (M):** Tube + tape saturation with continuously scalable amounts (0 = clean, 100 = true to hardware, 200 = exaggerated), an opto compressor/limiter, a ladder-style filter, and an emphasis filter that shapes only what the saturators see. I/O: mono, mono→stereo, stereo.

**Signal flow (M, simplified):** Drive (calibrated by Calibration Trim) → [Filter if PRE] → [Opto if PRE] → Tube ⇄ Tape (order switchable; Filter and/or Opto can sit BTW; filter first if both) → [Filter/Opto if POST] → Output Gain → Master Mix. Emphasis filter is applied before the saturators and inverted after, so net response stays flat. Opto SAT position compresses only the signal feeding the saturators, leaving output dynamics intact.

### Primary

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Drive | `drv` | 0 % | −100…+100 (P) | Input drive, level-compensated. |
| Tube Amount | `tb` | 100 % | 0–200 (M) | |
| Tube Mode | `tbm` | 5751 Lo | 0 5751 Lo, 1 5751 Med, 2 5751 Hi, 3 6L6 Lo, 4 6L6 Med, 5 6L6 Hi, 6 EL34 Lo, 7 EL34 Hi, 8 12AX7 | See model notes below. |
| Tube Bias | `tbbi` | 0 % | 0–100 (M) | 0 neutral; 100 fuzzy, odd dynamics. |
| Tube Noise | `tbn` | 0 % | 0–100 | |
| Tube/Tape Order | `tto` | Tube→Tape | 0 / 1 | |
| Tape Amount | `tp` | 100 % | 0–200 (M) | |
| Tape Mode | `tpm` | 2 Track Hi | 0 2 Track Hi (15 IPS), 1 2 Track Lo (7.5), 2 C90 Hi (3.75), 3 C90 Lo (1.875), 4 FE90 Hi (3.75), 5 FE90 Lo (1.875), 6 C90 Toy (1.875), 7 8 Track Hi (15), 8 8 Track Med (7.5), 9 8 Track Lo (7.5) | |
| Tape Bias | `tpbi` | 0 % | 0–100 | |
| Tape Noise | `tpn` | 0 % | 0–100 | 50 = depth without obvious hiss; 70 = realistic. Signal-modulated, slightly decorrelated in stereo. |
| Output Gain | `og` | 0.0 dB | −9…−1 seen (P) | |
| Opto Mode | `om` | COMP | 0 COMP (GR tops out ~12–15 dB), 1 LIMIT (very fast; distorts past ~10 dB GR) | |
| Opto Amount | `oa` | 0 % | 0–200 (P) | 0–100 = dry→compressed blend; >100 = more input gain, level-matched. |
| Opto Position | `op` | POST | 0 PRE, 1 BTW, 2 POST, 3 SAT | |
| Master Mix | `mix` | 100 % | 0–100 | |
| Section On/Off ×5 | `tboo` `tpoo` `opoo`(I) `floo`(I) `emoo`(I) | On | | Tube, Tape, Opto, Filter, Emphasis. |
| VU Meter Mode | `vumm` | DRIVE | DRIVE (≈THD), GR, OUT | |

### Advanced page 1 — Filter + Calibration

| Parameter | Key | Default | Range | Behaviour |
|---|---|---|---|---|
| Filter Position | `flp` | PRE | 0 PRE, 1 BTW, 2 POST | |
| Filter Tilt | `ftl` | 0.0 dB | ±18 (P) | |
| Filter Freq Low | `ffl` | 125 Hz | 28–2390 Hz seen (P) | |
| Filter Resonance Low | `frsl` | 0.0 dB | −14…+20 (P) | Self-oscillates above +18 (M). |
| Filter Slope Low | `fsl` | 0 % | −100…+100 | + = low-shelf boost; − = shelf cut morphing to full low cut. |
| Filter Freq High | `ffh` | 4.00 kHz | 160 Hz–11 kHz seen (P) | |
| Filter Resonance High | `frsh` | 0.0 dB | −24…+17 (P) | |
| Filter Slope High | `fsh` | 0 % | −100…+100 | Mirror of low. |
| Filter Scale | `fls` | ±30 dB | 3 display scales | Display. |
| Filter Trim | `ftrm` | 0.0 dB | −18…+9.5 (P) | |
| Calibration Trim | `cal` | −6.0 dB | −18…+18 (M) | Tells the model how hot the input is; toward −18 for loud buses, +18 for quiet single instruments. |
| Output Gain Position | `ogp` (I) | POST | POST / PRE | PRE scales output gain (in dB) by Master Mix. |
| AC Power Frequency | `acpf` | Auto | 0 Auto (follows tape mode), 1 60 Hz, 2 50 Hz | Hum base frequency; only audible with Tape Noise up. |

### Advanced page 2 — Emphasis

Same eight controls as the filter (`etl`, `efl`, `ersl`, `esl`, `efh`, `ersh`, `esh`, `etrm`; defaults 0 dB / 125 Hz / 0 / 0 % / 4 kHz / 0 / 0 % / 0 dB). Difference: emphasis slopes are shelves at every value (never a full cut). Seen: `esl` −80…+100, `etl` −12…+12, `etrm` −12.5…+6.

**Model notes (M → targets for curve design):**
- 5751 Lo/Med/Hi: line amp; strong 2nd harmonic; Lo neutral, Med more 2nd, Hi breaks up sooner and is brighter.
- 6L6 Lo/Med/Hi: power amp; strong compression, big low end, balanced 2nd/3rd; saturation increases Lo→Hi, especially lows.
- EL34 Lo/Hi: earlier, more consistent distortion; crisp; Hi works as an exciter.
- 12AX7: preamp; strongest 3rd; smooth breakup; flat until pushed.
- Tape specs: 15 IPS 18 Hz–16 kHz ±3 dB, −67 dB SNR · 7.5 IPS 14 Hz–13 kHz, −66 dB · 3.75 cassette 23 Hz–13 kHz, −60 dB · 1.875 cassette 30 Hz–10 kHz, −58 dB. 2-track: strong 3rd, big lows. C90: heavy low-end 3rd. FE90: cheap ferric. Toy: severely band-limited. 8-track Hi: top-end lift; Lo: mid/bass tilt.

**DSP approach (I):** `TubeStage` and `TapeStage` each expose `amount` as a blend parameter inside the nonlinearity (scale the nonlinear residual, not a wet/dry mix, so 200 % extrapolates). Emphasis = `LadderShelfFilter` before saturation and its exact inverse after. `OptoComp` with two release stages; LIMIT uses ~10× faster constants. Level compensation: measure in/out loudness slowly and expose as the suggested-trim indicator.

**Calibration presets (P):** Hifi 8-track `tbm:2 tpm:7 esl:-50` · Retro 2-track `tbm:2 tpn:50` · Warm 8-track `drv:25 tpm:9 oa:100 op:0 etl:12 etrm:3` · Larger than life `tbm:1 tpm:7 tpbi:50 oa:150 op:1 flp:2 ffh:10500 frsh:1.5 efl:160 ersl:4.8 esl:-80 efh:1000 ersh:-6 etrm:4.5` · All-around master `tpm:7 tboo:0`.

## A7. Tupe Wow → "Valve & Reel W"

**What it is (M):** A6 plus A5's wow/flutter tied to the selected tape machine, plus tape-speed scaling, a tape-drag performance control, and tube power-supply ripple. Three advanced pages (Filter+Cal, Emphasis, Wow/Ripple).

**Everything in A6, plus:**

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Tape Mode (extra option) | `tpm` | 2 Track Hi | adds 10 = Wow Only | Bypasses tape model, keeps wow. Preset values above 10 exist (P), so there may be unlisted modes; ignore. |
| Tube Ripple On/Off | `troo` | On | | |
| Tube Ripple Amount | `trpl` | 0 % | 0–100 | Supply ripple that modulates the audio; silent when input is silent; scales with Tube Amount. |
| Tube Ripple Filter | `trfl` | I Stage | 0 I Stage (CRC, brighter/buzzier), 1 II Stage (choke-fed CLC, smoother) | |
| Tape Wow On/Off | `twoo` | On | | |
| Tape Wow Amount | `twa` | 0 % (factory Default preset loads 2 %) | 0–100; presets mostly 0.5–36 | |
| Tape Wow Drag | — | Off | momentary | Slows tape while held; max 10 s then "runs out". |
| Tape Speed | `ts` | 1.00x | 0.5–2.9x (P) | Changes tone and wow rate, not pitch. Faster = brighter. |
| Tape Wow Speed | `tws` | 4.00 Hz | 0.45–8.55 (P) | Used when speed mode = Hz or tape mode = Wow Only. |
| Tape Wow Speed Mode | `twsm` | Tape | 0 Tape (follows mode + speed), 1 Hz | |
| Tape Wow Stereo Phase | `twsp` | 0° | 0–180° | In mono instances it offsets phase, to decorrelate several tracks. |
| Tape Wow Wet/Dry | `twwd` | 100 % | 0–100 | |
| Tape Wow Randomization | `twrnd` | 0 % | 0–150 (P) | 25 = normal transport variation; >50 = sticking/stretching. Independent of Wow Amount. Stereo Phase 180° fully unlinks the randomness. |
| Randomization Seed | — | 0 | | |
| AC Power Frequency | `acpf` | Auto | as A6 | Also sets ripple base frequency. |

**DSP approach (I):** Ripple = full-wave-rectified mains (100/120 Hz fundamental + harmonics) through a one-stage (CRC) or two-stage (CLC, 12 dB/oct steeper) low-pass, used as a gain/bias modulator on `TubeStage`, multiplied by a signal envelope so silence stays silent. Tape Speed scales HF corner, head-bump frequency and wow rate together. Drag = ramp read-speed toward zero over ~10 s with matching LPF sweep. Per-machine wow profile table (rate, wow:flutter ratio, randomness) keyed by `tpm`.

**Calibration presets (P):** same as A6; add Almost Lofi `tbm:1 tp:150 tpbi:25 tpn:63 twa:7 twrnd:25` · Pretty Lofi `tbm:3 tbbi:50 tp:150 tpm:1 tpn:70 trpl:3.7 trfl:1 twa:10 twrnd:50`.

## A8. LA-210 → "Freeway"

**What it is (M):** Free six-knob macro plugin combining A6's opto compressor, A2's "Chino" soft clip (plus its brickwall limiter), and the FE90 cassette model with tape-speed control from A7. Stereo only. Beta at time of reading (manual v3.14).

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Input | `in` | 0.0 dB | −6…+30 (P) | |
| Comp | `c` | 100 % | 0–200 (P) | Opto amount. Slider GR meter: midpoint ≈ 5 dB. |
| Clip | `cl` | 100 % | 0–200 (P) | Soft-clip amount. |
| Tape | `tp` | 100 % | 0–200 (P) | Tape saturation and wow together. |
| Tone | `t` | 100 % | 0–200 (P) | Tape speed: moves wow rate and frequency response. |
| Output | `out` | 0.0 dB | −9…0 seen (P) | |
| Speed Limit | `sl` | 65 | 25–99 (M) | Global intensity macro: 25 reduced, 65 standard, 99 maximum. |
| Ordering | `order` | Comp > Clip > Tape | 0 C>Cl>T, 1 C>T>Cl, 2 Cl>C>T, 3 Cl>T>C, 4 T>C>Cl, 5 T>Cl>C | |
| VU Meter Mode | `vumm` | DRIVE | DRIVE, GR, OUT | |

**DSP approach (I):** Instantiate `OptoComp`, `SoftClipLimiter` (Chino curve, brickwall on) and `TapeStage` (FE90) + `WowFlutter`. Speed Limit maps to a common drive multiplier (e.g. 0.5× at 25, 1× at 65, ~2× at 99).

**Calibration presets (P):** Hybrid workflow `in:5 c:127 tp:139 t:80 order:2` · Found a 4-track `in:6.5 c:163 cl:122 tp:173 t:67 order:2` · Gentle destruction `in:30 c:200 cl:135 tp:200 t:71 out:-4.5` · Gridlock `in:30 c:200 cl:200 tp:200 t:50 sl:99`.

## A9. Mega Pre → "Bad Pre"

**What it is (M):** The lo-fi front end of the reverb in C1 without the reverb: transistor clipping, emphasis filtering, primitive-converter degradation. Loud and destructive by design. Presale beta at time of reading; parameters may still change.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Filter Position | `fltp` | Pre-Drive | 0 Pre-Drive, 1 Post-Drive, 2 Emphasis | Emphasis = filter shapes only what hits the drive stages, compensated to flat. |
| Filter Target | `fltt` (I) | Wet | Wet, Dry, Wet & Dry | |
| Filter Range Low | `frl` | 125 Hz | 20–400 seen (P) | Low-cut corner. |
| Filter Slope Low | `fsl` | 0.0 dB(/oct) | −18…0 seen (P); use ±24 | Continuous slope; sign selects cut vs boost shelf (I). |
| Filter Range High | `frh` | 4.00 kHz | 2–20 kHz seen (P) | |
| Filter Slope High | `fsh` | 0.0 dB(/oct) | −21…+24 (P) | |
| Filter Scale | — | ±30 dB | | Display. |
| Warmth | `wrm` | 0 % | −100…+100 (P) | Frequency-dependent character of the saturation. |
| Shape | `shp` | 0 % | −100…+100 (P) | Transient-dependent character. |
| Analog Drive | `ana` | 25 % | 0–100 (P) | Hard-clipped-transistor style. |
| Digital Drive | `dig` | 25 % | 0–100 (P) | Reduced bit depth/headroom; in the reverb, 20 % ≈ 12 bits (M). |
| Dry Gain / Wet Gain | `dg` / `wg` (I) | 0.0 dB | ±24 | |
| Mix | `mix` | 100 % | 0–100 | |
| VU Meter Mode | — | DRIVE | DRIVE, OUT | |

**DSP approach (I):** `LofiConverter`. Analog: pre-emphasis (Warmth tilts it) → hard/soft clip with envelope-dependent knee (Shape: negative = clip sustains harder, positive = clip transients harder) → de-emphasis. Digital: gain into a fixed-point quantiser, bits ≈ 16 − 20×dig (so 20 % → 12 bit, 100 % → ~4 bit at reduced headroom with wrap/clip), optional sample-rate reduction without anti-aliasing.

**Calibration presets (P):** Analog lofi `ana:60 dig:0` · Parallel vocal exciter `frl:400 fsl:-9 frh:10000 fsh:6 ana:60 dig:0 wrm:-100 shp:-100 mix:60` · 1970s warmer `fltp:2 frl:50 fsl:-18 frh:16000 fsh:15 ana:55 dig:0 wrm:100 shp:-100` · Bad converter `fltp:2 frh:20000 fsh:24 ana:55 dig:55` · Digital lofi `ana:0 dig:60`.

---

# Part B — EQ and filters

## B1. Tiltshift → "Seesaw"

**What it is (M):** Tilt EQ with very gentle slopes (often under 1 dB/oct), a movable tilt range, perceptual loudness lock, and low/high cut filters with variable slope and resonance. Not built from two opposing shelves (M) — it aims for a near-linear spectral slope between the range points.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Tilt Gain | `tg` | 0.0 dB | ±16.5 seen (P); use ±18 | +6 = treble +6 dB and bass −6 dB (Standard mode). |
| Tilt Range Low | `trl` | 20 Hz | 10 Hz–10 kHz (P) | Tilt levels off below this. |
| Tilt Range High | `trh` | 20.0 kHz | 130 Hz–24 kHz (P) | Tilt levels off above this. |
| Tilt Loudness Mode | `tlm` (I) | Auto | Auto (loudness-matched), Standard (equal/opposite), Treble (bass fixed), Bass (treble fixed) | |
| Filter Range Low | `frl` | 4 Hz | 4 Hz–~1 kHz (P: 5–850) | −3 dB point at 0 dB resonance. Minimum = bypassed (M). |
| Filter Range High | `frh` | 24.0 kHz | 1.8–24 kHz (P) | Maximum = bypassed (M). |
| Filter Listen Low / High | — | Off | | Audition what each cut removes. |
| Filter Slope Low / High | `fsl` / `fsh` | 12.0 dB/oct | 6–24 seen (P); allow 6–48 | Continuous. |
| Filter Resonance Low / High | `frsl` / `frsh` | 0.0 dB | 0–9 seen (P); allow 0–12 | Boost at the corner. |
| Output Gain | `out` (I) | 0.0 dB | ±24 | |
| HQ Mode | `hq` | Off | | |

**DSP approach (I):** `TiltEQ`: N first-order shelf pairs with corners log-spaced from `trl` to `trh`, each contributing tg·2/N, giving an approximately straight line in dB vs log-f. Loudness modes: Standard pivots at geometric centre; Treble/Bass pin one end at 0 dB; Auto subtracts a K-weighted estimate of the tilt's loudness change (precompute as polynomial in tg, trl, trh for pink-noise input). `VarSlopeFilter` for the cuts.

**Calibration presets (P):** Brighter `tg:6` · Darker `tg:-6` · Warmer `tg:-6 trh:500` · Air `tg:7.5 trl:10000 trh:24000` · Sub love `tg:-6 trl:50 trh:130` · White→pink noise `tg:-16.5 trl:10 trh:24000` (≈ −3 dB/oct across 11 octaves — a direct check of the slope law).

## B2. Tone Control → "Bax"

**What it is (M):** Baxandall-inspired bass/treble shelves with slope control, variable low/high cuts, a "Master Air" filter, a Master Mix that scales EQ depth to 200 %, continuous minimum↔linear phase, and per-channel/M-S processing modes.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Bass On/Off, Gain, Freq, Slope | `boo`(I) `bg` `bf` `bs` | On, 0.0 dB, 200 Hz, 50 % | ±12 dB (P: ±6); 31–450 Hz (P); 0–100 % | Slope 0 % = transition over several octaves; 100 % = abrupt. |
| Treble On/Off, Gain, Freq, Slope | `too`(I) `tg` `tf` `ts` | On, 0.0 dB, 5.00 kHz, 50 % | ±12 dB (P: −7.5…+8.5); 500 Hz–12 kHz (P); 0–100 % | |
| Low Cut On/Off, Freq, Slope | `lc` `lcf` `lcs` | Off, 20 Hz, 24.0 dB/oct | 20–~500 Hz; 6–48 dB/oct (M) | |
| High Cut On/Off, Freq, Slope | `hc` `hcf` `hcs` (I) | Off, 20.0 kHz, 24.0 dB/oct | 6–48 dB/oct (M) | |
| Master Air | `ma` | 0 % | −100…+100 (M) | Mostly above 10 kHz but audible across the spectrum; −100 = pushed back/vintage, +100 = closer/modern. |
| Master Mix | `mm` | 100 % | 0–200 (M) | Scales Bass, Treble, Air. Does not affect the cuts. |
| Master Gain | `mg` | 0.0 dB | ±24 | |
| Processing Mode | `pm` | Stereo | 0 Stereo, 1 Left Only, 2 Right Only, 3 Mid Only, 4 Side Only | Untargeted channels pass through. |
| Processing Mode Listen | — | Off | | Solo the processed component. |
| Linear Phase | `eqp` | 0 % | 0–100 (M) | Applies to Bass, Treble, Air only. Requires HQ. Adds latency. |
| HQ Mode | `hq` | Off | | |

**DSP approach (I):** `BaxShelf` pair. Air: very wide high shelf centred ~20–40 kHz so its skirt reaches into the mids. Master Mix: scale each band's dB gain by mm/100. Linear phase: render the combined magnitude response to a linear-phase FIR (e.g. 4096 taps), then blend FIR and minimum-phase versions by interpolating the phase (min-phase reconstruction at fraction p), re-designing on parameter change with crossfade. Cuts via `VarSlopeFilter`, always minimum phase.

**Calibration presets (P):** Hi-Fi `bf:50 bg:4.5 bs:75 tf:10000 tg:6` · Old School `lc:1 lcf:40 lcs:12 bf:40 bg:-4.5 bs:75 tg:-4.5 ts:75 ma:-100 mm:200` · Everything Closer `bf:80 bg:3 bs:0 tf:1000 tg:3 ts:25 ma:50` · Modern Air `ma:100` · Max Air `ma:100 mm:200`.

## B3. Lohi → "Sweep"

**What it is (M):** Performance filter for sweeps: LO/HI/BP, continuously variable slope up to 96 dB/oct, resonance independent of slope, a filter mix that morphs rather than parallel-blends (no comb filtering), and an analog-modelled limiter/saturator.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Filter Type | `typ` | LO | 0 LO, 1 HI, 2 BP, 3 Off | |
| Filter Freq | `frq` | 2.00 kHz | 20 Hz–20 kHz (P: 80–3000) | |
| Filter Slope | `slp` | 18.0 dB/oct | 6–96 (M max; P: 6…96) | Continuous. |
| Filter Resonance | `res` | 6.0 dB | 0–18 (P) | Feedback-based; can ring. |
| Filter Mix | `fmix` (I; presets show `mix`) | 100 % | 0–100 | Morph unfiltered → filtered. |
| Lim/Sat On/Off | — | On | | |
| Lim/Sat Threshold | `thr` | 0.0 dB | 0…−24 (P) | |
| Lim/Sat Color | `clr` | 100 % | 0–200 (M) | As Faraday Color. |
| Output Gain | `out` | 0.0 dB | −6…0 seen (P) | After Lim/Sat. |
| Master Mix | `mix` | 100 % | 0–100 | |
| Lim/Sat Auto Gain | — | 0.0 dB | −20…0 (M) | Same rule as Faraday: closed-form from threshold; −20 = off. |
| Lim/Sat Stereo Link | — | Off | Off / On | |
| Filter Glide Time | — | 250 ms | 10 ms–several s | Full-range travel time for filter controls; clicks possible near 10 ms. |
| HQ Mode | `hq` | Off | | |

The preset key `mix` appears with values 90–92; which of the two mix controls it addresses is not determinable from the manual (I).

**DSP approach (I):** `VarSlopeFilter` realised as cascaded zero-delay-feedback one-poles (up to 16) with crossfade between adjacent orders for fractional slope; global feedback scaled to hit the requested resonance in dB at any slope. Filter Mix: interpolate the filter's coefficients toward all-pass/unity (morph cutoff to the band edge while fading resonance) instead of mixing signals. BP = HI and LO in series around `frq`. `XfmrLimSat` after the filter.

**Calibration presets (P):** Default low-pass `{}` (2 kHz, 18 dB/oct, 6 dB resonance) · 2-pole LP `slp:12` · Hot LP `slp:12 clr:200` · Gramophone `frq:1800 slp:96 res:18 thr:-11 clr:75 out:-4.5` · Steep digital LP `slp:96 res:0 clr:0` · One-pole LP `slp:6 res:0 clr:0` · 4-pole HP `typ:1 frq:630`.

---

# Part C — Space, time and modulation

## C1. Megaverb → "Bad Verb"

**What it is (M):** Deliberately lo-fi 1980s-style algorithmic reverb with four algorithms, analog/digital degradation woven into the reverb, and a gate/duck section with three detectors and five targets.

**Signal flow (I):** In → stereo crosstalk → predelay → [gate if target = Wet Pre] → lo-fi + reverb core (damping in loop) → filters → bass/treble width → [gate if Wet] → Wet Gain; dry path → [gate if Dry] → Dry Gain; Master Mix.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Verb Decay | `vd` | 4.0 s | 0.5–25 s (P); allow ramp to infinite | RT60. |
| Verb Predelay | `vpd` | 15 ms | 0–100+ ms (P); max = half note at 60 BPM = 2 s (M) | Fast changes pitch-shift (Doppler) — keep that. |
| Verb Predelay Sync | `vpdsyn` | Time | 0 Time, 1 Note, 2 Dotted, 3 Triplet | |
| Verb Predelay Note | `vpdb` | 0 | note index | Used when sync ≠ Time. |
| Verb Damping | `vdmp` | 0 % | −100…+100 (M) | + darker over time; − brighter over time. |
| Verb Mode | `vmo` | C | 0 A (quick, resonant), 1 B (weird, nonlinear), 2 C (smooth, cavernous), 3 D (larger cavern) | Early-reflection build-up grows A→D. |
| Filter Range Low | `frl` | 100 Hz | Off, 20 Hz–1.5 kHz (P) | Low cut on wet. |
| Filter Range High | `frh` | 2.90 kHz | 300 Hz–12 kHz (P), Off | High cut on wet. |
| Lofi On/Off | `lfoo` | On | | |
| Lofi Amount Analog | `lfa` | 25 % | 0–100 | Hard-clipped transistor style. |
| Lofi Amount Digital | `lfd` | 25 % | 0–100 | Lower bit depth and headroom inside the reverb; 20 % ≈ 12 bits. |
| Gate On/Off | `gtoo` | Off | | |
| Gate Time | `gtt` | 100 ms | 1–1000 (P) | Hold time. |
| Gate Time Sync / Note | `gtsyn` / `gttb` (I) | Time / 1/16 | as predelay | |
| Master Mix | `mix` | 50 % | 0–100 | Gate still acts on dry at 0 % if targeted. |
| Dry Gain / Wet Gain | `dg`(I) / `wg` | 0.0 dB | −inf…+12 | For throws. |
| Stereo Crosstalk | `sct` | 50 % | 0–100 | Pre-reverb L/R blend; 100 = mono feed. |
| Stereo Bias | `sb` | 0 % | −100…+100 (P) | Which side's early reflections arrive first. |
| Stereo Width Bass / Treble | `swb` / `swt` | 100 % | 0–200 (P) | Post-reverb. |
| Gate Mode | `gtmo` | Gate | 0 Gate, 1 Duck | |
| Gate Sensitivity | `gts` | 50 % | 0–100 | |
| Gate Attack Time | `gtat` | 2 ms | 0–1000 (P) | Slew when opening. |
| Gate Release Time | `gtrt` | 25 ms | 0–2000 (P) | Slew when closing. |
| Gate Range | `gtrn` | 72.0 dB | 6 dB…Inf | Attenuation depth. |
| Gate Detection | `gtst` (I) | Transient | 0 Transient (level-independent, relative change; stays open exactly Gate Time), 1 Classic (level threshold), 2 Dynamic (follows envelope, smooth) | |
| Gate Target | `gttg` | Wet | 0 Wet, 1 Wet Pre, 2 Dry, 3 Dry + Wet, 4 Dry + Wet Pre | |
| Gate Sidechain Source / Listen | — | Int. / Off | Int. / Ext. | |

**DSP approach (I):** Four FDN/allpass-loop topologies of increasing size with quantised, band-limited internals (run the core at ~24–32 kHz for the era's bandwidth). Mode B: add a level-dependent (nonlinear) feedback term. Digital lo-fi inside the loop: quantise the feedback path to (16 − 20×lfd) bits with reduced headroom so tails dissolve into noise. Analog lo-fi: hard clip at the input. Damping: shelving filter in the feedback path, sign-selectable. Transient detector: ratio of fast to slow envelope > f(sensitivity). Gate envelope: attack slew → hold (Gate Time) → release slew, depth = Range, inverted for Duck.

**Calibration presets (P):** Default C `{}` · Default A `vd:1 vpd:0 vmo:0` · Default B `vd:2 vpd:0 vmo:1 sb:42` · Default D `vd:8 vmo:3 sb:-66` · Bright C `vpd:15 vdmp:-50 frh:5800` · Dark A `vd:1 vpd:0 vdmp:50 vmo:0 lfa:0 swb:150`.

## C2. DC19 → "Throw"

**What it is (M):** Dual delay (A and B) built to be performed: glide between times like a moving tape head, per-note quantise buttons, ping-pong routing, tape and filter in the feedback loop, spring reverb, binaural panning, and momentary macros. Zero latency. Range 3 ms–8 s in MS mode; 128th to whole note when synced (M, product page). I/O: mono→stereo, stereo.

**Signal flow (M, simplified):** Input selectors (L/R/Sum) → Delay A and Delay B → each feedback loop passes soft limiter → tape → filter → back to input. Ping Pong A: A's output feeds B's input. A+B: cross-coupled. Outputs → panners (level ↔ binaural) → spring (optionally also on dry) → mix.

### Primary

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| A: On/Off, B: On/Off | `aoo`(I) / `boo` | On | | Gates the *input* only; feedback keeps running (delay throws). |
| A: Time / B: Time | `at` / `bt` | 900.0 / 500.0 | 0–1000 | Thousandths of the tempo unit (quarter note, or the MS value). |
| A/B: Quantization | `aq` / `bq` | 100 % | 0–100 | Pull toward the enabled note grid. |
| A/B Quantize buttons ×10 each | `aq32 aqt16 aqd32 aq16 aqt8 aqd16 aq8 aqtq aqd8 aqq` (and `bq…`) | Off | | 32nd, trip 16th, dot 32nd, 16th, trip 8th, dot 16th, 8th, trip quarter, dot 8th, quarter. Enabled buttons define the snap grid. |
| Ping Pong | `pong` | Off | 0 Off, 1 A, 2 A+B | |
| A/B Time Sync | `abts` | 0 % | 0–100 | 0 = B follows A; 100 = independent. |
| Tempo Mode | `t-mo` | BPM Sync | 0 BPM Sync, 1 BPM Free, 2 MS | |
| Tempo BPM / Tempo MS | `t-bpm` / `t-ms` | 120.0 / 500 ms | 30–300 / 100–2000 seen (P) | |
| Tempo Multiplier Discrete / Continuous / Mode | `t-mul-d` / `t-mul-c`(I) / — | 1 / 1.00x / Discrete | discrete index 0–4 seen (P) | Scales the tempo unit. |
| Spring Amount | `sa` | 0 % | 0–100 | |
| Feedback | `fb` | 50 % | 0 to >100 % (M) | >100 = infinite, bounded by the loop's soft limiter. A and B decay times are RT60-matched when their times differ. |
| Output Gain | `og` | 0.0 dB | | |
| Mix | `mix` | 50 % | 0–100 | |
| Macros (momentary; Shift-click latches) | — | Off | Kill All (mute + clear buffers), Kill Feedback (clear feedback, keep buffer), Infinite Hold, Spring Hold (spring 100 %, all audio through it) | |

### Advanced

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Tape On/Off, Amount | `tapeoo`(I) / `tape` | On, 100 % | 0–200 (P) | In the feedback loop. |
| Tape Lofi | `tapelf` | 0 % | 0–200 (M) | 0 = 30 IPS reel, 66 = 7.5 IPS warm, 133 = 4-track deck, 200 = worn consumer cassette; blends in between. |
| Tape Wobble | `tapew` | 0 % | 0–200 (P) | Woozy, sporadic modulation (less regular than wow/flutter). |
| Tape Wobble Stereo | `tapews` | On | | Off = same wobble on both. |
| Filter On/Off, Amount, Freq | `foo` / `fa` / `ff` | On, 25 %, 500 Hz | 0–100 %; 20 Hz–20 kHz | Amount: wide → narrow/resonant. Freq at minimum = pure high cut, at maximum = pure low cut. Loop gain is compensated so decay time stays constant. |
| Dry Pan | `dryp` | 0 % | ±100 | |
| Pan Link A/B | `panl` | On | | Mirrors B's panner; links input modes and output gains. |
| A: / B: Input Mode | `aim` / `bim` | Left / Right | A: 0 L, 1 R, 2 Sum · B: 0 R, 1 L, 2 Sum | |
| A: / B: Panner | `apan` / `bpan` | −100 % / +100 % | ±100 | |
| A: / B: Output Gain | `aog` / `bog` | 0.0 dB | −15…+6 (P) | Post-feedback. |
| Pan Binaural Amount | `panbi` | 0 % | 0–100 | 0 = level pan; 100 = ITD + frequency-dependent ILD. |
| Pan Spread | `pansp` | 0 % | 0–100 | Diffuses position. |
| Glide On/Off, Time, Mode | — / `g-t` / `g-mo` | On, 1.000 s, Relative | 0 Relative (time for full range; smaller moves take proportionally less), 1 Absolute | Off = click-free jump (crossfade), no pitch glide. |
| Spring On/Off, Add Dry, Decay, Decay Mode | — / `sp-ad` / `sp-d` / `sp-dm` | On, Off, 50 %, Auto | 0 Auto (follows Spring Amount), 1 Manual | |
| HQ Mode | `hq` | Off | | Smoother glides. |

**DSP approach (I):** `GlideDelay` ×2 (8 s buffers). Glide = slew the read position (pitch bends); jump = dual read heads crossfaded. Quantise: target = lerp(raw, nearest enabled grid value, q). Loop: tanh soft limiter → `TapeStage` morphing across four voicings by `tapelf` → band-pass whose Q rises with `fa`, with loop gain normalised to the filter's peak. Feedback gain per line g = 10^(−3·T/RT60) with shared RT60. Wobble: sum of slow random walk + occasional dips. Spring: dispersive allpass chain (chirp) + short feedback delay; 2–3 springs detuned. Binaural pan: reuse Panpot's delay + spectral modules.

**Calibration presets (P):** Dots `bt:500 aqd32:1 aqd16:1 aqd8:1 bqd32:1 bqd16:1 bqd8:1` · Free delay `bt:500` · Classic ping pong `at:650 bt:650 pong:1 fb:65 aim:2 bim:2` + 8th/dotted quantisers · 16th slapback `at:200 bt:300 t-ms:100 fb:0 tape:150 fa:50 ff:1000 aim:2 aq16:1 bq16:1` · Spring doubler `at:551.5 abts:100 bt:407.9 t-mo:2 t-ms:100 sa:30 fb:0 tape:50 tapelf:200 tapew:50 aim:2 aog:-3 sp-dm:1` · Garbage tape loop `at:500 pong:2 t-mo:2 t-ms:2000 t-mul-d:0 sa:50 fb:52 mix:100 tape:150 tapelf:200 tapew:200 fa:65 ff:2000 apan:0 aog:-6 g-t:2000 g-mo:1`.

## C3. Lossy → "Kbps"

**What it is (M):** Real-time emulation of low-bitrate codec artefacts, packet loss and clock jitter, with band filters and an early-digital-style reverb. Explicitly not modelled on any specific codec.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Verb Position | `vp` | Pre | 0 Pre, 1 Post (relative to loss + filter) | Pre = reverb gets "lossified". |
| Verb Amount | `va` | 0 % | 0–100 | |
| Verb Decay | `vd` | 100 % | 0–200 (M) | |
| Filter Mode | `fm` | Norm. | 0 Normal (band-pass), 1 Invert (band-reject) | |
| Low Cut Freq / High Cut Freq | `lcf` / `hcf` | 20 Hz / 20.0 kHz | 20–~900 Hz / 630 Hz–20 kHz (P) | |
| Filter Slope | `fs` | 24.0 dB/oct | 6–96 (P) | Both cuts. |
| Loss Mode | `lm` | Standard | 0 Standard, 1 Inverse (only what Standard discards), 2 Phase Jitter, 3 Packet Repeat, 4 Packet Loss, 5 Standard + Packet Loss, 6 Standard + Packet Repeat | |
| Loss Amount | `ls` | 0 % | 0–100 | |
| Loss Speed | `sp` | 100 % | 0–100 (P) | Slow = spectral smear; fast = garbled. |
| Loss Gain | `gn` | 0.0 dB | −6…+12 (P) | |
| Master Mix | `mix` | 100 % | | |
| Auto Gain | `ag` | 0 % | 0–100 | Restores level lost to discarded content. |
| Gate Threshold | `gt` | −96.0 dB | −96…−36 (P) | Silences below threshold. |
| Stereo Mode | `sm` | Stereo | 0 Stereo, 1 Joint Stereo, 2 Mono | |
| Weighting | `w` | Perceptual | 0 Perceptual, 1 Flat | Which bins get dropped first. |

**DSP approach (I):** STFT/MDCT frame processor (e.g. 2048-point, 50 % overlap; Speed maps to hop/frame size and how fast the mask updates). Standard: per frame, keep only bins above a masking threshold; threshold rises with Loss Amount; Perceptual weighting applies an ATH/Bark curve, Flat uses raw magnitude; quantise survivors coarsely. Inverse: output the complement. Phase Jitter: randomise bin phases / jitter frame timing. Packet Loss: zero whole frames with probability ∝ amount; Packet Repeat: replace them with the previous frame. Joint stereo: process M/S. Reverb: small Schroeder/"Keith Barr"-style allpass-loop reverb. Frame-size latency is unavoidable — report it.

**Calibration presets (P):** 128 kbps `ls:8 hcf:16000 sm:1` · 96 `ls:15 hcf:16000 sm:1` · 64 `ls:25 hcf:16000 sm:1` · 32 `ls:50 hcf:16000 sm:1` · Digital garbage `ls:100 ag:100` · Singing glasses `ls:100 sp:0 lcf:125 hcf:2000 fs:12 ag:100` · Cellphone muzak `ls:65 sp:60 gn:3 lcf:500 hcf:3150 fs:96 sm:2 gt:-36 ag:50`.

## C4. Trem Control → "Shake"

**What it is (M):** Tremolo with continuous wave/bias/symmetry shaping, nine tremolo types including harmonic and M/S, swing, stereo phase, and a tube summing stage.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Rate Mode | `rmd` | Hz | 0 BPM, 1 Hz (I) | |
| Note | `n` | 1/4 | same 16-step table as A5 | |
| Tempo | `tmp` | 120.0 | | |
| Tempo Sync | `sync` | Synced | Manual / Synced | |
| Rate | `rt` | 4.00 Hz | 0.5–20 (P) | |
| Rate Multiplier | `rmt` | 1x | enum of multiples | Applies in both modes. |
| Depth | `dp` | 100 % | 0–100 | 100 = full on ↔ full off. |
| Wave | `wv` | 50 % | 0 triangle – 50 sine – 100 square | |
| Bias | `bs` | 50 % | 0–100 | Pulse-width-like: 0 leans toward off, 100 toward on. |
| Symmetry | `sym` | 50 % | 0–100 | 0 = fast rise/slow fall; 100 = slow rise/fast fall (sawtooth extremes). |
| Tube Color | `tc` | 100 % | 0–200 | 0 fully clean. Meter shows THD up to 13 %. |
| Trem Type | `tt` | Standard | 0 Standard, 1 Harmonic, 2 Deep Harmonic, 3 Bass, 4 Treble, 5 Air, 6 Mid/Side, 7 Mid Only, 8 Side Only | 6–8 stereo only. |
| Phase Offset | `po` | 0° | 0–360° | 0 = loudest point on the downbeat. |
| Stereo Phase | `sp` | 0° | 0–360° (P) | 180 = auto-pan. |
| Swing | `swg` | 0 % | −100…+100 | +: every second pulse shorter; 25 = jazz swing. |
| Volume Comp | `vc` | On | | Keeps RMS roughly constant vs depth. |
| Tube Noise Gain | `tng` | 0.0 dB | −96… | Only when Tube Color > 0. |
| Input Trim / Output Trim | `in`(I) / `out` | 0.0 dB | | Around the tube stage. |
| HQ Mode | `hq` | Off | | |

**DSP approach (I):** LFO phase accumulator with swing warp (alternate cycle lengths (1±s)), symmetry warp (piecewise-linear phase), then shape function morphing triangle→sine→square (e.g. sin raised through a variable-slope sigmoid), then bias as a power-law on the unipolar LFO. Standard: gain = 1 − depth·(1 − lfo). Harmonic: split at ~700–800 Hz with complementary filters and modulate bands in anti-phase; Deep Harmonic: steeper split + all-pass phase motion. Bass/Treble/Air: modulate only one band. M/S types: apply to M and S in anti-phase or individually. `TubeStage` after summing.

**Calibration presets (P):** Triangle `wv:0` · Sawtooth `wv:0 sym:100` · Square `wv:100` · Slow auto-pan `rt:0.5 wv:0 sp:180` · Fast stereo wobble `rt:8 sp:180` · Stereo chops `rt:6 sym:0 bs:35 sp:180` · Wurli `rt:6.6 dp:30 sym:40 bs:55 tng:-96`.

---

# Part D — Stereo field

## D1. Midside Matrix → "Matrix"

**What it is (M):** Free utility: M/S encode/decode, mid and side gain with mute, L/R flip, large goniometer. Stereo only.

| Parameter | Key | Default | Options |
|---|---|---|---|
| Mid On/Off, Mid Gain | `moo` / `mg`(I) | On, 0.0 dB | Off = mid muted |
| Side On/Off, Side Gain | `soo` / `sg` | On, 0.0 dB | Off = side muted |
| Input Mode | `im` | L \| R | 0 L\|R, 1 M\|S |
| Output Mode | `om` | L \| R | 0 L\|R, 1 M\|S |
| Flip L/R | `flr` | L \| R | 0, 1 = swapped |

**DSP (I):** `MSMatrix`; smooth all gains; mode switches crossfade. **Presets (P):** Wide `sg:6` · Narrow `sg:-6` · Mono `soo:0` · Side only `moo:0` · L/R→M/S `om:1` · M/S→L/R `im:1`.

## D2. Midside → "Mid/Side"

**What it is (M):** Full M/S processor: per-component gain, tilt EQ (from B1), solo/mute, pan; six stereo-width modes; frequency-selective mono-ing of the low end with bass makeup. Stereo only.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Mid On/Off, Gain, Tilt Gain, Solo, Mute | — / `mg`(I) / `mt` / — / `mm`(I) | On, 0 dB, 0 dB, Off, Off | tilt ±6 seen (P) | Muting mid = hear sides in place. |
| Side On/Off, Gain, Tilt Gain, Solo, Mute | — / `sg`(I) / `st` / — / `sm`(I) | On, 0 dB, 0 dB, Off, Off | | Side Solo places sides in the centre (out-of-place solo). |
| Stereo Width | `sw` | 100 % | 0–200 | 100 = unchanged in every mode. After mid/side sections. |
| Stereo Width Mode | `swm` | Standard | 0 Standard (0 = mono, 200 = sides +6 dB), 1 Natural, 2 Shuffler A (< 320 Hz), 3 Shuffler B (< 640 Hz), 4 Shuffler C (< 1250 Hz), 5 M/S Blend (0 = all mid, 200 = all side) | Natural: narrowing hits lows hardest; widening leaves lows grounded. |
| Mono Below On/Off, Listen | — | On, Off | | Listen = hear the removed side content. |
| Mono Below Strength | `mbs` | 100 % | 0–100 | 0 off → ~50 gentle shelf → 100 steep low cut on sides. |
| Mono Below Freq | `mbf` | 4 Hz | 4–500 Hz (P: 63–500) | Default 4 Hz ≈ inactive. |
| Mono Below Bass Makeup | `mbb` | 0 % | 0–100 | Boosts mid bass to replace what left the sides. |
| Input Mode / Output Mode / Flip L/R | `im` / `om` / `flr` | L\|R | as D1 | |
| Mid Pan / Side Pan / Pan Link | — | 0 %, 0 %, Off | ±100 | Linked = ordinary balance control. |
| Mid Tilt Range Low / High | `mtrl` / `mtrh` | 250 Hz / 20.0 kHz | up to 24 kHz (P) | |
| Side Tilt Range Low / High | `strl` / `strh` | 250 Hz / 20.0 kHz | | |
| Mid / Side Tilt Loudness Mode | `mtal`(I) / — | Treble | Auto, Standard, Treble, Bass | Note default differs from B1 (Treble, not Auto). |
| Advanced Tilt Link | — | On | | Links mid and side tilt range/mode. |

**DSP approach (I):** Standard width: S × (sw/100). Natural: frequency-dependent S gain — below ~300 Hz narrow faster / widen slower. Shufflers: apply a low-shelf to S whose gain follows `sw` with the stated corner. Mono Below: high-pass on S, slope and depth morphing with Strength (first-order shelf → 24 dB/oct cut); Bass Makeup: add the removed S energy as a level-matched low-shelf on M (compute from running band energies).

**Calibration presets (P):** Wide `sw:200` · Wide + mono bass `sw:200 mbf:125 mbb:50` · Narrow natural `sw:50 swm:1` · Expansive `sw:150 swm:3` · "Exciting" master `mt:1.5 sw:125 swm:2 mbf:100 mbb:100`.

## D3. Panpot → "Four-Way Pan"

**What it is (M):** One Master Pan driving four independent panning cues: level, inter-channel delay, spectral (head-shadow), and constant phase shift. I/O: mono→stereo, stereo.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Master Pan | `mp` | 0 % | ±100 | Nothing happens at 0. |
| Level Pan On/Off, Amt, Flip | — / `lpa` / `lpf`(I) | On, 100 %, L\|R | 0–100 | |
| Level Pan Mode | `lpm` | Stereo | 0 Stereo (balance), 1 Dual Mono (hard pan folds the far channel across) | |
| Delay Pan On/Off, Amt, Flip | — / `dpa` / `dpf` | On, 0 %, L\|R | 0–100 | Sidedness without level change. |
| Delay Pan Mult | `dpm` | 1x | 1x ≈ 0.7 ms max, 2x 1.4, 4x 2.8, 8x 5.6, 16x 11.2, 32x (M) | 1x matches human ITD. |
| Spectral Pan On/Off, Amt, Flip | — / `spa` / — | On, 0 %, L\|R | 0–100 | HF steered toward pan side; bass stays centred. |
| Phase Pan On/Off, Amt, Flip | — / `ppa` / — | On, 0 %, L\|R | 0–100 | Constant inter-channel phase shift. |
| Phase Pan Mult | `ppm` | 1x | 0 = 1x (90°, mono-compatible), 1 = 2x (180°, not) | |
| Left / Right Trim | — | 0.00 dB | | Pre-pan. |
| Left / Right Polarity | — | Normal | Normal / Inverted | |
| Flip L/R | — | L\|R | | |
| Stereo Width | — | 100 % | 0–200 | |
| Level Pan Law | — | −3.0 dB | Stereo Balancer, −2.5, −3.0, −4.5, −6.0 dB | |
| Level Pan Vol Comp | — | On | | No level drop at centre. |
| Pan Glide Time | — | 250 ms | ≥ 10 ms | Hard-left→hard-right travel time. |

**DSP approach (I):** Level: gain pair from chosen law. Delay: fractional delay on the far channel, ≤ 0.7 ms × mult × |pan| × amt. Spectral: high-shelf cut on the far channel (corner ~1.5 kHz, up to ~−10–15 dB) and small complementary lift on the near, scaled by pan × amt. Phase: Hilbert-style all-pass pair giving ±45° (1x) or ±90° (2x) per channel at full pan.

**Calibration presets (P):** Standard −50 `lpa:100 mp:-50` · Dual mono −100 `lpa:100 mp:-100 lpm:1` · Lifelike −50 `lpa:0 dpa:100 spa:100 mp:-50`. Other families seen by key only: phase-only (`ppa:100`, `ppm:1`), artificial delay (`dpm:4`), diffuse (`lpa:15 dpa:15`).

## D4. CanOpener Studio → "Speakers"

**What it is (M):** Headphone crossfeed for monitoring (bypass before bouncing), with Baxandall bass/treble (from B2), monitor-controller functions, loudness compensation tied to output gain, soft start, safe gain, dither. Linear processor — no room simulation. Stereo only.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Crossfeed Amount | `amt` | 100 % | 0–150 (M) | 0 = untouched; 150 = closest to real speakers. |
| Crossfeed Angle | `ang` | 60° | 0–90° (I; P: 45–75) | Speaker angle; < 30° in front, > 45° more enveloping. Affects crossfeed only. |
| Bass Gain / Treble Gain | `bg` / `tg` | 0.0 dB | ±7.5 seen (P) | |
| L/R Balance | `bal` | 0 % | ±100 | True balance: never adds gain; ±100 silences one side. |
| Mono / Flip L/R / Polarity (right ch.) / Dim | `mno` / — / `pol` / `dim` | Off | | Mono + Polarity = sides only. |
| Output Gain | — | 0.0 dB | | |
| Compensation | — | 100 % | 0–200 (I) | Equal-loudness EQ scaled by Output Gain; inactive at 0 dB. |
| Crossfeed Realism | `cr` | Hyperrealistic | 0 Hyperrealistic (delay + spectral model), 1 Realistic (simple delay), 2 Standard (no delay; perfectly flat summed response) | |
| Bass Freq / Treble Freq | `bf` / `tf` | 250 Hz / 2.00 kHz | 63–350 / 1–12.5 kHz (P) | |
| Mid Gain / Side Gain | — | 0.0 dB | | |
| Soft Start Time | — | 250 ms | | Fade-in when playback starts. |
| Dim Level | — | −20.0 dB | | |
| Safe Gain | `sg` | Off | | Lowers output so EQ/crossfeed can never clip. |
| Dither | `d` | Off | | 24-bit, for direct-to-DAC use. |
| HQ Mode | `hq` | Off | | ~50 ms latency. |

**DSP approach (I):** `Crossfeed`: far-ear path = low-pass (~700 Hz first-order, level set by Amount) + ITD delay from angle (≈ 0.26 ms at 60°, Woodworth formula) in Realistic/Hyper; Hyper adds head-shadow shelving and a pinna-ish notch; near-ear path gets the complementary filter so mono content stays flat. Standard: no delay, power-complementary filters. Compensation: ISO 226-derived low/high shelves whose gain ∝ (−OutputGain). Safe Gain: static attenuation = worst-case gain of EQ + crossfeed.

**Calibration presets (P):** Default `{}` · Lifelike `amt:150 ang:45` · Modern music `amt:75` · Wide soundfield `amt:50 ang:75` · No delay `cr:2` · Mix engineer `sg:1 d:1 hq:1` · Bass boost `bg:6 bf:80`.

---

# Part E — Utilities

## E1. Loudness → "Target"

**What it is (M):** Free gain utility with LUFS/RMS/peak/true-peak metering over three windows, a target, and "Apply" buttons that snap the trim to hit it; click-free mute/solo/polarity/mono; auto L/R balancing to 0.01 dB; separate up/down glide times for the fader.

| Parameter | Key | Default | Range / options | Behaviour |
|---|---|---|---|---|
| Target LUFS / RMS / Peak / True Peak | `tl` / `tr` / `tp` / `ttp` | −23.0 LUFS / −24.0 dBFS / 0.0 dBFS / 0.0 dBTP | | Only the one matching Meter Type is used. |
| Meter Type | `mt` (I) | LUFS | LUFS, RMS, Peak, True Peak | |
| Measurement Window | `mw` | Short Term | 0 Momentary, 1 Short Term, 2 Long Term | Momentary: 150 ms (peak/TP), 300 ms (RMS), 400 ms (LUFS). Short: 1 s (peak/TP), 3 s (LUFS/RMS). Long: integrated (LUFS/RMS) or max (peak/TP). |
| Trim Gain | — | 0.0 dB | | The fader. Indicator shows the gain needed to hit target. Clip light on long-term true peak > 0. |
| Apply Momentary / Short Term / Long Term | — | Off | momentary | Sets trim to the suggested value for that window. |
| Top Bar Readout | — | True Peak (LT) | Peak (LT), True Peak (LT), Max LUFS (M), Max LUFS (ST), Loudness Range | |
| Gain Range / Time Range / Time Direction | `gr` / `tmr` / — | −48 dB / 5 s / LTR | | Graph display. |
| Left/Right Link | — | Off | | |
| Left & Right: Polarity, Solo, Mute, Trim | `lp` `ls` — — / `rp` `rs` — — | Off, Off, Off, 0.00 dB | | |
| Mono Sum | `ms` | Off | | |
| Balance Measurement Window | `bmw` | ST | 0 ST (3 s RMS), 1 LT (integrated RMS) | |
| Apply Balance Short Term / Long Term | — | Off | momentary | Adjusts L/R trims to balance. |
| Balance Range | — | ±Inf dB | | Display. |
| Reset On Apply / Reset On Playback | — | On / On | | |
| Metering Playback Only / UI Only | — | Off / Off | | |
| Metering Ignore Silence | — | On | | Long-term meters pause below ≈ −192 dBFS. |
| Metering Offset | — | 0.00 dB | | |
| Metering Units | — | Absolute | Absolute (LUFS), Relative (LU vs target) | |
| Crest Factor Units | — | dB (AES17) | Ratio (peak/RMS; sine = 1.414), dB (AES17; sine = 0 dB) | |
| Trim Up / Down Glide Time | — | 150 ms / 150 ms | ≥ 10 ms; 10 ms = no glide | |

Preset key `ap:1` appears in the broadcast presets; its control is not identifiable from the manual (I).

**DSP approach (I):** `LoudnessMeter` per BS.1770-4 with gating for integrated; LRA per EBU 3342; true peak via 4× oversampling. Colour bands (M): LUFS/RMS green/yellow/red at ±2/±4/±12 dB from target; peak modes green below −6, yellow below 0, red above 0 relative to target. Gain smoothing: asymmetric linear ramp using the two glide times. Summary page: all measurements + crest factor, copyable as text.

**Calibration presets (P):** Mastering starter `tl:-12 tr:-12 tmr:2 mw:2 bmw:1` · Textbook `tl:-14 tr:-14 tp:-1 ttp:-1 tmr:2 mw:2 bmw:1` · EBU R128 `tr:-23 tp:-1 ttp:-1 tmr:3 ap:1` · ATSC A/85 `tl:-24 tr:-24 tp:-2 ttp:-2 tmr:3 ap:1`.

## E2. Good Dither → "Dither"

**What it is (M):** Mastering dither with perceptual noise shaping tuned per bit depth and sample rate, auto blanking, a 32-bit bit-scope and a noise-shaping curve display. Goes last in the chain. I/O: mono, stereo.

| Parameter | Key | Default | Options | Behaviour |
|---|---|---|---|---|
| Bit Depth | `bd` | Pass Thru | 0 8 Bit, 1 12, 2 16, 3 20, 4 24, 5 32, 6 Pass Thru | |
| Dither Amount | `da` (I) | Optimal | None, Low (leaves some quantisation distortion/modulation), Optimal, High (eliminates it fully; slightly higher floor) | |
| Auto Blanking | — | On | | Stops dithering after 500 ms of digital silence. Indicator green = dithering. |
| Noise Shaping | `ns` | Optimal | 0 Optimal (picks per bit depth + sample rate), 1 None (flat TPDF), 2 Low, 3 Medium, 4 High | Perceived noise reduction / highest peak vs flat TPDF (M): Low 4.5 dB / 10 dB · Medium 6 dB / 16 dB (the product page gives the same figures for "Optimal") · High 8 dB / 24 dB. |

**DSP approach (I):** TPDF dither scaled by Amount (Low ≈ 0.5 LSB RPDF, Optimal ≈ 1 LSB TPDF-equivalent with shaping, High = full 2 LSB p-p TPDF) → quantise → error-feedback noise shaper. Design three FIR/IIR error filters per sample-rate family (44.1/48, 88.2/96, 176.4/192) against an inverse F-weighting / ATH target, constrained to the stated peak ceilings (10/16/24 dB) — that constraint is what keeps them "smooth". Bit-scope: OR/activity-count of each of 32 bits per block.

**Calibration presets (P):** CD master `bd:2` · CD light shaping `bd:2 ns:2` · CD low noise `bd:2 ns:4` · CD flat `bd:2 ns:1` · 24-bit `bd:4` · 24-bit flat `bd:4 ns:1`.

---

# Appendix

## Coverage and gaps

- All 22 plugins on goodhertz.com/plugins were read: each product page and each manual (HTML edition, v3.15; LA-210 at v3.14 beta; Mega Pre beta). Each manual page offers a PDF download of the same content; the HTML was used.
- Factory presets: the manuals publish settings links for every preset (roughly 600 across the catalogue). This spec carries a calibration subset per plugin and the value ranges observed across *all* presets. Full transcription of every preset is a follow-up job per plugin at build time.
- Not available from any public source read: true slider limits for most controls, internal algorithms, time constants. Everything in a "DSP approach" paragraph is a design proposal.
- Keys marked (I) with no preset evidence are placeholders — rename freely; nothing external depends on them.
- Surround support (VCME family) is out of scope for the first build.

## Source pages

One manual and one product page per plugin, at `https://goodhertz.com/<slug>/manual/` and `https://goodhertz.com/<slug>/`:

`vulf-comp`, `vcme`, `vcme-soft-clip`, `faraday-lim`, `wow-ctrl`, `tupe`, `tupe-wow`, `la-210`, `mega-pre`, `tiltshift`, `tone-ctrl`, `lohi`, `megaverb`, `dc19`, `lossy`, `trem-ctrl`, `midside-matrix`, `midside`, `panpot`, `canopener-studio`, `loudness`, `good-dither`.
