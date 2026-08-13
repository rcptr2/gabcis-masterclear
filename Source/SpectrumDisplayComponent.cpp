#include "SpectrumDisplayComponent.h"
#include "MasterClearLookAndFeel.h"
#include "PluginParameters.h"

namespace
{
    constexpr float kMinDb = -90.0f, kMaxDb = 0.0f;
    constexpr double kPeakHoldMs = 500.0;
    constexpr double kPeakDecayDbPerMs = 24.0 / 1000.0; // ~24dB/sec fall after the hold

    float freqForBand (int band, int numBands, double sampleRate) noexcept
    {
        const double nyquist = juce::jmax (1.0, sampleRate * 0.5);
        return (float) ((double) band / (double) numBands * nyquist);
    }
}

SpectrumDisplayComponent::SpectrumDisplayComponent (MasterClearAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    magnitudesDb.fill (kMinDb);
    peakDb.fill (kMinDb);
    peakHoldUntilMs.fill (0.0);
    startTimerHz (30);
}

int SpectrumDisplayComponent::refreshHzForQuality (int quality) const noexcept
{
    switch (quality)
    {
        case DisplayQualityOption::extreme:     return 60;
        case DisplayQualityOption::high:        return 45;
        case DisplayQualityOption::medium:      return 30;
        case DisplayQualityOption::low:         return 15;
        case DisplayQualityOption::performance: default: return 8;
    }
}

void SpectrumDisplayComponent::timerCallback()
{
    const int quality = processor.displayQuality.load (std::memory_order_relaxed);
    if (quality != lastAppliedQuality)
    {
        lastAppliedQuality = quality;
        startTimerHz (refreshHzForQuality (quality));
    }

    // Freeze the display outright while the DAW transport is stopped -- the
    // processor itself already stops feeding the analyzer in that state.
    if (! processor.isTransportPlaying())
        return;

    processor.getSpectrumAnalyzer().getLatestMagnitudesDb (magnitudesDb);

    if (processor.peakHoldEnabled.load (std::memory_order_relaxed))
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        for (size_t i = 0; i < magnitudesDb.size(); ++i)
        {
            if (magnitudesDb[i] >= peakDb[i])
            {
                peakDb[i] = magnitudesDb[i];
                peakHoldUntilMs[i] = now + kPeakHoldMs;
            }
            else if (now > peakHoldUntilMs[i])
            {
                peakDb[i] = juce::jmax (magnitudesDb[i], peakDb[i] - (float) (kPeakDecayDbPerMs * (1000.0 / refreshHzForQuality (quality))));
            }
        }
    }

    repaint();
}

void SpectrumDisplayComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (MasterClearLookAndFeel::panelColour);
    g.fillRoundedRectangle (bounds, 8.0f);

    if (! processor.isTransportPlaying())
    {
        g.setColour (MasterClearLookAndFeel::dimTextColour);
        g.setFont (juce::Font (juce::FontOptions (juce::jmin (16.0f, bounds.getHeight() * 0.08f))));
        g.drawFittedText ("Transport stopped -- analysis paused", bounds.toNearestInt(),
                           juce::Justification::centred, 1);
        return;
    }

    const auto plotArea = bounds.reduced (bounds.getWidth() * 0.02f, bounds.getHeight() * 0.06f);
    const int numBands = (int) magnitudesDb.size();
    const double sampleRate = processor.getSpectrumAnalyzer().getSampleRate();

    auto xForBand = [&] (int band) { return plotArea.getX() + plotArea.getWidth() * ((float) band / (float) (numBands - 1)); };
    auto yForDb   = [&] (float db)  { return plotArea.getBottom() - plotArea.getHeight() * juce::jlimit (0.0f, 1.0f, (db - kMinDb) / (kMaxDb - kMinDb)); };

    // Mud / harsh band highlight rectangles, coloured by the REAL, currently
    // -applied correction: amber while cutting, green while clean.
    auto drawBandHighlight = [&] (float freqLo, float freqHi, float reductionDb)
    {
        const float bandLo = (float) (freqLo / (juce::jmax (1.0, sampleRate * 0.5)) * numBands);
        const float bandHi = (float) (freqHi / (juce::jmax (1.0, sampleRate * 0.5)) * numBands);
        const float x0 = xForBand ((int) bandLo);
        const float x1 = xForBand ((int) juce::jmin ((float) numBands - 1, bandHi));
        const bool cutting = reductionDb < -0.05f;
        const float intensity = juce::jlimit (0.0f, 1.0f, std::abs (reductionDb) / 1.5f);
        const auto colour = cutting ? MasterClearLookAndFeel::accentAmber : MasterClearLookAndFeel::accentGreen;
        g.setColour (colour.withAlpha (cutting ? juce::jmax (0.12f, intensity * 0.35f) : 0.08f));
        g.fillRect (juce::Rectangle<float> (x0, plotArea.getY(), juce::jmax (2.0f, x1 - x0), plotArea.getHeight()));
    };

    drawBandHighlight (200.0f, 500.0f, processor.getMudReductionDb());
    drawBandHighlight (2000.0f, 4000.0f, processor.getHarshReductionDb());

    // Spectrum fill + trace.
    juce::Path fillPath, tracePath;
    for (int band = 0; band < numBands; ++band)
    {
        const float x = xForBand (band);
        const float y = yForDb (magnitudesDb[(size_t) band]);
        if (band == 0) { fillPath.startNewSubPath (x, plotArea.getBottom()); fillPath.lineTo (x, y); tracePath.startNewSubPath (x, y); }
        else           { fillPath.lineTo (x, y); tracePath.lineTo (x, y); }
    }
    fillPath.lineTo (xForBand (numBands - 1), plotArea.getBottom());
    fillPath.closeSubPath();

    g.setGradientFill (juce::ColourGradient (MasterClearLookAndFeel::accentCyan.withAlpha (0.30f), 0, plotArea.getY(),
                                              MasterClearLookAndFeel::accentCyan.withAlpha (0.02f), 0, plotArea.getBottom(), false));
    g.fillPath (fillPath);
    g.setColour (MasterClearLookAndFeel::accentCyan);
    g.strokePath (tracePath, juce::PathStrokeType (1.6f));

    if (processor.peakHoldEnabled.load (std::memory_order_relaxed))
    {
        juce::Path peakPath;
        for (int band = 0; band < numBands; ++band)
        {
            const float x = xForBand (band);
            const float y = yForDb (peakDb[(size_t) band]);
            if (band == 0) peakPath.startNewSubPath (x, y);
            else           peakPath.lineTo (x, y);
        }
        g.setColour (MasterClearLookAndFeel::textColour.withAlpha (0.45f));
        g.strokePath (peakPath, juce::PathStrokeType (1.0f));
    }

    juce::ignoreUnused (freqForBand);
}
