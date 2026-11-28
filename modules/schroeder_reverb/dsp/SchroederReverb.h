#pragma once

#include "SchroederFilters.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace schroeder
{
    class SchroederReverb
    {
    public:
        void prepare (double sampleRate, int maximumBlockSize, int numChannels)
        {
            currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
            activeChannels = juce::jlimit (1, 2, numChannels);
            const auto maximumDelay = static_cast<int> (std::ceil (
                (4410.0 + 11.0) * 1.5 * currentSampleRate / 44100.0)) + 4;

            for (auto& comb : combs)
                comb.prepare (currentSampleRate, maximumDelay);
            for (auto& allpass : allpasses)
                allpass.prepare (currentSampleRate, maximumDelay);

            const float smoothingSeconds = 0.03f;
            for (auto& delay : combDelaySamples)
                delay.reset (currentSampleRate, smoothingSeconds);
            for (auto& delay : allpassDelaySamples)
                delay.reset (currentSampleRate, smoothingSeconds);
            for (auto& combChannelFeedback : combFeedback)
                for (auto& feedback : combChannelFeedback)
                    feedback.reset (currentSampleRate, smoothingSeconds);
            for (auto& gain : allpassGains)
                gain.reset (currentSampleRate, smoothingSeconds);
            wetMix.reset (currentSampleRate, smoothingSeconds);

            setInitialSmoothingValues();
            juce::ignoreUnused (maximumBlockSize);
            reset();
        }

        void reset()
        {
            for (auto& comb : combs)
                comb.reset();
            for (auto& allpass : allpasses)
                allpass.reset();
        }

        void processBlock (juce::AudioBuffer<float>& buffer,
                           int combPreset,
                           float combScale,
                           float combDecaySeconds,
                           int allpassPreset,
                           float allpassScale,
                           float allpassGain,
                           float dryWet)
        {
            const int channels = juce::jmin (buffer.getNumChannels(), activeChannels);
            const int numSamples = buffer.getNumSamples();
            if (channels == 0 || numSamples == 0)
                return;

            combPreset = juce::jlimit (0, 2, combPreset);
            allpassPreset = juce::jlimit (0, 2, allpassPreset);
            combScale = juce::jlimit (0.5f, 1.5f, combScale);
            allpassScale = juce::jlimit (0.5f, 1.5f, allpassScale);
            combDecaySeconds = juce::jlimit (0.2f, 5.0f, combDecaySeconds);
            allpassGain = juce::jlimit (0.0f, 0.85f, allpassGain);
            dryWet = juce::jlimit (0.0f, 1.0f, dryWet);

            updateTargets (combPreset, combScale, combDecaySeconds,
                           allpassPreset, allpassScale, allpassGain, dryWet);

            for (int sample = 0; sample < numSamples; ++sample)
            {
                const float dryLeft = buffer.getSample (0, sample);
                const float dryRight = channels > 1 ? buffer.getSample (1, sample) : dryLeft;
                const float wet = wetMix.getNextValue();
                float channelInputs[2] { dryLeft, dryRight };
                std::array<float, 4> combDelays {};
                std::array<std::array<float, 2>, 4> combGains {};
                std::array<float, 4> allpassDelays {};
                std::array<float, 4> allpassSectionGains {};

                for (size_t index = 0; index < combs.size(); ++index)
                {
                    combDelays[index] = combDelaySamples[index].getNextValue();
                    combGains[index][0] = combFeedback[index][0].getNextValue();
                    combGains[index][1] = combFeedback[index][1].getNextValue();
                    allpassDelays[index] = allpassDelaySamples[index].getNextValue();
                    allpassSectionGains[index] = allpassGains[index].getNextValue();
                }

                for (int channel = 0; channel < channels; ++channel)
                {
                    float combSum = 0.0f;
                    for (size_t index = 0; index < combs.size(); ++index)
                    {
                        const float channelOffset = channel == 1
                            ? 23.0f * static_cast<float> (currentSampleRate / 44100.0)
                            : 0.0f;
                        combSum += combs[index].processSample (
                            channel, channelInputs[channel], combDelays[index] + channelOffset,
                            combGains[index][static_cast<size_t> (channel)]);
                    }

                    float reverberated = combSum * 0.25f;
                    for (size_t index = 0; index < allpasses.size(); ++index)
                    {
                        const float channelOffset = channel == 1
                            ? 11.0f * static_cast<float> (currentSampleRate / 44100.0)
                            : 0.0f;
                        reverberated = allpasses[index].processSample (
                            channel, reverberated, allpassDelays[index] + channelOffset,
                            allpassSectionGains[index],
                            allpassActive[index]);
                    }

                    buffer.setSample (channel, sample,
                                      channelInputs[channel] * (1.0f - wet)
                                      + reverberated * wet);
                }
            }
        }

    private:
        using Smoother = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

        void setInitialSmoothingValues()
        {
            const float sampleRate = static_cast<float> (currentSampleRate);
            const float sampleRateScale = sampleRate / 44100.0f;
            for (size_t index = 0; index < combDelaySamples.size(); ++index)
            {
                const float delay = static_cast<float> (combDelayPresets[0][index])
                                  * sampleRateScale;
                combDelaySamples[index].setCurrentAndTargetValue (delay);
                for (size_t channel = 0; channel < 2; ++channel)
                {
                    const float offset = channel == 1 ? 23.0f * sampleRateScale : 0.0f;
                    const float feedback = std::pow (
                        10.0f, -3.0f * (delay + offset) / (sampleRate * 1.5f));
                    combFeedback[index][channel].setCurrentAndTargetValue (feedback);
                }
                allpassDelaySamples[index].setCurrentAndTargetValue (
                    static_cast<float> (allpassDelayPresets[0][index])
                    * sampleRateScale);
                allpassGains[index].setCurrentAndTargetValue (0.7f);
            }
            wetMix.setCurrentAndTargetValue (0.35f);
        }

        void updateTargets (int combPreset,
                            float combScale,
                            float combDecaySeconds,
                            int allpassPreset,
                            float allpassScale,
                            float allpassGain,
                            float dryWet)
        {
            const float sampleRateScale = static_cast<float> (currentSampleRate / 44100.0);
            for (size_t index = 0; index < combs.size(); ++index)
            {
                const float delay = static_cast<float> (combDelayPresets[
                    static_cast<size_t> (combPreset)][index]) * combScale * sampleRateScale;
                setTargetIfChanged (combDelaySamples[index], delay);

                for (size_t channel = 0; channel < 2; ++channel)
                {
                    const float offset = channel == 1 ? 23.0f * sampleRateScale : 0.0f;
                    const float channelDelay = delay + offset;
                    const float feedback = std::clamp (
                        std::pow (10.0f, -3.0f * channelDelay
                                             / (static_cast<float> (currentSampleRate)
                                                * combDecaySeconds)),
                        -0.98f, 0.98f);
                    setTargetIfChanged (combFeedback[index][channel], feedback);
                }

                const int presetDelay = allpassDelayPresets[
                    static_cast<size_t> (allpassPreset)][index];
                const float allpassDelay = static_cast<float> (presetDelay)
                                         * allpassScale * sampleRateScale;
                setTargetIfChanged (allpassDelaySamples[index], allpassDelay);
                setTargetIfChanged (allpassGains[index], allpassGain);
                allpassActive[index] = presetDelay != 0;
            }
            setTargetIfChanged (wetMix, dryWet);
        }

        static void setTargetIfChanged (Smoother& smoother, float target)
        {
            if (std::abs (smoother.getTargetValue() - target) > 1.0e-5f)
                smoother.setTargetValue (target);
        }

        double currentSampleRate { 44100.0 };
        int activeChannels { 2 };
        std::array<FeedbackCombFilter, 4> combs;
        std::array<AllpassSection, 4> allpasses;
        std::array<Smoother, 4> combDelaySamples;
        std::array<std::array<Smoother, 2>, 4> combFeedback;
        std::array<Smoother, 4> allpassDelaySamples;
        std::array<Smoother, 4> allpassGains;
        std::array<bool, 4> allpassActive { true, true, true, true };
        Smoother wetMix;
    };
}
