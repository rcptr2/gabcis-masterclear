#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "PluginParameters.h"
#include "CrossoverEngine.h"
#include "DeMudProcessor.h"
#include "CrestReducer.h"
#include "SpectrumAnalyzer.h"

/**
    Gabci's MasterClear
    This plugin was built by Claude Code (Sonnet 5), based on a joint idea by Gabor
    Tomori and Gemini, under Gabor Tomori's direction and with Gemini's review, in 2026.

    A pre-mastering "clean-up" processor: Mid/Side sub-bass focus (mono-collapses
    everything below a user-set crossover on the Side channel only), a dynamic,
    scale-invariant De-Mudder (200-500Hz / 2-4kHz masking-region relief), and an
    invisible, 4x-oversampled cubic soft-clip Crest-Factor reductor -- all per the
    project blueprint's 4-phase DSP chain.
*/
class MasterClearAudioProcessor : public juce::AudioProcessor
{
public:
    MasterClearAudioProcessor();
    ~MasterClearAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // --- GUI-facing, thread-safe accessors -------------------------------
    SpectrumAnalyzer& getSpectrumAnalyzer() noexcept { return spectrumAnalyzer; }
    float getMudReductionDb()   const noexcept { return deMud.getMudReductionDb(); }
    float getHarshReductionDb() const noexcept { return deMud.getHarshReductionDb(); }
    float getCrestReductionDb() const noexcept { return crestReducer.getGainReductionDb(); }
    float getInputLevelDb()     const noexcept { return inputLevelDb.load (std::memory_order_relaxed); }
    float getOutputLevelDb()    const noexcept { return outputLevelDb.load (std::memory_order_relaxed); }
    bool  isTransportPlaying()  const noexcept { return transportPlaying.load (std::memory_order_relaxed); }

    std::atomic<int>  displayQuality   { DisplayQualityOption::medium };
    std::atomic<bool> peakHoldEnabled  { true };

private:
    std::atomic<float>* subFocusFreqParam   = nullptr;
    std::atomic<float>* deMudAmountParam    = nullptr;
    std::atomic<float>* crestReductionParam = nullptr;
    std::atomic<float>* outputTrimParam     = nullptr;
    std::atomic<float>* bypassParam         = nullptr;

    CrossoverEngine  subCrossover;   // operates on the mono Side channel only
    DeMudProcessor   deMud;
    CrestReducer     crestReducer;
    SpectrumAnalyzer spectrumAnalyzer;

    juce::AudioBuffer<float> midBuffer, sideBuffer, sideLowBuffer, sideHighBuffer;
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> monoDisplayBuffer;

    juce::SmoothedValue<float> outputTrimSmoothedDb;
    juce::SmoothedValue<float> bypassMix; // 0 = fully bypassed(dry), 1 = fully wet

    std::atomic<float> inputLevelDb  { -100.0f };
    std::atomic<float> outputLevelDb { -100.0f };
    std::atomic<bool>  transportPlaying { false };

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterClearAudioProcessor)
};
