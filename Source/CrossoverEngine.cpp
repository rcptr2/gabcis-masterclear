#include "CrossoverEngine.h"

namespace
{
    constexpr float kDefaultCrossoverHz = 120.0f;
    constexpr double kSmoothingTimeSeconds = 0.05;
}

void CrossoverEngine::prepare (const juce::dsp::ProcessSpec& spec)
{
    filter.prepare (spec);

    smoothedFrequency.reset (spec.sampleRate, kSmoothingTimeSeconds);
    smoothedFrequency.setCurrentAndTargetValue (kDefaultCrossoverHz);
    filter.setCutoffFrequency (kDefaultCrossoverHz);
}

void CrossoverEngine::reset()
{
    filter.reset();
}

void CrossoverEngine::setCrossoverFrequency (float newFrequencyHz) noexcept
{
    smoothedFrequency.setTargetValue (newFrequencyHz);
}

void CrossoverEngine::process (const juce::dsp::AudioBlock<const float>& input,
                                juce::dsp::AudioBlock<float>& lowBand,
                                juce::dsp::AudioBlock<float>& highBand) noexcept
{
    jassert (input.getNumChannels() == lowBand.getNumChannels());
    jassert (input.getNumChannels() == highBand.getNumChannels());
    jassert (input.getNumSamples()  == lowBand.getNumSamples());
    jassert (input.getNumSamples()  == highBand.getNumSamples());

    const auto numChannels = input.getNumChannels();
    const auto numSamples  = input.getNumSamples();

    if (smoothedFrequency.isSmoothing())
        filter.setCutoffFrequency (smoothedFrequency.skip ((int) numSamples));

    for (size_t channel = 0; channel < numChannels; ++channel)
    {
        const auto* inSamples = input.getChannelPointer (channel);
        auto* lowSamples      = lowBand.getChannelPointer (channel);
        auto* highSamples     = highBand.getChannelPointer (channel);

        for (size_t i = 0; i < numSamples; ++i)
            filter.processSample ((int) channel, inSamples[i], lowSamples[i], highSamples[i]);
    }
}
