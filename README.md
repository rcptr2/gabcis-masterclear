# Gabci's MasterClear

> A compact mastering chain: mono sub focus, dynamic mud control and crest-factor reduction in a single VST3.

[![Licence: AGPL v3](https://img.shields.io/badge/licence-AGPL--3.0-blue.svg)](LICENSE)
[![Build](https://github.com/rcptr2/gabcis-masterclear/actions/workflows/build.yml/badge.svg)](https://github.com/rcptr2/gabcis-masterclear/actions/workflows/build.yml)
![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20macOS%20Intel-lightgrey)
![Format](https://img.shields.io/badge/format-VST3%20%7C%20Standalone-green)

🇭🇺 *A magyar leírás: [README.hu.md](README.hu.md)*

![Gabci's MasterClear user interface](docs/images/masterclear-ui.png)

*The spectrum display comparing input (grey) with the processed output (teal); shaded bands mark the Sub Focus and De-Mud regions.*

MasterClear is a three-stage mastering processor built with [JUCE](https://juce.com). It targets the
three problems that most often keep a mix from sounding finished — a smeared stereo sub, a muddy
low-mid build-up, and transient peaks that force the limiter to work too hard — and solves each with
a deliberately cheap, allocation-free algorithm. The entire `processBlock` runs in-place with no heap
allocation on the audio thread.

## Signal chain

1. **Sub Focus (Mid/Side)** — the signal is encoded to Mid/Side and a 4th-order (24 dB/oct)
   Linkwitz–Riley crossover is applied to the Side channel only. Content below the crossover point is
   discarded from Side rather than folded into Mid, which collapses the sub-bass to mono by
   construction once the pair is recombined to L/R.
2. **De-Mudder** — a scale-invariant dynamic dual-band corrector at roughly 350 Hz ("mud") and
   3 kHz ("harshness"). Each band's RMS envelope is measured against the band's *own* broadband
   level rather than an absolute threshold, so the behaviour does not change with input gain. The cut
   is capped at −1.5 dB per band and applied through a peak IIR filter recalculated every block. A
   silence gate prevents the detector from acting on near-silent passages.
3. **Crest-Factor Reductor** — reduces the peak-to-RMS ratio ahead of any downstream limiter, so the
   limiter has less work to do and less audible pumping results.

A spectrum display shows the result of the chain in real time.

## Parameters

| Parameter | Range | Default | Description |
|---|---|---|---|
| Sub Focus Freq | 80 – 200 Hz | 120 Hz | Crossover point below which the Side channel is discarded. |
| De-Mud Amount | 0 – 100 % | 100 % | Scales the dynamic correction applied by the De-Mudder. |
| Crest Reduction | 0 – 100 % | 100 % | Amount of peak-to-RMS reduction. |
| Output Trim | −12 – +12 dB | 0 dB | Final output gain. |
| Bypass | on / off | off | Full-chain bypass. |

## Installation

Pre-built binaries are on the [Releases](https://github.com/rcptr2/gabcis-masterclear/releases)
page.

### Windows x64

1. Download `MasterClear-vX.Y.Z-Windows-x64-VST3.zip`.
2. Unzip it and copy the `MasterClear.vst3` folder into `C:\Program Files\Common Files\VST3\`.
3. Rescan plug-ins in your DAW.

### macOS (Intel)

The macOS binary is **x86_64 (Intel)**. It runs natively on Intel Macs and under Rosetta 2 in an
Intel-mode host on Apple Silicon; there is no arm64 slice.

1. Download `MasterClear-vX.Y.Z-macOS-Intel-VST3.zip`.
2. Unzip it and copy `MasterClear.vst3` into `/Library/Audio/Plug-Ins/VST3/`
   (or `~/Library/Audio/Plug-Ins/VST3/` for the current user only).
3. The build is not notarised, so clear the quarantine flag:
   ```bash
   xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/MasterClear.vst3"
   ```
4. Rescan plug-ins in your DAW.

## Building from source

### Requirements

- CMake 3.24 or newer
- A C++20 compiler — **Visual Studio 2022** (Desktop development with C++) on Windows,
  **Xcode 15+** on macOS
- Git

JUCE 9.0.0 is pinned in `CMakeLists.txt` and downloaded automatically by CMake's `FetchContent` at
configure time. MinGW is not supported: JUCE rejects it explicitly, and its Windows backend needs
MSVC intrinsics and the Direct2D/DirectWrite headers.

> **The build directory path must not contain an apostrophe.** JUCE's generated VST3 `POST_BUILD`
> steps do not escape apostrophes in the shell command chains they emit. `CMakeLists.txt` checks for
> this and stops with a clear error rather than failing later.

### Windows

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DMASTERCLEAR_BUILD_LOADTEST=OFF
cmake --build build --config Release --target MasterClearPlugin_VST3
```

### macOS

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES=x86_64 -DMASTERCLEAR_BUILD_LOADTEST=OFF
cmake --build build --config Release --target MasterClearPlugin_VST3
```

The finished bundle is written to `build/MasterClearPlugin_artefacts/Release/VST3/MasterClear.vst3`.

### CPU load test

The repository ships a standalone console application that measures the chain's per-block cost:

```bash
cmake -S . -B build -DMASTERCLEAR_BUILD_LOADTEST=ON
cmake --build build --config Release --target MasterClearLoadTest
```

## Project layout

```
Source/          Plug-in source — processor, editor, DSP stages, look and feel
Tests/           Standalone CPU load-test console app
docs/            Design blueprint
CMakeLists.txt   Build definition; pins JUCE 9.0.0
CHANGELOG.md     Development history
```

## Tested with

- **macOS** (Intel, x86_64) — FL Studio 2026
- **Windows 11 x64** — FL Studio 2026

## Status

Version 0.1.0. The major version stays at `0` until the blueprint is fully realised and the plug-in
has been through a complete DAW test pass; see [CHANGELOG.md](CHANGELOG.md) for the detail.

## Performance

![FL Studio plug-in performance monitor](docs/images/performance-monitor.png)

Measured in FL Studio 2026 on Windows 11 x64, on an ASUS ZenBook 13 with an Intel
Core i7-1065G7 — a low-power four-core laptop CPU, not a workstation. All seven
plug-ins ran simultaneously in the same project, with two stock Image-Line plug-ins
included for reference. The figures are FL Studio's own, captured with
*Reset on transport* enabled so that one-off initialisation spikes are excluded.

| Plug-in | CPU % | Time | Peak |
|---|---:|---:|---:|
| Gabci's AeroDynamics Pro | 17 | 251 | 353 |
| FLEX Bass *(Image-Line, reference)* | 9 | 125 | 275 |
| **Gabci's MasterClear** | **4** | **53** | **264** |
| Gabci's SmartMask Network *(instance 1)* | 3 | 43 | 554 |
| Gabci's PhaseLock Sub | 3 | 41 | 1306 |
| Emphasizer *(Image-Line, reference)* | 2 | 34 | 117 |
| Gabci's Acoustic Cloak | 2 | 36 | 191 |
| Gabci's MorphicPhaser | 2 | 27 | 152 |
| Gabci's SmartMask Network *(instance 2)* | 1 | 16 | 498 |
| Gabci's SpectralCarve Pro | 1 | 19 | 751 |

## Licence

Released under the **GNU Affero General Public License v3.0 or later** — see [LICENSE](LICENSE).

This choice is not arbitrary. MasterClear is built with JUCE 9, which is dual-licensed under the
AGPLv3 and a commercial JUCE licence. Distributing a binary built from this source under the AGPLv3
branch is what makes it free to publish, and it obliges any derived work to be released under the
same terms with its source available.

## Attribution

- [JUCE](https://juce.com) — © Raw Material Software Limited, used here under the AGPLv3.
- VST® is a registered trademark of Steinberg Media Technologies GmbH. The VST 3 SDK bundled with
  JUCE is distributed by Steinberg under the MIT licence.

## Author

Gábor Tomori — *Gabci Audio*
