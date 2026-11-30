# Tonewerx

Audio plugins for macOS (AU + VST3, Apple Silicon and Intel), released in packs. Each pack has
one installer on the [Releases](../../releases) page.

| Pack | Plugins |
| --- | --- |
| **Booster** | Loop Lab Booster: compressor, shaper, lowpass and wow/flutter in one track effect |
| **Volume 1** | Tilt EQ, Color Limiter, Tube Tape, Dual Delay |

## Install

1. Download the pack's `.pkg` from Releases and open it.
2. macOS will say it cannot verify the installer. Open System Settings, Privacy & Security,
   scroll down, and click "Open Anyway". Once per installer.
3. Enter your Mac password when the installer asks (plugins live in a system folder).
4. Restart your music software. The plugins are listed under "Tonewerx".

Pro Tools cannot load AU or VST3 directly: insert a wrapper plugin (DDMF Metaplugin or Blue
Cat PatchWork) on the track and load the plugin inside it.

## Building

Nothing needs installing: GitHub Actions builds, validates and packages every pack
(`.github/workflows/build.yml`). `packs.json` lists the packs. See `CLAUDE.md` for how the
project is laid out and how to add a plugin or a pack.

## Licence

Built with JUCE under its AGPLv3 option; this repository is the corresponding source. The
compressor and waveshaper in `packs/booster/dsp` are ported from Chromium (BSD); their notices
are in the files.
