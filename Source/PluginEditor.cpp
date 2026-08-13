#include "PluginEditor.h"

namespace
{
    void configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& text,
                         juce::Component& parent)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        parent.addAndMakeVisible (slider);

        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (13.0f));
        parent.addAndMakeVisible (label);
    }
}

MasterClearAudioProcessorEditor::MasterClearAudioProcessorEditor (MasterClearAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), spectrumDisplay (p)
{
    setLookAndFeel (&lookAndFeel);

    titleLabel.setText ("Gabci's MasterClear", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, MasterClearLookAndFeel::accentCyan);
    addAndMakeVisible (titleLabel);

    addAndMakeVisible (aboutButton);
    aboutButton.onClick = [this] { showAbout(); };

    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, ParamIDs::bypass, bypassButton);

    addAndMakeVisible (peakHoldButton);
    peakHoldButton.setToggleState (processor.peakHoldEnabled.load(), juce::dontSendNotification);
    peakHoldButton.onClick = [this] { processor.peakHoldEnabled.store (peakHoldButton.getToggleState()); };

    displayQualityCombo.addItemList (DisplayQualityOption::labels, 1);
    displayQualityCombo.setSelectedItemIndex (processor.displayQuality.load(), juce::dontSendNotification);
    displayQualityCombo.onChange = [this]
    {
        processor.displayQuality.store (displayQualityCombo.getSelectedItemIndex());
    };
    addAndMakeVisible (displayQualityCombo);

    addAndMakeVisible (spectrumDisplay);

    configureKnob (subFocusSlider, subFocusLabel, "Sub Focus", *this);
    configureKnob (deMudSlider, deMudLabel, "De-Mud", *this);
    configureKnob (crestSlider, crestLabel, "Crest Reduction", *this);
    configureKnob (trimSlider, trimLabel, "Output Trim", *this);

    subFocusAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, ParamIDs::subFocusFreq, subFocusSlider);
    deMudAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, ParamIDs::deMudAmount, deMudSlider);
    crestAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, ParamIDs::crestReduction, crestSlider);
    trimAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, ParamIDs::outputTrim, trimSlider);

    setResizable (true, true);
    setResizeLimits (620, 420, 2200, 1500);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (940, 630);

    startTimerHz (30);
}

MasterClearAudioProcessorEditor::~MasterClearAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void MasterClearAudioProcessorEditor::showAbout()
{
    if (aboutPanel != nullptr)
        return;

    aboutPanel = std::make_unique<AboutPanel>();
    aboutPanel->onClose = [this]
    {
        removeChildComponent (aboutPanel.get());
        aboutPanel.reset();
    };
    addAndMakeVisible (*aboutPanel);
    aboutPanel->setBounds (getLocalBounds());
}

void MasterClearAudioProcessorEditor::timerCallback()
{
    const int quality = processor.displayQuality.load (std::memory_order_relaxed);
    const bool glowEnabled = quality < DisplayQualityOption::low;

    const float mud = std::abs (processor.getMudReductionDb());
    const float harsh = std::abs (processor.getHarshReductionDb());
    const float deMudGlow = juce::jlimit (0.0f, 1.0f, (mud + harsh) / 3.0f);

    const float crestGlow = juce::jlimit (0.0f, 1.0f, processor.getCrestReductionDb() / 6.0f);

    const float inputActivity = juce::jlimit (0.0f, 1.0f, (processor.getInputLevelDb() + 40.0f) / 40.0f);

    auto* trimParam = processor.apvts.getRawParameterValue (ParamIDs::outputTrim);
    const float trimGlow = juce::jlimit (0.0f, 1.0f, std::abs (trimParam != nullptr ? trimParam->load() : 0.0f) / 12.0f);

    for (auto* slider : { &deMudSlider, &crestSlider, &subFocusSlider, &trimSlider })
        slider->getProperties().set ("glowEnabled", glowEnabled);

    deMudSlider.getProperties().set ("glowAmount", deMudGlow);
    crestSlider.getProperties().set ("glowAmount", crestGlow);
    subFocusSlider.getProperties().set ("glowAmount", inputActivity);
    trimSlider.getProperties().set ("glowAmount", trimGlow);

    repaint();
}

void MasterClearAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (MasterClearLookAndFeel::bgColour);
}

void MasterClearAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    const float scale = juce::jmin (bounds.getWidth() / 940.0f, bounds.getHeight() / 630.0f);

    auto header = bounds.removeFromTop (juce::roundToInt (54 * scale));
    titleLabel.setBounds (header.removeFromLeft (juce::roundToInt (260 * scale)).reduced (8));
    aboutButton.setBounds (header.removeFromRight (juce::roundToInt (80 * scale)).reduced (8));
    peakHoldButton.setBounds (header.removeFromRight (juce::roundToInt (110 * scale)).reduced (8));
    displayQualityCombo.setBounds (header.removeFromRight (juce::roundToInt (140 * scale)).reduced (8));
    bypassButton.setBounds (header.removeFromRight (juce::roundToInt (100 * scale)).reduced (8));

    bounds.reduce (juce::roundToInt (12 * scale), juce::roundToInt (12 * scale));

    auto knobRow = bounds.removeFromBottom (juce::roundToInt (140 * scale));
    spectrumDisplay.setBounds (bounds);

    const int knobWidth = knobRow.getWidth() / 4;
    for (auto pair : { std::pair<juce::Slider*, juce::Label*> (&subFocusSlider, &subFocusLabel),
                        std::pair<juce::Slider*, juce::Label*> (&deMudSlider, &deMudLabel),
                        std::pair<juce::Slider*, juce::Label*> (&crestSlider, &crestLabel),
                        std::pair<juce::Slider*, juce::Label*> (&trimSlider, &trimLabel) })
    {
        auto area = knobRow.removeFromLeft (knobWidth).reduced (juce::roundToInt (10 * scale));
        auto labelArea = area.removeFromBottom (juce::roundToInt (18 * scale));
        pair.second->setBounds (labelArea);
        pair.first->setBounds (area);
    }

    if (aboutPanel != nullptr)
        aboutPanel->setBounds (getLocalBounds());
}
