# Gabci's MasterClear -- Changelog

Versioning: MAJOR stays 0 until the blueprint is fully realized and DAW-tested;
MINOR bumps on each meaningful development round; PATCH bumps on small fixes.

## v0.1.0 (2026-08-05) -- first working build, all 4 blueprint DSP phases + full GUI

Built directly to a single working version (not phase-by-phase with approval
gates, unlike the sibling Gabci plugins) due to a hard session resource
constraint communicated by the user up front.

**DSP chain** (`Source/PluginProcessor.cpp`), all in-place, allocation-free
in `processBlock`:
1. **Sub Focus (Mid/Side)**: Mid/Side encode, a 4th-order (24dB/oct)
   Linkwitz-Riley crossover (`CrossoverEngine`, reused near-verbatim from
   [[gabcis-phaselock-sub]]) applied to the Side channel only, "Sub Focus
   Freq" parameter (80-200Hz, default 120Hz) -- content below the crossover
   is discarded from Side (not moved to Mid), collapsing the sub-bass to
   mono by construction once recombined to L/R.
2. **De-Mudder** (`DeMudProcessor`): a cheap, SCALE-INVARIANT (never
   absolute-threshold, per the hard-won lesson in
   [[stereo-processor-tool]]/[[gabcis-aio-clean-and-repair-pro]]) dynamic
   dual-band corrector at ~350Hz ("mud") and ~3000Hz ("harshness"), using
   per-block RMS envelope detection against the band's OWN broadband level
   (not a full STFT/pink-noise spectral subtraction as the blueprint's
   literal Phase 3 describes -- a deliberate simplification to avoid FFT
   -induced latency and keep CPU trivially low), max -1.5dB cut per band,
   applied via a `juce::dsp::IIR` peak filter recalculated every block.
   Includes a silence gate (found and fixed same-session, see below).
3. **Crest-Factor Reductor** (`CrestReducer`): the blueprint's exact
   zero-crossing-linear cubic soft-clip formula
   (`f(x)=x-x^3/3` for `|x|<=1`, `sign(x)*2/3` beyond), run inside a 4x
   (`juce::dsp::Oversampling`, 2 stages of 2x) oversampled block. "Crest
   Reduction" amount is a dry/wet blend of the (fixed-drive) clipped signal
   against the untouched signal, not a variable oversampling ratio --
   always falls back to fully transparent at 0%.
