#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace ParamIDs
{
    static const juce::String subFocusFreq  { "subFocusFreq" };
    static const juce::String deMudAmount   { "deMudAmount" };
    static const juce::String crestReduction{ "crestReduction" };
    static const juce::String outputTrim    { "outputTrim" };
    static const juce::String bypass        { "bypass" };
}

namespace DisplayQualityOption
{
    enum Index { extreme = 0, high, medium, low, performance, numOptions };
    static const juce::StringArray labels { "Extreme", "High", "Medium", "Low", "Performance" };
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
