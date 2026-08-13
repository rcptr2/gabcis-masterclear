/*
    Gabci's MasterClear -- real CPU load measurement.
    Not a Catch2 test: a standalone console app that runs the actual
    MasterClearAudioProcessor::processBlock() hot path against synthetic
    audio for a fixed simulated duration, then reports wall-clock time vs
    simulated time. Run a RELEASE build only -- Debug numbers are meaningless
    (an established lesson from the sibling Gabci plugins).

    Forces a fake "always playing" AudioPlayHead so the worst-case path
    (visualization/analysis pipeline ACTIVE, not suspended) is what gets
    measured -- the real point of interest for the user's own CPU question.
*/

#include "../Source/PluginProcessor.h"
#include <chrono>
#include <cstdio>
#include <cmath>

namespace
{
    struct AlwaysPlayingPlayHead : public juce::AudioPlayHead
    {
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setIsPlaying (true);
            return info;
        }
    };
}

int main (int argc, char* argv[])
{
    const double simulatedSeconds = (argc > 1) ? std::atof (argv[1]) : 20.0;
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    MasterClearAudioProcessor processor;
    AlwaysPlayingPlayHead playHead;
    processor.setPlayHead (&playHead);

    processor.setBusesLayout ({ { juce::AudioChannelSet::stereo() }, { juce::AudioChannelSet::stereo() } });
    processor.prepareToPlay (sampleRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;

    const int totalBlocks = (int) (simulatedSeconds * sampleRate / blockSize);
    double phase = 0.0, kickPhase = 0.0;
    juce::Random random;

    const auto start = std::chrono::steady_clock::now();

    for (int block = 0; block < totalBlocks; ++block)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            // Broadband-ish synthetic program material: a fundamental tone,
            // periodic low-frequency "kick" bursts, some high-frequency
            // content, and noise -- exercises every band the De-Mudder and
            // Sub Focus stages look at, not just a single clean sine.
            const float tone = 0.25f * std::sin ((float) phase);
            const float highs = 0.05f * std::sin ((float) phase * 7.3f);
            const float noise = 0.02f * (random.nextFloat() * 2.0f - 1.0f);
            const float kick = (std::fmod (kickPhase, 1.0) < 0.05) ? 0.6f * std::sin ((float) phase * 0.1f) : 0.0f;
            const float sample = tone + highs + noise + kick;

            buffer.setSample (0, i, sample);
            buffer.setSample (1, i, sample * 0.9f);

            phase += 2.0 * juce::MathConstants<double>::pi * 220.0 / sampleRate;
            kickPhase += 2.0 / sampleRate;
        }

        processor.processBlock (buffer, midi);
    }

    const auto end = std::chrono::steady_clock::now();
    const double wallSeconds = std::chrono::duration<double> (end - start).count();
    const double cpuPercent = 100.0 * wallSeconds / simulatedSeconds;

    std::printf ("MasterClear LoadTest: simulated %.2fs of audio in %.4fs wall-clock -> %.3f%% single-instance CPU (%.1fx real-time)\n",
                 simulatedSeconds, wallSeconds, cpuPercent, simulatedSeconds / wallSeconds);

    return 0;
}
