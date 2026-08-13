#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

/**
    Display-only real-time FFT analyzer. Decoupled from the actual
    corrective DSP (DeMudProcessor/CrestReducer) on purpose: the correction
    is cheap per-block RMS envelope detection, but the on-screen linear
    spectrum wants a proper FFT trace. Lock-free double-buffered publish
    (same proven pattern used across the Gabci plugin family) so the GUI
    thread never touches audio-thread state directly.
*/
class SpectrumAnalyzer
{
public:
    static constexpr int kFftOrder  = 11;                 // 2048-point FFT
    static constexpr int kFftSize   = 1 << kFftOrder;
    static constexpr int kHopSize   = kFftSize / 4;        // 4x overlap
    static constexpr int kNumBands  = 220;                 // linear-frequency display bands

    SpectrumAnalyzer();

    void prepare (double newSampleRate);
    void reset();

    /** Call once per audio block from the audio thread with a mono-summed
        signal (already the plugin's final processed output). */
    void pushBlock (const float* monoSamples, int numSamples) noexcept;

    /** GUI-thread read: magnitudes in dB (approx -100..0), one per band,
        linearly spaced from 0Hz to Nyquist. */
    void getLatestMagnitudesDb (std::array<float, kNumBands>& out) const noexcept;

    /** A fixed, precomputed -3dB/octave "ideal pink mix" reference curve,
        in dB relative to 1kHz, for the GUI to compare against and colour
        the trace by (above reference = still-excess energy / cut region,
        below = headroom / no correction needed). */
    const std::array<float, kNumBands>& getReferenceCurveDb() const noexcept { return referenceCurveDb; }

    double getSampleRate() const noexcept { return sampleRate; }

private:
    void computeReferenceCurve();

    double sampleRate = 44100.0;

    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann };

    std::array<float, (size_t) kFftSize * 2> fftWorkspace {};
    std::array<float, (size_t) kFftSize> ringBuffer {};
    int ringWriteIndex = 0;
    int samplesSinceLastHop = 0;

    std::array<std::array<float, kNumBands>, 2> publishedMagnitudes {};
    std::atomic<int> readBufferIndex { 0 };

    std::array<float, kNumBands> referenceCurveDb {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumAnalyzer)
};
