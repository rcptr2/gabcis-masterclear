#include "DeMudProcessor.h"

namespace
{
    // How far ABOVE the broadband level a band is allowed to sit before it's
    // considered "excess" (mud tends to naturally sit a little hot in a pink
    // -ish mix, harshness a little low -- these are the pink-noise-relative
    // reference offsets described in the blueprint, expressed as thresholds
    // rather than an absolute target curve).
    constexpr float kMudReferenceOffsetDb   = 2.0f;
    constexpr float kHarshReferenceOffsetDb = -3.0f;
    constexpr float kSensitivity = 0.6f; // dB of cut per dB of measured excess
    constexpr float kEnvelopeAttackCoeff  = 0.35f;  // ~ a few ms at block rate
    constexpr float kEnvelopeReleaseCoeff = 0.02f;  // slower fall, avoids pumping
    constexpr double kGainSmoothingSeconds = 0.08;

    float updateEnvelope (float current, float target, bool rising) noexcept
    {
        const float coeff = rising ? kEnvelopeAttackCoeff : kEnvelopeReleaseCoeff;
        return current + coeff * (target - current);
    }
}

void DeMudProcessor::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;

    juce::dsp::ProcessSpec monoSpec { spec.sampleRate, spec.maximumBlockSize, 1 };
    mudDetectFilter.prepare (monoSpec);
    harshDetectFilter.prepare (monoSpec);
    mudDetectFilter.coefficients   = juce::dsp::IIR::Coefficients<float>::makeBandPass (sampleRate, kMudFreqHz, 1.2f);
    harshDetectFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (sampleRate, kHarshFreqHz, 1.2f);

    for (auto& f : mudCutFilter)
    {
        f.prepare (monoSpec);
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, kMudFreqHz, 1.0f, 1.0f);
    }
    for (auto& f : harshCutFilter)
    {
        f.prepare (monoSpec);
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, kHarshFreqHz, 1.0f, 1.0f);
    }

    mudGainSmoothed.reset (sampleRate, kGainSmoothingSeconds);
    harshGainSmoothed.reset (sampleRate, kGainSmoothingSeconds);
    mudGainSmoothed.setCurrentAndTargetValue (0.0f);
    harshGainSmoothed.setCurrentAndTargetValue (0.0f);

    reset();
}

void DeMudProcessor::reset()
{
    mudDetectFilter.reset();
    harshDetectFilter.reset();
    for (auto& f : mudCutFilter)   f.reset();
    for (auto& f : harshCutFilter) f.reset();
    broadbandEnvelope = mudEnvelope = harshEnvelope = 0.0f;
}

void DeMudProcessor::process (juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto numChannels = block.getNumChannels();
    const auto numSamples  = block.getNumSamples();
    if (numSamples == 0)
        return;

    // --- Detection pass: mono-summed broadband + two band-limited envelopes ---
    float blockBroadbandSumSq = 0.0f, blockMudSumSq = 0.0f, blockHarshSumSq = 0.0f;

    for (size_t i = 0; i < numSamples; ++i)
    {
        float monoSample = 0.0f;
        for (size_t ch = 0; ch < numChannels; ++ch)
            monoSample += block.getChannelPointer (ch)[i];
        monoSample /= (float) juce::jmax ((size_t) 1, numChannels);

        blockBroadbandSumSq += monoSample * monoSample;

        const float mudSample   = mudDetectFilter.processSample (monoSample);
        const float harshSample = harshDetectFilter.processSample (monoSample);
        blockMudSumSq   += mudSample   * mudSample;
        blockHarshSumSq += harshSample * harshSample;
    }

    const float invN = 1.0f / (float) numSamples;
    const float broadbandRms = std::sqrt (blockBroadbandSumSq * invN) + 1.0e-9f;
    const float mudRms       = std::sqrt (blockMudSumSq * invN);
    const float harshRms     = std::sqrt (blockHarshSumSq * invN);

    broadbandEnvelope = updateEnvelope (broadbandEnvelope, broadbandRms, broadbandRms > broadbandEnvelope);
    mudEnvelope       = updateEnvelope (mudEnvelope,       mudRms,       mudRms       > mudEnvelope);
    harshEnvelope     = updateEnvelope (harshEnvelope,     harshRms,     harshRms     > harshEnvelope);

    const float refFloor = 1.0e-6f;
    const float mudRelativeDb   = 20.0f * std::log10 ((mudEnvelope   + refFloor) / (broadbandEnvelope + refFloor));
    const float harshRelativeDb = 20.0f * std::log10 ((harshEnvelope + refFloor) / (broadbandEnvelope + refFloor));

    // Below this broadband level there's effectively no real signal (silence
    // or noise floor) -- without this gate, a near-zero mono sum makes both
    // band ratios collapse to ~0dB relative, which sits ABOVE the harsh
    // band's (deliberately negative) reference offset and would report a
    // spurious constant "excess" on pure silence.
    constexpr float kSilenceGateLinear = 1.0e-4f; // approx -80dBFS
    const bool hasSignal = broadbandEnvelope > kSilenceGateLinear;

    const float mudExcessDb   = hasSignal ? juce::jmax (0.0f, mudRelativeDb   - kMudReferenceOffsetDb)   : 0.0f;
    const float harshExcessDb = hasSignal ? juce::jmax (0.0f, harshRelativeDb - kHarshReferenceOffsetDb) : 0.0f;

    const float amountScale = juce::jlimit (0.0f, 1.0f, amountPercent / 100.0f);
    const float mudCutDb   = -juce::jlimit (0.0f, kMaxCutDb, mudExcessDb   * kSensitivity) * amountScale;
    const float harshCutDb = -juce::jlimit (0.0f, kMaxCutDb, harshExcessDb * kSensitivity) * amountScale;

    mudGainSmoothed.setTargetValue (mudCutDb);
    harshGainSmoothed.setTargetValue (harshCutDb);

    mudReductionDb.store (mudCutDb, std::memory_order_relaxed);
    harshReductionDb.store (harshCutDb, std::memory_order_relaxed);

    const float appliedMudDb   = mudGainSmoothed.getNextValue();
    const float appliedHarshDb = harshGainSmoothed.getNextValue();

    // Mutate the EXISTING Coefficients object in place (operator= from a
    // plain std::array, via ArrayCoefficients::makePeakFilter) rather than
    // reassigning `f.coefficients` to a brand-new one every block -- the
    // latter (juce::dsp::IIR::Coefficients<float>::makePeakFilter) heap
    // -allocates a fresh ref-counted object on every call, which would
    // otherwise happen on the audio thread on every single block.
    const auto mudCoeffs = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
        sampleRate, kMudFreqHz, 1.0f, juce::Decibels::decibelsToGain (appliedMudDb));
    const auto harshCoeffs = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
        sampleRate, kHarshFreqHz, 1.0f, juce::Decibels::decibelsToGain (appliedHarshDb));

    for (auto& f : mudCutFilter)   *f.coefficients = mudCoeffs;
    for (auto& f : harshCutFilter) *f.coefficients = harshCoeffs;

    // --- Correction pass: apply both bell filters per channel, in place ---
    for (size_t ch = 0; ch < numChannels && ch < mudCutFilter.size(); ++ch)
    {
        auto* samples = block.getChannelPointer (ch);
        for (size_t i = 0; i < numSamples; ++i)
            samples[i] = harshCutFilter[ch].processSample (mudCutFilter[ch].processSample (samples[i]));
    }
}
