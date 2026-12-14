# Tonewerx — project brief

Audio plugins (AU + VST3, macOS, Apple Silicon and Intel), released as **packs**. Every pack
is built, validated and installed the same way. This file is the working knowledge for the
project; `docs/playbook.md` has the longer notes behind it and `docs/reference-spec.md` is the
control-by-control spec the plugins are built from.

## Constraints

- The owner works on a Mac and installs **no toolchain**. Everything builds on GitHub Actions
  (`macos-latest`) and arrives as a `.pkg` on the repo's Releases page. Never ask him to run a
  build locally.
- Formats: AU and VST3, universal. No AAX. Pro Tools use goes through a wrapper plugin
  (DDMF Metaplugin, not "MetapluginSynth"; or Blue Cat PatchWork).
- Builds are ad-hoc signed, not notarized: the installer needs a one-time "Open Anyway".
- The repo is public: Actions minutes are free for public repos, and an open repo satisfies
  JUCE's AGPLv3 option.

## Naming rule

Plugins, packs, presets, tube/tape model names, release titles and installer names are **our
own**. Do not use another company's product names, brand names, artwork or manual text in
anything that ships or is published, including respellings of them. `docs/reference-spec.md`
is the only place the originals are named, as a reference for behaviour. Name plugins by what
they do (Tilt EQ, Color Limiter). All DSP is original: nothing is derived from anyone's code
or from measuring their binaries.

## Layout

```
packs.json            THE list: maker, packs, versions, plugins, plugin codes (CMake and CI both read it)
CMakeLists.txt        fetches JUCE once, defines tw_plugin(), adds each pack
core/
  dsp/Core.h          parameter tables, settings strings, filters, small utilities (plain C++17)
  dsp/Shell.h         on/off crossfade, hidden trims, click-free routing switches, mono handling
  juce/Wrapper.h      table-driven JUCE processor + generic window; a plugin is PP_DEFINE_PLUGIN(pp::Name),
                      or PP_DEFINE_PLUGIN_FACE(pp::Name, SomeFace) for a drawn hardware-style window.
                      A DSP with takeParamWrites(values, mask) can set its own parameters (Drum Gate's Learn);
                      one with takeMidi(...) sends MIDI; one with saveExtra()/loadExtra() keeps state outside its parameters
  juce/MidiPort.h     the virtual MIDI port "Tonewerx Voice", shared by every plugin instance that sends MIDI
  juce/Faceplate.h    the drawn windows: knob/meter/lamp/wood painters, top bar, "More" drawer, scaling
packs/<pack-id>/
  CMakeLists.txt      DSP test executable, then one tw_plugin() line per plugin
  dsp/<Plugin>.h      one chain per plugin: parameter table, presets, prepare/reset/setParams/process
  faces/<Name>Face.h  the plugin's drawn window (binds controls to parameter keys)
  plugins/<name>/Plugin.cpp
  tests/unit.cpp      plain C++ executable, non-zero on failure
docs/
.github/workflows/build.yml   one job per pack
installer/scripts/preinstall  runs before every install: removes old "Pressing Plant" builds of our plugins
```

`packs/booster` predates the shared shell: it has its own `src/PluginProcessor.*` and
`src/PluginEditor.*` and namespace `looplab`. Its preset table and `tests/Golden.h` were
generated from the Loop Lab web app (repo `version`, `scripts/gen-plugin-presets.ts`); edit
them there and copy the result here.

## Packs and codes

Maker "Tonewerx", manufacturer code `Tnwx`. **Plugin codes are permanent once released** and
unique across all packs. Add to this table when adding a plugin.

