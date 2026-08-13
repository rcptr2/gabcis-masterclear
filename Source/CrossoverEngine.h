#pragma once

#include <juce_dsp/juce_dsp.h>

/**
    Splits an input signal (any channel count) into Low and High bands via a
    4th-order (24dB/oct) Linkwitz-Riley crossover, using a single
    juce::dsp::LinkwitzRileyFilter's dual-output processSample() overload.
    Used on MasterClear's Side (M/S) channel: the Low band below the cutoff
    is discarded by the caller so the sub-bass content collapses to mono,
    while the High band is kept and folded back into a full-bandwidth Side.
*/
class CrossoverEngine
{
public:
    CrossoverEngine() = default;

    void prepare (const juce::dsp::ProcessSpec& spec);
    void reset();

    void setCrossoverFrequency (float newFrequencyHz) noexcept;

    void process (const juce::dsp::AudioBlock<const float>& input,
                  juce::dsp::AudioBlock<float>& lowBand,
                  juce::dsp::AudioBlock<float>& highBand) noexcept;

private:
    juce::dsp::LinkwitzRileyFilter<float> filter;
    juce::SmoothedValue<float> smoothedFrequency;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrossoverEngine)
};
