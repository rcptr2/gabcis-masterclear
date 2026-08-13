#include "SpectrumAnalyzer.h"

SpectrumAnalyzer::SpectrumAnalyzer()
{
    computeReferenceCurve();
}

void SpectrumAnalyzer::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    computeReferenceCurve();
    reset();
}

void SpectrumAnalyzer::reset()
{
    ringBuffer.fill (0.0f);
    ringWriteIndex = 0;
    samplesSinceLastHop = 0;
    for (auto& buf : publishedMagnitudes)
        buf.fill (-100.0f);
}

void SpectrumAnalyzer::computeReferenceCurve()
{
    const double nyquist = juce::jmax (1.0, sampleRate * 0.5);
    for (int band = 0; band < kNumBands; ++band)
    {
        const double freq = juce::jmax (20.0, (double) band / (double) kNumBands * nyquist);
        // -3dB per octave relative to a 1kHz anchor.
        const double octavesFrom1k = std::log2 (freq / 1000.0);
        referenceCurveDb[(size_t) band] = (float) (-3.0 * octavesFrom1k);
    }
}

void SpectrumAnalyzer::pushBlock (const float* monoSamples, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        ringBuffer[(size_t) ringWriteIndex] = monoSamples[i];
        ringWriteIndex = (ringWriteIndex + 1) % kFftSize;
        ++samplesSinceLastHop;

        if (samplesSinceLastHop < kHopSize)
            continue;
        samplesSinceLastHop = 0;

        // Unwrap the ring buffer into the FFT workspace, oldest sample first.
        for (int n = 0; n < kFftSize; ++n)
            fftWorkspace[(size_t) n] = ringBuffer[(size_t) ((ringWriteIndex + n) % kFftSize)];

        window.multiplyWithWindowingTable (fftWorkspace.data(), (size_t) kFftSize);
        std::fill (fftWorkspace.begin() + kFftSize, fftWorkspace.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftWorkspace.data());

        const int writeIdx = 1 - readBufferIndex.load (std::memory_order_relaxed);
        auto& target = publishedMagnitudes[(size_t) writeIdx];

        const double nyquist = juce::jmax (1.0, sampleRate * 0.5);
        const double binHz = sampleRate / (double) kFftSize;

        for (int band = 0; band < kNumBands; ++band)
        {
            const double freqLo = (double) band       / (double) kNumBands * nyquist;
            const double freqHi = (double) (band + 1) / (double) kNumBands * nyquist;
            int binLo = juce::jlimit (0, kFftSize / 2, (int) (freqLo / binHz));
            int binHi = juce::jlimit (binLo + 1, kFftSize / 2, (int) (freqHi / binHz));

            float maxMag = 0.0f;
            for (int b = binLo; b < binHi; ++b)
                maxMag = juce::jmax (maxMag, fftWorkspace[(size_t) b]);

            const float refGain = (float) kFftSize * 0.5f; // approx Hann coherent-gain normalisation
            const float normalisedMag = maxMag / juce::jmax (1.0e-9f, refGain);
            target[(size_t) band] = juce::Decibels::gainToDecibels (normalisedMag, -100.0f);
        }

        readBufferIndex.store (writeIdx, std::memory_order_release);
    }
}

void SpectrumAnalyzer::getLatestMagnitudesDb (std::array<float, kNumBands>& out) const noexcept
{
    out = publishedMagnitudes[(size_t) readBufferIndex.load (std::memory_order_acquire)];
}
