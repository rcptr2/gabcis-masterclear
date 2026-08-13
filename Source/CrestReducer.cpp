#include "CrestReducer.h"

namespace
{
    // The blueprint's own zero-crossing-linear cubic soft clipper:
    //   f(x) = x - x^3/3         for |x| <= 1
    //   f(x) = sign(x) * 2/3     for |x| > 1
    inline float cubicSoftClip (float x) noexcept
    {
        if (x > 1.0f)  return 2.0f / 3.0f;
        if (x < -1.0f) return -2.0f / 3.0f;
        return x - (x * x * x) / 3.0f;
    }
}

void CrestReducer::prepare (const juce::dsp::ProcessSpec& spec)
{
    oversampling.initProcessing ((size_t) spec.maximumBlockSize);
    oversampling.reset();
    dryBuffer.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize);
}

void CrestReducer::reset()
{
    oversampling.reset();
}

void CrestReducer::process (juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto numChannels = block.getNumChannels();
    const auto numSamples  = block.getNumSamples();
    if (numSamples == 0)
        return;

    const float wetMix = juce::jlimit (0.0f, 1.0f, amountPercent / 100.0f);

    dryBuffer.setSize ((int) numChannels, (int) numSamples, false, false, true);
    for (size_t ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom ((int) ch, 0, block.getChannelPointer (ch), (int) numSamples);

    const float driveGain = juce::Decibels::decibelsToGain (kDriveDb);
    const float makeupGain = 1.0f / driveGain;

    auto oversampledBlock = oversampling.processSamplesUp (block);

    float peakInDb = -120.0f, peakOutDb = -120.0f;
    for (size_t ch = 0; ch < oversampledBlock.getNumChannels(); ++ch)
    {
        auto* samples = oversampledBlock.getChannelPointer (ch);
        for (size_t i = 0; i < oversampledBlock.getNumSamples(); ++i)
        {
            const float in = samples[i] * driveGain;
            peakInDb = juce::jmax (peakInDb, juce::Decibels::gainToDecibels (std::abs (in)));
            const float out = cubicSoftClip (in) * makeupGain;
            peakOutDb = juce::jmax (peakOutDb, juce::Decibels::gainToDecibels (std::abs (out)));
            samples[i] = out;
        }
    }

    oversampling.processSamplesDown (block);

    gainReductionDb.store (juce::jmax (0.0f, peakInDb - peakOutDb), std::memory_order_relaxed);

    for (size_t ch = 0; ch < numChannels; ++ch)
    {
        auto* wet = block.getChannelPointer (ch);
        const auto* dry = dryBuffer.getReadPointer ((int) ch);
        for (size_t i = 0; i < numSamples; ++i)
            wet[i] = dry[i] * (1.0f - wetMix) + wet[i] * wetMix;
    }
}
