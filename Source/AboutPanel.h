#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class AboutPanel : public juce::Component
{
public:
    AboutPanel();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onClose;

private:
    juce::Label titleLabel, versionLabel, attributionLabel, testedLabel, closeHintLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AboutPanel)
};