4. Output Trim (-12..+12dB, smoothed) + a 20ms `SmoothedValue` bypass
   crossfade (DSP keeps running underneath bypass, same click-free pattern
   as [[gabcis-phaselock-sub]]'s own v0.6.4 fix, applied proactively here).

**Visualization** (`SpectrumAnalyzer` + `SpectrumDisplayComponent`):
deliberately DECOUPLED from the corrective DSP above -- a separate,
display-only 2048-point FFT (mono sum of the final processed output) feeds
a 220-band linear-frequency spectrum view. The two De-Mud problem bands are
highlighted directly from the REAL, currently-applied reduction: amber
while actively cutting, green while clean (the plugin only ever cuts, never
boosts, so this is the honest two-colour "correction direction" mapping,
not a literal +/- gain display). 500ms peak-hold, independently toggleable.
Display Quality menu (Extreme/High/Medium/Low/Performance) scales the
refresh rate (60Hz down to 8Hz) and gates whether rotary-knob glow halos
render at all (off at Low/Performance).

**"Suspend processing when the DAW transport stops"** (explicit user
requirement): interpreted as suspending the FFT/visualization pipeline
specifically (the actual extra CPU cost, and the one directly tied to
Display Quality) via `AudioPlayHead::getPosition()->getIsPlaying()`, while
the corrective audio DSP itself keeps running unconditionally -- a host may
still feed live audio through a stopped transport (monitoring/recording
setups), so silently dropping real audio processing there would be a
correctness bug, not an optimization.

**GUI**: `MasterClearLookAndFeel` (dark charcoal / cyan-neutral / amber
-active theme), 4 APVTS-attached rotary knobs (Sub Focus, De-Mud, Crest
Reduction, Output Trim -- all host-automatable), Bypass/Peak-Hold toggles,
Display Quality combo, About panel (required attribution, UTF-8-safe
"Gábor" from the start per [[gabcis-phaselock-sub]]'s own mojibake lesson).
Resizable 620x420 to 2200x1500 with a fixed aspect-ratio constrainer so all
controls scale together, not just reflow.

**A real bug found by this session's own visual verification, not by
inspection -- same pattern this whole plugin family keeps hitting:** the
De-Mud knob glowed amber (i.e. reported an active cut) even with dead
silence into the Standalone app. Root cause: with a near-zero broadband
level, the harsh-band/broadband RATIO collapses to ~0dB, which sits ABOVE
the harsh band's deliberately NEGATIVE reference offset (-3dB, chosen
because harshness normally sits below broadband in a healthy mix) --
so pure silence read as a constant, spurious "excess" on that one band.
Fixed with an explicit silence gate (`broadbandEnvelope > 1.0e-4f` i.e.
~-80dBFS) that forces both bands' excess to exactly 0 below it. Re-verified
visually after the fix: both knobs sit neutral cyan at silence now.

**Build**: JUCE 9.0.0 (FetchContent), C++20, `project(... LANGUAGES CXX C)`.
`PRODUCT_NAME "MasterClear"` (apostrophe-free, per the established
[[gabcis-spectralcarve-pro]] fix for this whole plugin family's
POST_BUILD/apostrophe build hazard) -- "Gabci's MasterClear" used only as
the in-UI/About wordmark. VST3 + Standalone, both from the same CMake
source (Windows x64 not yet verified -- no Windows machine in this
session, code reviewed for portability by construction: only standard C++
and cross-platform JUCE APIs used throughout, same discipline as
[[gabcis-spectralcarve-pro]]'s own Windows audit). No dedicated Catch2 test
suite this round (a deliberate scope cut given the session's hard resource
budget) -- verified instead by a clean Debug build + live Standalone GUI
screenshot/interaction pass (About panel, Bypass toggle, knob glow at rest
and after the silence-gate fix).

Installed to `~/Library/Audio/Plug-Ins/VST3/MasterClear.vst3` for FL Studio
testing, plus copies under this project's own `Build/VST3` and
`Build/Standalone`. Latency is fixed at the CrestReducer's 4x-oversampling
value (`getLatencySamples()`, reported once in `prepareToPlay`), comfortably
inside the blueprint's 1-3ms target.

**Not yet done / open for a future round**: a real Windows build/test, a
formal Catch2 regression suite + CPU load-test measurement (the sibling
plugins' own methodology, skipped here only for the resource budget), a
live FL Studio test pass by the user, and the closing product-overview PDF.

## v0.1.1 (2026-08-05) -- audio-thread allocation fix + Windows source audit

With a little budget left, prioritized the two cheapest-to-check,
highest-value items rather than the still-skipped full test suite:

1. **Real audio-thread heap allocation, found by code review, not a test**:
   `DeMudProcessor::process()` reassigned `IIR::Filter::coefficients` via
   `juce::dsp::IIR::Coefficients<float>::makePeakFilter(...)` every single
   block, for all 4 corrective filters. That factory function does
   `*new Coefficients(...)` internally -- a genuine heap allocation on the
   audio thread, every block, whenever the De-Mud stage is active. Confirmed
   by reading the vendored JUCE source directly (`_deps/juce-src/.../
   juce_IIRFilter.cpp`/`.h`), same discipline as
   [[gabcis-phaselock-sub]]'s/[[gabcis-spectralcarve-pro]]'s own "verify
   against the real vendored source" lesson. Fixed by switching to the
   lower-level `juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter`
   (returns a plain `std::array`, no allocation) and assigning it via
   `*f.coefficients = arrayCoeffs` (mutates the EXISTING Coefficients
   object's already-sized internal array in place, confirmed no-realloc by
   reading `Coefficients::operator=(const std::array&)`/`assignImpl`)
   instead of replacing the whole ref-counted object. Rebuilt clean, no
   behavioural change (same math), only the allocation is gone.
2. **Windows-portability source audit** (code review only, no Windows
   machine available): grepped all of `Source/` for POSIX/Apple-specific
   headers, `.mm` files, CoreFoundation/Objective-C symbols, `pthread_`/
   `dispatch_` calls -- found NONE. Every class uses only standard C++20 and
   cross-platform JUCE APIs, so nothing needed changing here (unlike
   [[gabcis-spectralcarve-pro]]'s own audit, which did find one real
   POSIX-only issue in a dev-only test file -- this project has no test
   files yet, so that specific bug class had nowhere to hide this round).
   Still NOT a build verification -- the actual Windows VST3 build remains
   genuinely untested until the user tries it there.

Reinstalled to `~/Library/Audio/Plug-Ins/VST3/MasterClear.vst3` and this
project's own `Build/VST3/` after the fix.

## v0.2.0 (2026-08-05) -- Release build + real measured CPU load

The user reported ~7-13% CPU in FL Studio's own performance monitor (both
playing and stopped) from the previously-installed DEBUG build and asked
why -- confirmed the two real causes rather than guessing:
1. The installed build was Debug (`-O0`, unoptimized, extra runtime checks)
   -- the same "Debug numbers are meaningless" lesson already documented in
   [[gabcis-phaselock-sub]]'s and [[gabcis-smart-mask-network]]'s own
   Phase-6 work, just not yet applied here since this project shipped its
   first build under a hard resource constraint.
2. The corrective DSP chain deliberately keeps running even while the DAW
   transport is stopped (documented in the v0.1.0 entry above) -- so a
   nonzero number at "stopped" is expected behaviour, not a bug, though it
   made the Debug-build inflation more visible/confusing to the user.

Added `Tests/LoadTest.cpp` + `Tests/CMakeLists.txt` (new
`MASTERCLEAR_BUILD_LOADTEST` option, `ON` by default) -- a standalone
console app that links directly against the plugin's own JUCE-generated
shared-code CMake target (`MasterClearPlugin`, the object library
`juce_add_plugin` creates from the exact same compiled `Source/*.cpp`) and
drives `MasterClearAudioProcessor::processBlock()` with synthetic broadband
program material (tone+harmonics+noise+periodic "kick" bursts) through a
FAKE always-`isPlaying`-true `AudioPlayHead`, specifically so the
WORST-CASE path (visualization/analysis pipeline active, not suspended) is
what gets measured -- directly answering the user's own question rather
than a best-case number.

Configured + built a proper Release tree at `/tmp/masterclear-build-release`
(`-DCMAKE_BUILD_TYPE=Release`, reuse this dir for any future Release work).
**3 consecutive `MasterClearLoadTest` runs, 20s simulated audio each:
1.585% / 1.800% / 1.823% single-instance CPU (~55-63x real-time)** --
comfortably inside the blueprint's <2%/thread target, and this is the
WORST case (playing, full analysis active); the stopped-transport case is
cheaper still since the FFT/visualization work is skipped. Reinstalled the
Release VST3 to `~/Library/Audio/Plug-Ins/VST3/MasterClear.vst3` and this
project's `Build/VST3/`+`Build/Standalone/`.

**Still open**: the user's own live re-test in FL Studio with the Release
build (to confirm the performance-monitor number now matches this
measurement); the still-skipped Catch2 correctness/regression suite; a real
Windows build/test.
