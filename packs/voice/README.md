# Voice

**Voice to MIDI.** Sing, hum or beatbox into it and it plays MIDI: notes snapped to a key and
scale, four drum pads, and four dials sent as MIDI CC. Build target `VoiceMidi`, code `Vmid`.

It ships three ways from one installer: an Audio Unit and a VST3 that go on the track your
microphone is on, and a standalone app (`/Applications/Voice to MIDI.app`) that listens to the
Mac's microphone directly.

## Getting the MIDI into your music software

Most hosts ignore MIDI that comes out of an audio effect (Logic, Pro Tools, and Live for effects
on audio tracks). So the plugin and the app both publish a virtual MIDI port, **Tonewerx Voice**,
which every program on the Mac lists as a MIDI input, the same as a keyboard:

1. Put Voice to MIDI on the track with your microphone, or open the app.
2. Make an instrument track and set its MIDI input to "Tonewerx Voice" (in Logic, any armed
   instrument track hears it).
3. Notes arrive on channel 1, pads on channel 10 (kick 36, snare 38, hi-hat 42, pad 4 is 39).

Hosts that do route MIDI from effects (Reaper, Bitwig, Live with "MIDI From" set to the track)
also get the same MIDI directly from the VST3, timed to the sample. Turn **Virtual Port** off in
the drawer if you use that and hear doubled notes. The port's timing is within about a millisecond
plus one audio buffer, so keep the buffer small (128 samples or less) when playing live.

The standalone app never plays the microphone back; it only makes MIDI.

## Controls

Front: **Sensitivity** (how loud the voice must be), **Octave**, **Key**, **Scale** (chromatic,
major, minor, major and minor pentatonic, blues, dorian, mixolydian, harmonic minor), **Notes**,
**Bend**, **Pads**, **Thru** (off mutes the track's audio), and the four **pad keys**. The glass
window shows the key and scale, the note being played, how far the voice is off it, and the four
dials.

Teaching a pad: click its key, make the sound five times, and it is learned (the key shows a
dot). Learned pads are saved with the session. "Forget Learned Pads" in the drawer brings back the
built-in kick / snare / hi-hat guesses.

Drawer: settle time, stickiness, release, retrigger, velocity (voice or fixed), bend range and
smoothing, channels, pad notes, pad threshold and match, the four CC numbers (0 = off; defaults
Level 11, Ah 20, Ee 21, Oo 22), dial smoothing.

## How it works

All DSP here is original (`dsp/VoiceMidi.h`). Values are design choices to tune by ear.

- **Pitch**: the input is band-limited and decimated to about 11 to 12 kHz; every 4 ms a YIN
  detector (25 ms window, 55 Hz to 1.1 kHz) estimates the pitch, and a median of three estimates
  removes single octave slips. The pitch snaps to the nearest note of the scale. A new note must
  hold for the settle time (30 ms), and the voice must pass the halfway point by the stickiness
  amount before the note changes, so vibrato does not chatter. A 12 dB dip and recovery on the same
  pitch is a new syllable and retriggers. Time from the start of a sung note to its MIDI note is
  about 40 to 60 ms in the tests (one analysis window plus the settle time).
- **Bend**: with Bend on, the distance between the voice and the snapped note is sent as pitch
  bend, scaled to the bend range (set the instrument to the same range).
- **Pads**: an onset is the fast envelope jumping above the slow one. The 20 ms after it are
  measured (low / mid / high band shares, zero-crossing rate, periodicity) and matched to the
  nearest pad. With Notes on as well, only sounds close enough to a pad (Pad Match) count as drums,
  and a pad hit holds notes back while its tail decays.
- **Dials**: Level follows loudness above the sensitivity. Ah / Ee / Oo come from the first two
  formants of an order-12 LPC fit, scored against typical positions for each vowel.
- MIDI events carry their sample position, so any block size produces identical MIDI. Zero latency
  on the audio path; master off is bit-transparent and releases every held note.

## Tested, and not

`tests/unit.cpp` synthesises sung vowels (pulse train through formants) and beatbox hits (noise
and sweep bursts) and checks notes, scales, bend, velocity, pads, Learn, dials, hanging notes and
block-size independence from 22 kHz to 192 kHz. A real voice in a real room is messier than that:
the pad guesses and the vowel positions in particular will want tuning by ear, and Learn is the
intended fix for pads. Not built: chords, more than four pads, per-dial range sliders, MIDI capture.
