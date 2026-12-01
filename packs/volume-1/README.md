# Volume 1

Tilt EQ, Color Limiter, Tube Tape, Dual Delay and Drum Gate. All five are generated from parameter tables
by the shared shell in `core/`. Source files and build targets keep their working names
(Seesaw, Iron, ValveReel, Throw, DrumGate).

## Shared behaviour

- **On** is a 15 ms crossfade; fully off, the audio is passed through untouched (bit-exact).
- Hidden **Input Trim / Output Trim** (`ppig`, `ppog`) sit before and after everything.
- Continuous controls are smoothed. Routing and model switches dip the output for about 4 ms
  on each side of the change instead of clicking.
- **Settings strings**: `key=value&key=value`, only non-default values; the older
  `key:value/key:value` also parses. "Copy settings" / "Paste settings" in every window.
  Parameter IDs are the keys.
- Any block size gives identical output; every time constant is in seconds and converted in
  `prepare(sampleRate)`; no allocation in `process`. All four report zero latency.

## What each chain does

All DSP here is original. Values with no published basis are design choices to tune by ear.

**Tilt EQ.** Eight first-order shelves, log-spaced between Range Low and Range High, sum to a
near-straight line in dB per octave (a 33 dB span over 10 Hz to 24 kHz measures -2.9 dB/oct).
Loudness modes: Standard (equal and opposite), Treble (bass fixed), Bass (treble fixed), Auto
(offset that keeps K-weighted pink noise at the same loudness). Low and high cuts: 6 to 48
dB/oct continuous, by blending Butterworth cascades of neighbouring order; -3 dB at the corner
at every slope; resonance is a bell at the corner. The cut at the end of its range is off.

**Color Limiter.** Feed-forward limiter with a 6 dB knee and ratios 2 / 4 / 8 / 20. The detector is split
at 250 Hz with separate attack and release per band; Warmth re-weights the bands and scales
the times (it is not an EQ). A slower second stage lengthens release after sustained limiting.
Color drives an input and an output transformer stage (bass-weighted odd saturation), harder
as the threshold drops; above 100 % the cores are driven up to 2.5x harder. Auto Gain is
`-threshold * (1 - 1/ratio) * (1 + auto/20)`: never derived from the signal. Left/Right or
Mid/Side linking with side detector gain. External sidechain bus.

**Tube Tape.** Drive and Calibration set the level into the models and are taken back out
afterwards. Nine tube voicings (asymmetric shaper with bias, bass weighting, sag) and ten tape
voicings (band limits from the published machine specs, head bump, odd saturation, level-
dependent high-frequency loss, hiss and mains hum). Amounts: 0 to 100 % blends the stage in,
100 to 200 % drives it up to 2.5x harder. Opto: COMP (3:1, reduction tops out near 14 dB) or
LIMIT (12:1, about ten times faster), at PRE / BTW / POST, or SAT, which compresses only what
feeds the saturators and undoes the gain after. Tone filter: low and high bands whose slope
runs from shelf boost through shelf cut to a true 12 dB/oct cut. Emphasis: the same shape as
shelves only, applied before the saturators and exactly inverted after (flat to 0.0001 dB with
the saturators off).

**Dual Delay.** Two mono delay lines, 3 ms to 8 s. Time is 0 to 1000 thousandths of the tempo unit
(a quarter note, or the MS value) times the multiplier, pulled toward the enabled note buttons
by Quantize. Glide slews the read head (pitch bends); with glide off, a second head crossfades
in. The write side of each loop runs soft limiter, tape (lo-fi morphs from a wide clean machine
to a worn cassette) and a band filter whose gain is normalised so it never lengthens decay.
With unequal times B's feedback is scaled so both lines share one RT60. Ping-pong A and A+B.
Panners blend level panning with a binaural model (0.66 ms delay and head shadow). Spring:
long allpass chains inside two feedback delays per side. Kill All, Kill Feedback, Infinite
Hold and Spring Hold are switches to automate or click.

**Drum Gate.** A gate for close drum mics. Source (Kick, Snare, Rack Tom, Floor Tom, Hi-Hat,
Overheads, Room, Any Source) is also the preset list: picking one on the meter's black plate loads
threshold, range, attack, hold, release, hysteresis and key filters for that source. The key is
the input (or the external sidechain) through 24 dB/oct high and low pass filters; its level is a
peak detector that holds 15 ms (so a 33 Hz kick does not chatter) and then falls with 10 ms. The
gate opens at Threshold, stays open while the key is within Hysteresis below it, counts down Hold,
then closes. Attack is a linear ramp up to unity; Release falls by the whole Range, evenly in dB,
over the release time. Listen plays the filtered key. Zero latency: there is no lookahead.

Learn listens to at least 4 s of signal and 8 hits (at most 10 s), then:
- the floor is the level the key sits above 80 % of the time;
- each onset (the key jumping 9 dB over a reference that rises slowly) records its peak and the
  times it takes to fall each further 6 dB;
- the peaks are split in two by the largest between-group variance; if the two groups are at
  least 6 dB apart the lower one is bleed, otherwise every peak is the source;
- Threshold sits between the loudest bleed and the quietest hit, at a point set by the source
  (lower for snare so ghost notes open it); Hold and Release are shares of the median time the
  hits take to fall into the bleed, shortened if they would not close before the next hit.
The values reach the host as ordinary parameter changes (with undo and automation), and Learn
switches itself off. If it hears no clear hits, it changes nothing and says so on the plate.
Tuned on synthetic tracks only so far; real close-mic recordings will tune the onset and split rules.

## Not done yet

- HQ mode (oversampling). The saturators run at the host rate; very hard drive will alias.
- A/B, undo, per-control preset locks, typed note entry, tap tempo, meters inside sliders.
- Dual Delay: `abts` (A/B Time Sync) is stored and recalled but does not link the two time knobs;
  the tempo-multiplier steps (1/2x, 1x, 2x, 3x, 4x) are a guess.
- Tube Tape: filter resonance is a bell and does not self-oscillate.
- Drum Gate: no lookahead, so the very first millisecond of a hit is shaped by Attack rather than
  anticipated. Learn has only been checked against synthetic drum tracks.
- Loading in a real host is not covered by CI. Apple's `auval` is.
