#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

/**
    Dynamic, scale-invariant "de-mudder": watches two problem regions
    (approx. 350Hz "mud" and 3000Hz "harshness", the blueprint's 200-500Hz
    and 2-4kHz masking bands) relative to the signal's OWN broadband level
    -- never an absolute threshold, so it behaves consistently regardless of
    input gain staging -- and applies a gentle, dynamic, band-limited
    attenuation (max 1.5dB per band) whenever a band sits further above the
    broadband level than a pink-noise-shaped mix would predict.

    This targets the same problem the blueprint's FHT/pink-noise-profile
    design does, but via cheap per-block RMS envelope detection + IIR peak
    filters instead of a full spectral (STFT) subtraction: no added latency,
    a small, fixed CPU cost, and the same "never boost, only gently shave
    accumulated masking energy" behaviour.
*/
class DeMudProcessor
{
public:
    DeMudProcessor() = default;

    void prepare (const juce::dsp::ProcessSpec& spec);
    void reset();

    /** 0-100, scales how strongly detected excess energy is attenuated. */
    void setAmount (float newAmountPercent) noexcept { amountPercent = newAmountPercent; }

    /** In-place stereo (or mono) processing. */
    void process (juce::dsp::AudioBlock<float>& block) noexcept;

    /** Thread-safe (audio-thread writer, GUI-thread reader) snapshot of the
        currently-applied reduction, in dB (0 = no correction, negative). */
    float getMudReductionDb()   const noexcept { return mudReductionDb.load (std::memory_order_relaxed); }
    float getHarshReductionDb() const noexcept { return harshReductionDb.load (std::memory_order_relaxed); }

private:
    static constexpr float kMudFreqHz   = 350.0f;
    static constexpr float kHarshFreqHz = 3000.0f;
    static constexpr float kMaxCutDb    = 1.5f;

    double sampleRate = 44100.0;

    // Detection band-pass filters (mono-summed detection signal).
    juce::dsp::IIR::Filter<float> mudDetectFilter, harshDetectFilter;

    // The actual corrective bell filters, one instance per channel.
    std::array<juce::dsp::IIR::Filter<float>, 2> mudCutFilter, harshCutFilter;

    float broadbandEnvelope = 0.0f, mudEnvelope = 0.0f, harshEnvelope = 0.0f;
    juce::SmoothedValue<float> mudGainSmoothed, harshGainSmoothed;

    std::atomic<float> mudReductionDb   { 0.0f };
    std::atomic<float> harshReductionDb { 0.0f };

    float amountPercent = 100.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeMudProcessor)
};
