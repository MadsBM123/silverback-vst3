# Overdub

A guitar doubler VST3. Turns one guitar into 2 or 3: each extra "take" lags the original and drifts
independently in timing, pitch, tone and level, like a real second performance.
Defaults are the "loose" preset.

- **Guitars** – 2 (original left, double right) or 3 (original centre, doubles left/right)
- **Delay** – base lag of the first double (second double lags about 1.45x)
- **Timing / Pitch / Tone / Dynamics** – how much each double drifts from the original
- **Width** – stereo spread · **Level** – doubles relative to the original
- **Speed** – how fast the drifts wander · **Mix** – 0 = original only, 1 = full stack

Input: mono or stereo (summed to mono). Output: stereo. Zero latency.

## Build on Windows (one time setup)

1. Install **Visual Studio 2022 Community** with the workload *Desktop development with C++*
   (includes CMake). Install **Git** if you don't have it.
2. Open *x64 Native Tools Command Prompt for VS 2022*, go to this folder, then:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Overdub_VST3
```

The first configure downloads JUCE (needs internet) and the first build takes a few minutes.

3. The plugin is built to:
   `build\Overdub_artefacts\Release\VST3\Overdub.vst3`
   Copy that whole `Overdub.vst3` folder to `C:\Program Files\Common Files\VST3\` (needs admin).

## Use in REAPER

1. *Options > Preferences > Plug-ins > VST*: make sure `C:\Program Files\Common Files\VST3` is in the
   VST paths, then click *Re-scan* (or *Clear cache and re-scan*).
2. Put the plugin on your guitar track: *FX > Add > VST3: Overdub (HomeBrew)*.
3. Put it first in the chain, before reverb/delay, and keep the track's output in stereo.

## Standalone test app

`cmake --build build --config Release --target Overdub_Standalone` builds a small app you can use to
try it with your audio interface without a DAW.

## Layout

- `source/Doubler.h` – the DSP (no JUCE dependency)
- `source/PluginProcessor.*` – parameters and audio plumbing
- `source/PluginEditor.*` – the UI
