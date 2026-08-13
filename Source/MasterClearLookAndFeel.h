#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Clean, dark, professional theme with an amber/cyan accent split (cyan =
    neutral/headroom, amber = active correction). Rotary sliders can carry a
    live "glowAmount" (0-1) Component property, set each GUI-timer tick from
    a real DSP activity value -- the arc glows brighter the harder that
    stage is currently working, per the spec's "elements glow with the
    passing signal" requirement. Glow is skipped entirely when the slider's
    "glowEnabled" property is false (Low/Performance display-quality tiers).
*/
class MasterClearLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static const juce::Colour bgColour;
    static const juce::Colour panelColour;
    static const juce::Colour accentCyan;
    static const juce::Colour accentAmber;
    static const juce::Colour accentGreen;
    static const juce::Colour textColour;
    static const juce::Colour dimTextColour;

    MasterClearLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                            float sliderPosProportional, float rotaryStartAngle, float rotaryEndAngle,
                            juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                            bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
};
