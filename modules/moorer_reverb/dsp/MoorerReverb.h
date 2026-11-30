#pragma once

#include "MoorerFilters.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace moorer
{
    class MoorerReverb
    {
    public:
        void prepare (double sampleRate, int numChannels)
        {
            currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
            activeChannels = juce::jlimit (1, 2, numChannels);
            const float scale = static_cast<float> (currentSampleRate / 44100.0);
            const int maxEarlyDelay = static_cast<int> (std::ceil (1018.0 * 1.5 * scale
                                                                  + 7.0 * scale)) + 4;
            const int maxCombDelay = static_cast<int> (std::ceil (4153.0 * 1.5 * scale
                                                                 + 23.0 * scale)) + 4;
            const int maxAllpassDelay = static_cast<int> (std::ceil (
                allpassDelayAt44100 * 1.5 * scale + 11.0 * scale)) + 4;

            earlyReflections.prepare (currentSampleRate, maxEarlyDelay);
            for (auto& comb : combs)
                comb.prepare (currentSampleRate, maxCombDelay);
            allpass.prepare (currentSampleRate, maxAllpassDelay);

            const float rampSeconds = 0.03f;
            for (auto& delay : earlyDelays)
                delay.reset (currentSampleRate, rampSeconds);
            for (auto& gain : earlyGains)
                gain.reset (currentSampleRate, rampSeconds);
            for (auto& delay : combDelays)
                delay.reset (currentSampleRate, rampSeconds);
            for (auto& channelGains : combFeedback)
                for (auto& gain : channelGains)
                    gain.reset (currentSampleRate, rampSeconds);
            allpassDelay.reset (currentSampleRate, rampSeconds);
            allpassGain.reset (currentSampleRate, rampSeconds);
            dampingPole.reset (currentSampleRate, rampSeconds);
            dryLevel.reset (currentSampleRate, rampSeconds);
            earlyLevel.reset (currentSampleRate, rampSeconds);
            lateLevel.reset (currentSampleRate, rampSeconds);

            setInitialValues();
            reset();
        }

        void reset()
        {
            earlyReflections.reset();
            for (auto& comb : combs)
                comb.reset();
            allpass.reset();
        }

        void processBlock (juce::AudioBuffer<float>& buffer,
                           int earlyPreset,
                           float earlyScale,
                           int combPreset,
                           float combScale,
                           float combDecaySeconds,
                           float dampingFrequency,
                           float diffusion,
                           float dry,
                           float early,
                           float late)
        {
            const int channels = juce::jmin (buffer.getNumChannels(), activeChannels);
            const int samples = buffer.getNumSamples();
            if (channels == 0 || samples == 0)
                return;

            earlyPreset = juce::jlimit (0, 2, earlyPreset);
            combPreset = juce::jlimit (0, 2, combPreset);
            earlyScale = juce::jlimit (0.5f, 1.5f, earlyScale);
            combScale = juce::jlimit (0.5f, 1.5f, combScale);
            combDecaySeconds = juce::jlimit (0.2f, 6.0f, combDecaySeconds);
            dampingFrequency = juce::jlimit (1000.0f, 16000.0f, dampingFrequency);
            diffusion = juce::jlimit (0.0f, 0.85f, diffusion);
            dry = juce::jlimit (0.0f, 1.0f, dry);
            early = juce::jlimit (0.0f, 1.0f, early);
            late = juce::jlimit (0.0f, 1.0f, late);

            updateTargets (earlyPreset, earlyScale, combPreset, combScale,
                           combDecaySeconds, dampingFrequency, diffusion, dry, early, late);

            const float sampleRate = static_cast<float> (currentSampleRate);
            const float sampleRateScale = sampleRate / 44100.0f;
            for (int sample = 0; sample < samples; ++sample)
            {
                std::array<float, 2> input {};
                std::array<float, 8> tapDelays {};
                std::array<float, 8> tapGains {};
                std::array<float, 6> delayTargets {};
                std::array<std::array<float, 2>, 6> feedbackTargets {};

                for (int channel = 0; channel < channels; ++channel)
                    input[static_cast<size_t> (channel)] = buffer.getSample (channel, sample);
                for (size_t tap = 0; tap < tapDelays.size(); ++tap)
                {
                    tapDelays[tap] = earlyDelays[tap].getNextValue();
                    tapGains[tap] = earlyGains[tap].getNextValue();
                }
                for (size_t index = 0; index < combs.size(); ++index)
                {
                    delayTargets[index] = combDelays[index].getNextValue();
                    feedbackTargets[index][0] = combFeedback[index][0].getNextValue();
                    feedbackTargets[index][1] = combFeedback[index][1].getNextValue();
                }

                const float apDelay = allpassDelay.getNextValue();
                const float apGain = allpassGain.getNextValue();
                const float currentDampingPole = dampingPole.getNextValue();
                const float currentDry = dryLevel.getNextValue();
                const float currentEarly = earlyLevel.getNextValue();
                const float currentLate = lateLevel.getNextValue();

                for (int channel = 0; channel < channels; ++channel)
                {
                    const float channelOffset = channel == 1 ? 7.0f * sampleRateScale : 0.0f;
                    const float earlyOut = earlyReflections.processSample (
                        channel, input[static_cast<size_t> (channel)],
                        addOffset (tapDelays, channelOffset), tapGains);

                    float combSum = 0.0f;
                    for (size_t index = 0; index < combs.size(); ++index)
                    {
                        const float combOffset = channel == 1
                            ? 23.0f * sampleRateScale : 0.0f;
                        combSum += combs[index].processSample (
                            channel, earlyOut, delayTargets[index] + combOffset,
                            feedbackTargets[index][static_cast<size_t> (channel)],
                            currentDampingPole);
                    }

                    const float lateOut = allpass.processSample (
                        channel, combSum * (1.0f / 6.0f),
                        apDelay + (channel == 1 ? 11.0f * sampleRateScale : 0.0f),
                        apGain);
                    buffer.setSample (channel, sample,
                                      input[static_cast<size_t> (channel)] * currentDry
                                      + earlyOut * currentEarly + lateOut * currentLate);
                }
            }
        }

    private:
        using Smoother = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

        static std::array<float, 8> addOffset (const std::array<float, 8>& delays, float offset)
        {
            auto result = delays;
            for (auto& delay : result)
                delay += offset;
            return result;
        }

        static void setTargetIfChanged (Smoother& smoother, float target)
        {
            if (std::abs (smoother.getTargetValue() - target) > 1.0e-5f)
                smoother.setTargetValue (target);
        }

        float getDampingPole (float cutoff) const
        {
            return std::exp (-2.0f * juce::MathConstants<float>::pi * cutoff
                             / static_cast<float> (currentSampleRate));
        }

        void setInitialValues()
        {
            const float sampleRateScale = static_cast<float> (currentSampleRate / 44100.0);
            for (size_t tap = 0; tap < earlyTapPresets[0].size(); ++tap)
            {
                earlyDelays[tap].setCurrentAndTargetValue (
                    static_cast<float> (earlyTapPresets[0][tap].delaySamples) * sampleRateScale);
                earlyGains[tap].setCurrentAndTargetValue (earlyTapPresets[0][tap].gain);
            }
            for (size_t index = 0; index < combs.size(); ++index)
            {
                const float delay = static_cast<float> (combDelayPresets[0][index])
                                  * sampleRateScale;
                combDelays[index].setCurrentAndTargetValue (delay);
                for (size_t channel = 0; channel < 2; ++channel)
                {
                    const float channelDelay = delay + (channel == 1
                        ? 23.0f * sampleRateScale : 0.0f);
                    const float feedback = std::pow (
                        10.0f, -3.0f * channelDelay / (static_cast<float> (currentSampleRate) * 1.8f));
                    combFeedback[index][channel].setCurrentAndTargetValue (feedback);
                }
            }
            allpassDelay.setCurrentAndTargetValue (allpassDelayAt44100 * sampleRateScale);
            allpassGain.setCurrentAndTargetValue (0.7f);
            dampingPole.setCurrentAndTargetValue (getDampingPole (5500.0f));
            dryLevel.setCurrentAndTargetValue (0.8f);
            earlyLevel.setCurrentAndTargetValue (0.45f);
            lateLevel.setCurrentAndTargetValue (0.4f);
        }

        void updateTargets (int selectedEarlyPreset,
                            float earlyScale,
                            int selectedCombPreset,
                            float combScale,
                            float combDecaySeconds,
                            float dampingFrequency,
                            float diffusion,
                            float dry,
                            float early,
                            float late)
        {
            const float sampleRateScale = static_cast<float> (currentSampleRate / 44100.0);
            const auto& taps = earlyTapPresets[static_cast<size_t> (selectedEarlyPreset)];
            for (size_t tap = 0; tap < taps.size(); ++tap)
            {
                setTargetIfChanged (earlyDelays[tap],
                                    static_cast<float> (taps[tap].delaySamples)
                                    * earlyScale * sampleRateScale);
                setTargetIfChanged (earlyGains[tap], taps[tap].gain);
            }

            for (size_t index = 0; index < combs.size(); ++index)
            {
                const float delay = static_cast<float> (
                    combDelayPresets[static_cast<size_t> (selectedCombPreset)][index])
                                  * combScale * sampleRateScale;
                setTargetIfChanged (combDelays[index], delay);
                for (size_t channel = 0; channel < 2; ++channel)
                {
                    const float channelDelay = delay + (channel == 1
                        ? 23.0f * sampleRateScale : 0.0f);
                    const float feedback = std::clamp (
                        std::pow (10.0f, -3.0f * channelDelay
                                             / (static_cast<float> (currentSampleRate)
                                                * combDecaySeconds)),
                        -0.98f, 0.98f);
                    setTargetIfChanged (combFeedback[index][channel], feedback);
                }
            }

            setTargetIfChanged (allpassDelay, allpassDelayAt44100 * sampleRateScale);
            setTargetIfChanged (allpassGain, diffusion);
            setTargetIfChanged (dampingPole, getDampingPole (dampingFrequency));
            setTargetIfChanged (dryLevel, dry);
            setTargetIfChanged (earlyLevel, early);
            setTargetIfChanged (lateLevel, late);
        }

        double currentSampleRate { 44100.0 };
        int activeChannels { 2 };
        EarlyReflectionFilter earlyReflections;
        std::array<LowPassFeedbackComb, 6> combs;
        MoorerAllpass allpass;
        std::array<Smoother, 8> earlyDelays;
        std::array<Smoother, 8> earlyGains;
        std::array<Smoother, 6> combDelays;
        std::array<std::array<Smoother, 2>, 6> combFeedback;
        Smoother allpassDelay;
        Smoother allpassGain;
        Smoother dampingPole;
        Smoother dryLevel;
        Smoother earlyLevel;
        Smoother lateLevel;
    };
}
