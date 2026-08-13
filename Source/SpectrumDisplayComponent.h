#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

/**
    Linear-frequency, ~10s-perceived-continuous live spectrum display (per
    the blueprint's "if not a waveform, a linear spectrum, marking the
    correction bands" option). The De-Mud stage's two problem bands (~350Hz
    "mud", ~3000Hz "harshness") are highlighted directly from the real,
    currently-applied gain-reduction values: amber while actively cutting
    (the plugin's only possible correction direction), green when that band
    is currently clean/untouched. An optional 500ms peak-hold line can be
    toggled independently. Refresh rate and glow cost scale with the
    processor's Display Quality tier (Extreme=60Hz down to Performance=8Hz).
*/
class SpectrumDisplayComponent : public juce::Component,
                                  private juce::Timer
{
public:
    explicit SpectrumDisplayComponent (MasterClearAudioProcessor& processorToUse);
    ~SpectrumDisplayComponent() override = default;

    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    void timerCallback() override;
    int refreshHzForQuality (int quality) const noexcept;

    MasterClearAudioProcessor& processor;

    std::array<float, SpectrumAnalyzer::kNumBands> magnitudesDb {};
    std::array<float, SpectrumAnalyzer::kNumBands> peakDb {};
    std::array<double, SpectrumAnalyzer::kNumBands> peakHoldUntilMs {};

    int lastAppliedQuality = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumDisplayComponent)
};
