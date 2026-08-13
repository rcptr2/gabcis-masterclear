#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "MasterClearLookAndFeel.h"
#include "SpectrumDisplayComponent.h"
#include "AboutPanel.h"

class MasterClearAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit MasterClearAudioProcessorEditor (MasterClearAudioProcessor&);
    ~MasterClearAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showAbout();

    MasterClearAudioProcessor& processor;
    MasterClearLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    juce::TextButton aboutButton { "About" };
    juce::ToggleButton bypassButton { "Bypass" };
    juce::ToggleButton peakHoldButton { "Peak Hold" };
    juce::ComboBox displayQualityCombo;

    SpectrumDisplayComponent spectrumDisplay;

    juce::Slider subFocusSlider, deMudSlider, crestSlider, trimSlider;
    juce::Label subFocusLabel, deMudLabel, crestLabel, trimLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> subFocusAttachment, deMudAttachment,
        crestAttachment, trimAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    std::unique_ptr<AboutPanel> aboutPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterClearAudioProcessorEditor)
};
