#include "MasterClearLookAndFeel.h"

const juce::Colour MasterClearLookAndFeel::bgColour       { 0xff14171c };
const juce::Colour MasterClearLookAndFeel::panelColour    { 0xff1e232b };
const juce::Colour MasterClearLookAndFeel::accentCyan     { 0xff29d9c2 };
const juce::Colour MasterClearLookAndFeel::accentAmber    { 0xffff9345 };
const juce::Colour MasterClearLookAndFeel::accentGreen    { 0xff54d98c };
const juce::Colour MasterClearLookAndFeel::textColour     { 0xffe7ecf1 };
const juce::Colour MasterClearLookAndFeel::dimTextColour  { 0xff8b93a1 };

MasterClearLookAndFeel::MasterClearLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, bgColour);
    setColour (juce::Slider::textBoxTextColourId, textColour);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, textColour);
    setColour (juce::ComboBox::backgroundColourId, panelColour);
    setColour (juce::ComboBox::textColourId, textColour);
    setColour (juce::ComboBox::outlineColourId, dimTextColour.withAlpha (0.4f));
    setColour (juce::PopupMenu::backgroundColourId, panelColour);
    setColour (juce::PopupMenu::textColourId, textColour);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accentCyan.withAlpha (0.3f));
    setColour (juce::ToggleButton::textColourId, textColour);
    setColour (juce::TextButton::buttonColourId, panelColour);
    setColour (juce::TextButton::textColourOffId, textColour);
}

void MasterClearLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                                float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                                juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const float glowAmount = (float) slider.getProperties().getWithDefault ("glowAmount", 0.0f);
    const bool  glowEnabled = (bool) slider.getProperties().getWithDefault ("glowEnabled", true);

    if (glowEnabled && glowAmount > 0.01f)
    {
        for (int pass = 3; pass >= 1; --pass)
        {
            const float passRadius = radius * (1.0f + 0.09f * (float) pass);
            const float alpha = glowAmount * (0.16f / (float) pass);
            g.setColour (accentAmber.withAlpha (alpha));
            juce::Path glowArc;
            glowArc.addCentredArc (centre.x, centre.y, passRadius, passRadius, 0.0f,
                                    rotaryStartAngle, angle, true);
            g.strokePath (glowArc, juce::PathStrokeType (4.0f + (float) pass, juce::PathStrokeType::curved,
                                                           juce::PathStrokeType::rounded));
        }
    }

    // Track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius * 0.82f, radius * 0.82f, 0.0f,
                          rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (panelColour.brighter (0.15f));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active arc
    juce::Path active;
    active.addCentredArc (centre.x, centre.y, radius * 0.82f, radius * 0.82f, 0.0f,
                           rotaryStartAngle, angle, true);
    g.setColour (glowAmount > 0.01f ? accentAmber : accentCyan);
    g.strokePath (active, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Knob body
    const auto knobBounds = juce::Rectangle<float> (radius * 1.1f, radius * 1.1f).withCentre (centre);
    g.setColour (panelColour);
    g.fillEllipse (knobBounds);
    g.setColour (dimTextColour.withAlpha (0.5f));
    g.drawEllipse (knobBounds, 1.0f);

    // Pointer
    juce::Path pointer;
    const float pointerLength = radius * 0.62f;
    pointer.addRectangle (-1.4f, -pointerLength, 2.8f, pointerLength * 0.55f);
    g.setColour (textColour);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void MasterClearLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                                bool shouldDrawButtonAsHighlighted, bool)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = button.getToggleState();

    g.setColour (on ? accentAmber.withAlpha (0.85f) : panelColour.brighter (shouldDrawButtonAsHighlighted ? 0.1f : 0.0f));
    g.fillRoundedRectangle (bounds, bounds.getHeight() * 0.5f);
    g.setColour (dimTextColour.withAlpha (0.5f));
    g.drawRoundedRectangle (bounds, bounds.getHeight() * 0.5f, 1.0f);

    g.setColour (on ? juce::Colours::black : textColour);
    g.setFont (juce::Font (juce::FontOptions (juce::jmin (14.0f, bounds.getHeight() * 0.55f))));
    g.drawFittedText (button.getButtonText(), bounds.toNearestInt(), juce::Justification::centred, 1);
}

juce::Font MasterClearLookAndFeel::getLabelFont (juce::Label&)
{
    return juce::Font (juce::FontOptions (14.0f));
}

juce::Font MasterClearLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (13.0f));
}