| Pack (id) | Plugin (host name) | Build target | Code | Follows (reference-spec section) |
| --- | --- | --- | --- | --- |
| Booster (`booster`) | Loop Lab Booster | `LoopLabBooster` | `Lbst` | n/a (Loop Lab's own effect) |
| Volume 1 (`volume-1`) | Tilt EQ | `Seesaw` | `Sesw` | B1 |
| Volume 1 | Color Limiter | `Iron` | `Iron` | A4 |
| Volume 1 | Tube Tape | `ValveReel` | `Vlrl` | A6 |
| Volume 1 | Dual Delay | `Throw` | `Thrw` | C2 |
| Volume 1 | Drum Gate | `DrumGate` | `Dgat` | n/a (our own design) |
| Voice (`voice`) | Voice to MIDI | `VoiceMidi` | `Vmid` | n/a (our own design; AU, VST3 and a standalone app) |

Bundle IDs are `co.dunwell.tonewerx.<name>`. Installers are `Tonewerx-<Pack-Name>-<version>.pkg`,
released under the tag `<pack-id>-v<version>`.

## Adding a plugin to a pack

1. Settle from the spec, before writing code: every control (key, name, unit, range, step,
   default, what it maps to), signal flow including where dry/wet splits, channel layouts,
   latency, presets, meters, and what "correct" means.
2. Write `packs/<pack>/dsp/<Name>.h`: a class in namespace `pp` with `static const PluginInfo&
   info()` (the `ParamDef` table and presets), `prepare`, `reset`, `setParams`,
   `topologyChanged`, `latency`, `meter`, `process`. Copy the shape of `Seesaw.h`.
   Parameter `key` is the settings-string key and the host parameter ID: keep the spec's keys.
3. Add `plugins/<name>/Plugin.cpp` (three lines) and one `tw_plugin(...)` line in the pack's
   `CMakeLists.txt`.
4. Add the plugin to `packs.json` and to the table above with a new unique code.
5. Optionally give it a face in `faces/` and use `PP_DEFINE_PLUGIN_FACE`.
6. Add it to the pack's `tests/unit.cpp` (`common<pp::Name>(...)` plus checks of its own laws).
7. Bump the pack's `version` in `packs.json`.

## Windows (faces)

Every built plugin has a drawn window modelled on a reference design William supplied and says
he has licensed (Dribbble shots, see project memory): Booster = cream stompbox, Tilt EQ = teal/orange
module, Color Limiter = sage plate in walnut, Tube Tape = green panel in teak, Dual Delay = cream
rack, Drum Gate = silver-grey rack with a meter (LVL-0), Voice to MIDI = charcoal panel in mahogany with a
glass readout (Cactus). Previews are in `docs/ui/`. A face draws everything in code at a fixed design size; the
window scales it. Controls bind by parameter key (`knob(...)`, `button(...)` in `Face`), and any
parameter the face does not bind appears automatically in the "More" drawer. The top bar has a
BYPASS key on every plugin (`FaceHost::bypassId`): Volume 1 drives its `on` parameter, Booster
its own `bypass` parameter, which is also the host's bypass. Our own names only
on the panels: no designer or brand marks.

## Plugins that send MIDI

Hosts mostly ignore MIDI from an audio effect (Logic, Pro Tools, Live on audio tracks), so a
MIDI-making plugin (`tw_plugin(... MIDI_OUT ...)`) sends its MIDI two ways: into the host's MIDI
buffer, and to a CoreMIDI virtual port (`core/juce/MidiPort.h`) that any program lists as a MIDI
input. The audio thread only pushes to a lock-free queue; a thread sends it on. `STANDALONE` in
`tw_plugin` plus `"app": true` in `packs.json` also builds a Mac app that listens to the
microphone; CI signs it and installs it to `/Applications`. The app clears its audio output.

## Adding a pack

Create `packs/<id>/` with a `CMakeLists.txt` like `packs/volume-1`, add `add_subdirectory` in
the root `CMakeLists.txt`, and add the pack to `packs.json` with its `tests` target name. CI
picks it up from `packs.json`; nothing in the workflow changes.

## DSP rules

- **Any block size gives identical output.** State is a sample-by-sample stream; anything that
  updates "every N frames" counts frames across calls (`kControlInterval`, 16).
- **Sample-rate aware.** Every time constant in seconds, converted in `prepare`. Hosts ask for
  22 kHz to 192 kHz (Apple's validator does).
- Smooth continuous controls at control rate; routing and model switches carry `kTopology`, and
  the shell dips the output around the change so they never click.
- No allocation, locks or file access in `process`.
- Report latency. Off must be bit-transparent (the shell does this; the tests check it).
- Saturators: "amount" blends 0 to 100 %, and above 100 % drives the stage harder. Do not
  extrapolate a wet/dry residual past 100 %: it cancels the fundamental when the stage is deep
  in saturation.
- An emphasis filter that must cancel is built from parts whose negated gain is the exact
  inverse (`shelf1`, `shelf2` with midpoint anchoring, `peak` with fixed Q).

## Gotchas already paid for

- An ampersand in `PRODUCT_NAME` breaks JUCE's VST3 packaging step. Plain words only.
- Stepped and skewed parameter ranges do not read back exactly. Snap values in code
  (`snapParam`) and compare presets with a relative tolerance, or the preset menu shows
  "Custom" at the defaults.
- Sliders built as members take their colours before the look is set: call
  `sendLookAndFeelChange()` at the end of the editor constructor.
- The sidechain bus shares buffer channels with the outputs: copy it aside before writing.
- Per-sample gain smoothers must be snapped on reset or the first block fades in.
- Renaming a product after release can break saved sessions; changing a plugin or maker code
  always does.

## Verifying work

1. DSP tests without JUCE:
   `cmake -S . -B build -DTW_BUILD_PLUGINS=OFF && cmake --build build && ctest --test-dir build`
2. On Linux, a compile check and a look at the window: configure with JUCE, build
   `<Target>_Standalone`, run it under `Xvfb` and screenshot. Packages: `libasound2-dev
   libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev
   libfontconfig1-dev libgl1-mesa-dev`.
3. Open a pull request: CI builds every pack, runs `auval` on every Audio Unit and attaches
   the installers to the run. A full Volume 1 build takes about 25 minutes.
4. Merging to `main` publishes each pack's installer to its release. Publishing is the
   owner's call: open the pull request and let him merge.

Not covered by any of this: loading in a real host and listening. Say so when reporting.

## Not built yet

- Faces: no HQ/A-B controls, meters only where the DSP or the output level gives a reading.
- HQ mode (oversampling), A/B and undo, per-control preset locks, typed note entry, tap
  tempo, meters inside sliders.
- Dual Delay: `abts` is stored but does not link the two time knobs; the tempo-multiplier
  steps are a guess. Tube Tape: filter resonance is a bell and does not self-oscillate.
- Voice to MIDI: chords, more than four pads, per-dial range sliders. Its pad guesses and vowel
  positions were tuned on synthesised sounds only.
- The other 18 plugins in `docs/reference-spec.md`. Its section 1.3 gives a build order.

## What the owner does

Install: open the `.pkg`, "Open Anyway" once, enter the Mac password, restart the host. The
plugins appear under "Tonewerx". In Pro Tools: insert Metaplugin, scan, drag the plugin onto
the board, cable Audio Input -> plugin -> Audio Output (left and right), double-click the
plugin box to open its window.
