# Drowning in Fuzz

A 64-bit VST3 fuzz guitar pedal plugin, built with [JUCE](https://juce.com) and C++.
Inspired by the sound of a failing fuzz pedal and named after the song
“Drown”. The editor artwork is embedded in the plug-in.

## Saving and moving sounds

Choose a factory sound from **Presets** along the bottom, or dial in your own and click **Save As**. Type a new name and press Enter or **Save**. Use **Cancel** to leave the sound alone. Existing names are protected. Use a new name to save a variation.

Click **Folder** to open the library. Each sound is a JSON file in `Documents/Donaldson Audio/Presets/Fuzz`. To share a sound, copy that file into the same plug-in's folder on the other computer. Open the preset menu again and look under **My presets**. VST3 and standalone share the files. You can back up the whole **Presets** directory.

Files store the plug-in key, format version and control values in native units. Host routing, automation and recordings stay in the DAW. Projects still recall their own settings even if a preset file moves.

## Auto Level

Enable Auto Level and let the track play for a few seconds before comparing bypass.
It adjusts the final mix to follow input RMS using one gain for both channels.
Silence holds the last correction. Peaks and perceived loudness can still differ.
The switch starts off and is saved with the session. Studio and Vox keep their earlier controls as Drive Trim and Wet -18 dB.

## Install on Windows x64

Close the DAW and run `Drowning-in-Fuzz-0.12.1-x64.msi`. Restart the DAW
and add **Donaldson Audio → Drowning in Fuzz**. The standalone app also
appears in Start. Presets are in
`C:\Program Files\Donaldson Audio\Drowning in Fuzz\Presets`.
Uninstall from Windows Settings under Installed apps.

## Presets in v0.11.1

New instances start with **Drown** unless the host supplies saved settings.
The preset uses Mk III, Cap Leak, Breakup 57%, Crackle 54, Fuzz 42.0,
Master −6 dB, Tone 0.624, Dying 0.544, Warmth 0.832, Bias −0.176,
Gate −100 dB and Mix 0.412. **Original** restores the v0.11.0 starting sound.
Both VST3 presets are in `dist/Presets`.

In Cubase, use **Preset Management → Save Preset** for a named sound.
Choose **Save as Default Preset** to change what new inserts load in Cubase.

## Voicings

The left footswitch selects Mk I or Mk II. The right footswitch engages
**Mk III**. Turning it off restores the previous selection. The amber
lamp identifies the active voice. Click a value below a knob to edit it.

With **Mk III** on, turn **Breakup** from 0% to 100% to increase drive
by up to 23 dB and blend in the matching EQ. The old switch positions
recall as 0% (off) and 100% (on).

With **Mk III** on and **Breakup** at 100%, turn **Crackle** up from 0 to 65
to try the irregular rasp heard on the original pedal. The guitar's
level controls how much the clipping threshold fluctuates. The effect
eases off at the end of a note. Turning Breakup down reduces the effect
without changing the stored Crackle setting.

Mk III uses the Mk II filters, 9 dB more drive, a darker Tone range, four
EQ bands and gentle compression before Master. It was tuned against the
GFS Pro Fuzz Classic reamp with the original control settings. All three
voices share 8x oversampled clipping, Bias, Warmth, Dying (Bias Drift,
Sputter or Cap Leak), Gate and Mix.

## Compare the Windows VST3 with the pedal

With NumPy, SciPy and Pedalboard available, run `python compare_vst3.py`
from this folder. It checks the Drown defaults, then uses Original for
the comparison. It uses the right channels of `Gtr_without_fuzz.wav` and
`Gtr_with_fuzz.wav` at 44.1 kHz. The WAVs are local and excluded from Git.
The script measures shared active quarter-second windows, reports the
section from 120 seconds separately and writes a level-matched comparison
to `build/Pedal-Breakup-Crackle.wav`. The clip plays the pedal, Mk III
with Breakup at 100%, then the same settings with Crackle at 65. The 4–6 kHz spread
measures the difference between the 90th and 10th percentile levels in
23 ms windows. Treble crest is the median peak-to-RMS ratio in the
4–6.7 kHz band over active quarter-second windows. The nine-band error
measures spectral shape. Neither metric captures every audible difference.

## Build (Windows, Visual Studio 2022)

Prerequisites: CMake 3.22+ and VS2022 (Community is fine). JUCE is fetched
automatically by CMake on first configure — no manual SDK download.

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The VST3 is built to `build/ProFuzz_artefacts/Release/VST3/Drowning in Fuzz.vst3`.
With WiX 5 on PATH, run `cmake --build build --config Release --target FuzzInstaller`
to produce a self-contained MSI in `build`. It packages only the guitar pedal,
the standalone app and the two presets.

When upgrading from ProFuzz, keep the previous bundle outside any VST3
scan folder. Both names share the same plug-in ID for session compatibility.

## Other projects on main

The MSI only installs the Mk III pedal. For all three VST3s, run
`./scripts/build.ps1` to build, refresh `dist` and install into
`%LOCALAPPDATA%\Programs\Common\VST3`. Use `-SkipInstall` if you already
installed the MSI to avoid duplicate plug-ins.

Older sessions using the Dfzz plug-in ID require **Drowning in Fuzz Studio**
(`SourceStudio`). It retains the original studio controls and DSP.
**Drowning in Vox** (`SourceVox`) is the separate vocal distortion.

## Drowning in Fuzz Studio Controls

| Control | What it does |
|---------|--------------|
| Input | Pickup/reamp trim before the fuzz circuit (-18 to +18 dB). |
| Fuzz | Input drive into the clipping stage (0-40 dB). The main fuzz amount. |
| Tone | Big Muff-style low/high blend with a moving mid scoop. |
| Master | Output volume trim. |
| Dying | Failing-pedal character amount. |
| Warmth | Softer tube-like rounding after the clipping stages. |
| Bias | Waveshaper asymmetry. Off-centre = even harmonics, gnarlier/"dying battery" character. |
| Gate | Input noise gate threshold. Far left = off. Tames hiss/hum at high fuzz. |
| Mix | Dry/wet blend. |
| Dying Mode | Bias Drift, Sputter, or Cap Leak flavor. |
| Cab | Raw, Amp, or Dark Cab direct-recording tame. |
| Drive Trim | Adds light output compensation as input/drive/dying/warmth rise. |
| Mk I / Mk II | Voicing selector. Mk II is darker/tighter with fuller mids. |

## Drowning in Fuzz Studio DSP Chain

```text
input -> input trim -> noise gate -> drive -> [oversample x8] -> bias -> waveshaper
      -> warmth -> [downsample] -> tone stack + scoop -> dying modes
      -> cab tame -> output level / drive trim -> dry/wet -> auto level
```

Clipping is oversampled 8x to keep aliasing out. DC blockers and slope-asymmetric
clipping keep the dying modes from turning into motorboating.

## Drowning in Vox Controls

| Control | What it does |
|---------|--------------|
| Input | Vocal level trim before the distortion. |
| Drive | Saturation amount. |
| Bite | Presence and upper-harmonic edge. |
| Body | Low-mid weight after distortion. |
| Compress | Simple envelope clamp after the distortion stage. |
| Gate | Input cleanup for noisy vocal tracks. |
| Mix | Parallel dry/wet blend. |
| Output | Final level trim. |
| Mode | Smooth, Warm, or Blown distortion behavior. |
