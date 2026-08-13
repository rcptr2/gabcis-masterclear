#pragma once

#include <juce_dsp/juce_dsp.h>

/**
    "Invisible" crest-factor reductor: 4x oversampled, zero-crossing-linear
    cubic soft-clip waveshaper (per the blueprint's exact f(x) formula),
    only engaging the extreme transient peaks. The oversampling factor is
    fixed (so the plugin's reported latency never changes after
    prepareToPlay), and the "amount" parameter is a dry/wet blend rather
    than a variable oversampling ratio -- keeps behaviour predictable and
    always able to fall fully back to a transparent passthrough at 0%.
*/
class CrestReducer
{
public:
    CrestReducer() = default;

    void prepare (const juce::dsp::ProcessSpec& spec);
    void reset();

    int getLatencySamples() const noexcept { return (int) oversampling.getLatencyInSamples(); }

    void setAmount (float newAmountPercent) noexcept { amountPercent = newAmountPercent; }

    /** In-place stereo processing. */
    void process (juce::dsp::AudioBlock<float>& block) noexcept;

    /** Peak gain reduction measured on the most recent block, in dB (>=0). */
    float getGainReductionDb() const noexcept { return gainReductionDb.load (std::memory_order_relaxed); }

private:
    static constexpr float kDriveDb  = 4.0f;  // pre-gain that pushes real peaks into the nonlinear zone
    static constexpr int   kOversampleFactor = 2; // 2 stages of 2x = 4x total, per the blueprint

    juce::dsp::Oversampling<float> oversampling { 2, kOversampleFactor,
                                                   juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };

    juce::AudioBuffer<float> dryBuffer;
    float amountPercent = 100.0f;
    std::atomic<float> gainReductionDb { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrestReducer)
};
