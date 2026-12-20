# Silverback

A British-style hybrid guitar amp plugin (VST3 + standalone). Three channels (Clean, Crunch, Lead),
a Marshall-style tone stack, a power amp with sag and presence, a built-in cabinet, and a loader for
your own cabinet impulse responses (IRs).

The **Voice** knob slides between two characters:
- **Left**: darker, thicker low mids, more gain at low levels, tighter clipping on the Lead channel.
- **Right**: more headroom, tighter low end, brighter top, less sag.

Input: mono or stereo (summed to mono). Output: stereo (both sides identical).
Latency: 37 samples at High quality (about 0.8 ms at 48 kHz); REAPER compensates automatically.

## Controls

| Control | What it does |
|---|---|
| Channel | Clean / Crunch (rhythm clip) / Lead (extra gain stage + clipping) |
| Gain | Preamp drive |
| Bass / Mid / Treble | Tone stack (the interaction between them is real, like the original circuit) |
| Presence | High-frequency lift in the power amp |
| Master | Power amp drive (turn up for power-amp crunch and sag) |
| Voice | Slides between the two characters described above |
| Sag | Power supply sag: compression and bloom on big chords |
| Tight | Low cut before the gain stages. Raise it for tight high-gain rhythm playing |
| Gate | Noise gate (0 = off) |
| Cabinet | Off / Built-in / IR. IR falls back to Built-in if no IR is loaded |
| Cab Tone | Brightness of the built-in cab |
| Load IR... | Load a cabinet IR (WAV/AIFF/FLAC). Mono IRs work best |
| Input / Output | Trim in dB. IRs are level-normalised on load, so you may need Output up a few dB |
| Quality | High (4x oversampling), Eco (2x), Draft (1x). High sounds cleanest; Eco saves CPU |

Rough CPU cost measured on a Linux test machine: about 9% of one core at High, 5% at Eco, 2% at Draft
(add about 3-4% with an IR loaded). Your machine will differ.

## Get the plugin file on Windows (two ways)

### A) Double-click install (needs Visual Studio on your PC)

1. Install **Visual Studio Community** (2022 or newer) with the workload *Desktop development with C++*,
   and **Git**.
2. Unzip this folder, right-click `install-windows.bat` and choose *Run as administrator*.
   It builds the plugin and copies `Silverback.vst3` to `C:\Program Files\Common Files\VST3\`.
   The first run downloads JUCE and takes a few minutes.

### B) Build in the cloud with GitHub (nothing to install locally)

1. Create a free GitHub account and a new **private** repository.
2. Upload everything from this folder to it, including the hidden `.github` folder
   (on the repo page: *Add file > Upload files*, drag the whole contents in).
3. Open the **Actions** tab, choose *Build Windows VST3*, and click *Run workflow*.
4. When it finishes (about 10 minutes), download the artifact `Silverback-VST3-Windows`. Unzip it so that
   the `Silverback.vst3` folder ends up in `C:\Program Files\Common Files\VST3\`.

Manual build (same thing as the script), from a *Developer Command Prompt for VS*:

```
cmake -S . -B build -A x64
cmake --build build --config Release --target Silverback_VST3
```

The plugin ends up in `build\Silverback_artefacts\Release\VST3\Silverback.vst3`.

To try it without a DAW: build the target `Silverback_Standalone` instead.

## Using it in REAPER with your guitar

1. *Options > Preferences > Plug-ins > VST*: check that `C:\Program Files\Common Files\VST3` is in the
   VST paths, then click *Re-scan* (or *Clear cache/re-scan*).
2. Set your audio interface to ASIO with a small buffer (128 samples or lower) for playing.
3. Create a track, set its input to your guitar's interface input (use a mono input), and arm it with
   input monitoring on (the track's *Record Monitoring* button or *Record: monitor input*).
4. Add the plugin: *FX > Add > VST3: Silverback (HomeBrew)*. Put it first in the chain.
5. Set your interface gain so your guitar peaks around -12 to -10 dBFS. Use the plugin's Input knob
   for fine adjustment. Too hot an input will sound fizzy even at low Gain.
6. Start from Crunch, Gain about 5, Voice about 3.5, and adjust. Switch Cabinet to IR once you load one.

Things worth trying first:
- Compare Voice fully left, centre and fully right on the same riff.
- Raise Tight on the Lead channel if the low end feels flubby when palm-muting.
- Raise Master and Sag together for a looser, more "amp in a room" feel.

## Layout

- `source/Silverback.h` - the amp DSP (no JUCE dependency)
- `source/tonestack_gen.h` - generated tone stack coefficients
- `source/PluginProcessor.*` - parameters, IR loading, audio plumbing
- `source/PluginEditor.*` - the UI
