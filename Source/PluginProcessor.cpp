#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr double kBypassSmoothingSeconds = 0.02;
    constexpr double kTrimSmoothingSeconds   = 0.02;
}

MasterClearAudioProcessor::MasterClearAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    subFocusFreqParam   = apvts.getRawParameterValue (ParamIDs::subFocusFreq);
    deMudAmountParam    = apvts.getRawParameterValue (ParamIDs::deMudAmount);
    crestReductionParam = apvts.getRawParameterValue (ParamIDs::crestReduction);
    outputTrimParam     = apvts.getRawParameterValue (ParamIDs::outputTrim);
    bypassParam         = apvts.getRawParameterValue (ParamIDs::bypass);
}

bool MasterClearAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MasterClearAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec stereoSpec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    juce::dsp::ProcessSpec monoSpec   { sampleRate, (juce::uint32) samplesPerBlock, 1 };

    subCrossover.prepare (monoSpec);
    deMud.prepare (stereoSpec);
    crestReducer.prepare (stereoSpec);
    spectrumAnalyzer.prepare (sampleRate);

    midBuffer.setSize (1, samplesPerBlock);
    sideBuffer.setSize (1, samplesPerBlock);
    sideLowBuffer.setSize (1, samplesPerBlock);
    sideHighBuffer.setSize (1, samplesPerBlock);
    dryBuffer.setSize (2, samplesPerBlock);
    monoDisplayBuffer.setSize (1, samplesPerBlock);

    outputTrimSmoothedDb.reset (sampleRate, kTrimSmoothingSeconds);
    outputTrimSmoothedDb.setCurrentAndTargetValue (outputTrimParam != nullptr ? outputTrimParam->load() : 0.0f);

    bypassMix.reset (sampleRate, kBypassSmoothingSeconds);
    bypassMix.setCurrentAndTargetValue (bypassParam != nullptr && bypassParam->load() > 0.5f ? 0.0f : 1.0f);

    setLatencySamples (crestReducer.getLatencySamples());
}

void MasterClearAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0 || buffer.getNumChannels() < 2)
        return;

    // Detect transport state so the (comparatively expensive) analysis /
    // visualisation pipeline can suspend itself as soon as the DAW stops --
    // the corrective DSP chain itself stays live regardless, since a host
    // may still feed live audio through a stopped transport (monitoring).
    bool isPlaying = false;
    if (auto* playHead = getPlayHead())
        if (auto position = playHead->getPosition())
            isPlaying = position->getIsPlaying();
    transportPlaying.store (isPlaying, std::memory_order_relaxed);

    dryBuffer.setSize (2, numSamples, false, false, true);
    dryBuffer.copyFrom (0, 0, buffer, 0, 0, numSamples);
    dryBuffer.copyFrom (1, 0, buffer, 1, 0, numSamples);

    if (! isPlaying)
        inputLevelDb.store (juce::Decibels::gainToDecibels (dryBuffer.getRMSLevel (0, 0, numSamples), -100.0f),
                             std::memory_order_relaxed);
    else
        inputLevelDb.store (juce::Decibels::gainToDecibels (
            juce::jmax (dryBuffer.getRMSLevel (0, 0, numSamples), dryBuffer.getRMSLevel (1, 0, numSamples)), -100.0f),
            std::memory_order_relaxed);

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    midBuffer.setSize (1, numSamples, false, false, true);
    sideBuffer.setSize (1, numSamples, false, false, true);
    sideLowBuffer.setSize (1, numSamples, false, false, true);
    sideHighBuffer.setSize (1, numSamples, false, false, true);

    auto* mid  = midBuffer.getWritePointer (0);
    auto* side = sideBuffer.getWritePointer (0);

    // --- Phase 2: Mid/Side sub-focus -------------------------------------
    for (int i = 0; i < numSamples; ++i)
    {
        mid[i]  = 0.5f * (left[i] + right[i]);
        side[i] = 0.5f * (left[i] - right[i]);
    }

    subCrossover.setCrossoverFrequency (subFocusFreqParam != nullptr ? subFocusFreqParam->load() : 120.0f);

    juce::dsp::AudioBlock<const float> sideBlockIn (sideBuffer);
    juce::dsp::AudioBlock<float> sideLowBlock (sideLowBuffer);
    juce::dsp::AudioBlock<float> sideHighBlock (sideHighBuffer);
    subCrossover.process (sideBlockIn, sideLowBlock, sideHighBlock);

    const auto* sideHigh = sideHighBuffer.getReadPointer (0);
    for (int i = 0; i < numSamples; ++i)
    {
        left[i]  = mid[i] + sideHigh[i];
        right[i] = mid[i] - sideHigh[i];
    }

    // --- Phase 3: dynamic De-Mudder --------------------------------------
    juce::dsp::AudioBlock<float> stereoBlock (buffer);
    deMud.setAmount (deMudAmountParam != nullptr ? deMudAmountParam->load() : 100.0f);
    deMud.process (stereoBlock);

    // --- Phase 4: invisible Crest-Factor reductor ------------------------
    crestReducer.setAmount (crestReductionParam != nullptr ? crestReductionParam->load() : 100.0f);
    crestReducer.process (stereoBlock);

    // --- Output trim -------------------------------------------------------
    const float targetTrimDb = outputTrimParam != nullptr ? outputTrimParam->load() : 0.0f;
    outputTrimSmoothedDb.setTargetValue (targetTrimDb);
    for (int i = 0; i < numSamples; ++i)
    {
        const float gain = juce::Decibels::decibelsToGain (outputTrimSmoothedDb.getNextValue());
        left[i]  *= gain;
        right[i] *= gain;
    }

    // --- Bypass (click-free crossfade, DSP keeps running underneath) ------
    const bool bypassed = bypassParam != nullptr && bypassParam->load() > 0.5f;
    bypassMix.setTargetValue (bypassed ? 0.0f : 1.0f);
    const auto* dryL = dryBuffer.getReadPointer (0);
    const auto* dryR = dryBuffer.getReadPointer (1);
    for (int i = 0; i < numSamples; ++i)
    {
        const float wet = bypassMix.getNextValue();
        left[i]  = dryL[i] * (1.0f - wet) + left[i]  * wet;
        right[i] = dryR[i] * (1.0f - wet) + right[i] * wet;
    }

    if (isPlaying)
    {
        outputLevelDb.store (juce::Decibels::gainToDecibels (
            juce::jmax (buffer.getRMSLevel (0, 0, numSamples), buffer.getRMSLevel (1, 0, numSamples)), -100.0f),
            std::memory_order_relaxed);

        monoDisplayBuffer.setSize (1, numSamples, false, false, true);
        auto* monoOut = monoDisplayBuffer.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
            monoOut[i] = 0.5f * (left[i] + right[i]);
        spectrumAnalyzer.pushBlock (monoOut, numSamples);
    }
}

void MasterClearAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("displayQuality", displayQuality.load(), nullptr);
    state.setProperty ("peakHoldEnabled", peakHoldEnabled.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void MasterClearAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);
    displayQuality.store (state.getProperty ("displayQuality", DisplayQualityOption::medium));
    peakHoldEnabled.store ((bool) state.getProperty ("peakHoldEnabled", true));
}

juce::AudioProcessorEditor* MasterClearAudioProcessor::createEditor()
{
    return new MasterClearAudioProcessorEditor (*this);
}

// This creates new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MasterClearAudioProcessor();
}
