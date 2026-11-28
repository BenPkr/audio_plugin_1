#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

namespace moorer
{
    struct EarlyTap
    {
        int delaySamples;
        float gain;
    };

    inline constexpr std::array<std::array<EarlyTap, 8>, 3> earlyTapPresets {{
        {{{ 199, 0.841f }, { 354, 0.504f }, { 389, 0.491f }, { 414, 0.379f },
          { 699, 0.380f }, { 796, 0.346f }, { 918, 0.289f }, { 1018, 0.272f }}},
        {{{ 113, 0.850f }, { 211, 0.620f }, { 293, 0.510f }, { 379, 0.430f },
          { 467, 0.350f }, { 571, 0.290f }, { 683, 0.220f }, { 797, 0.180f }}},
        {{{ 53, 0.880f }, { 97, 0.710f }, { 149, 0.580f }, { 199, 0.460f },
          { 263, 0.360f }, { 331, 0.270f }, { 401, 0.200f }, { 479, 0.140f }}}
    }};

    inline constexpr std::array<std::array<int, 6>, 3> combDelayPresets {{
        {{ 2205, 2467, 2693, 2953, 3187, 3449 }},
        {{ 1321, 1481, 1637, 1789, 1951, 2113 }},
        {{ 2861, 3119, 3371, 3631, 3889, 4153 }}
    }};

    inline constexpr int allpassDelayAt44100 = 263;

    class EarlyReflectionFilter
    {
    public:
        using DelayLine = juce::dsp::DelayLine<
            float, juce::dsp::DelayLineInterpolationTypes::Linear>;

        void prepare (double sampleRate, int maximumDelaySamples)
        {
            const juce::dsp::ProcessSpec spec { sampleRate, 1, 1 };
            for (auto& line : delayLines)
            {
                line.setMaximumDelayInSamples (maximumDelaySamples);
                line.prepare (spec);
                line.reset();
            }
        }

        void reset()
        {
            for (auto& line : delayLines)
                line.reset();
        }

        float processSample (int channel,
                             float input,
                             const std::array<float, 8>& delays,
                             const std::array<float, 8>& gains)
        {
            auto& line = delayLines[static_cast<size_t> (channel)];
            float output = 0.0f;
            for (size_t tap = 0; tap < delays.size(); ++tap)
                output += gains[tap] * line.popSample (
                    0, delays[tap], tap + 1 == delays.size());

            line.pushSample (0, input);
            return 0.35f * output;
        }

    private:
        std::array<DelayLine, 2> delayLines;
    };

    class LowPassFeedbackComb
    {
    public:
        using DelayLine = juce::dsp::DelayLine<
            float, juce::dsp::DelayLineInterpolationTypes::Linear>;

        void prepare (double sampleRate, int maximumDelaySamples)
        {
            const juce::dsp::ProcessSpec spec { sampleRate, 1, 1 };
            for (auto& channel : delayLines)
                for (auto& line : channel)
                {
                    line.setMaximumDelayInSamples (maximumDelaySamples);
                    line.prepare (spec);
                    line.reset();
                }
            reset();
        }

        void reset()
        {
            for (auto& channel : delayLines)
                for (auto& line : channel)
                    line.reset();
            lowPassState.fill (0.0f);
        }

        float processSample (int channel,
                             float input,
                             float delaySamples,
                             float feedback,
                             float dampingPole)
        {
            auto& inputLine = delayLines[static_cast<size_t> (channel)][0];
            auto& outputLine = delayLines[static_cast<size_t> (channel)][1];
            const float delayedInput = inputLine.popSample (0, delaySamples);
            const float delayedOutput = outputLine.popSample (0, delaySamples);
            const size_t channelIndex = static_cast<size_t> (channel);
            lowPassState[channelIndex] = (1.0f - dampingPole) * delayedOutput
                                       + dampingPole * lowPassState[channelIndex];
            const float output = delayedInput + feedback * lowPassState[channelIndex];
            inputLine.pushSample (0, input);
            outputLine.pushSample (0, output);
            return output;
        }

    private:
        std::array<std::array<DelayLine, 2>, 2> delayLines;
        std::array<float, 2> lowPassState {};
    };

    class MoorerAllpass
    {
    public:
        using DelayLine = juce::dsp::DelayLine<
            float, juce::dsp::DelayLineInterpolationTypes::Linear>;

        void prepare (double sampleRate, int maximumDelaySamples)
        {
            const juce::dsp::ProcessSpec spec { sampleRate, 1, 1 };
            for (auto& line : delayLines)
            {
                line.setMaximumDelayInSamples (maximumDelaySamples);
                line.prepare (spec);
                line.reset();
            }
        }

        void reset()
        {
            for (auto& line : delayLines)
                line.reset();
        }

        float processSample (int channel, float input, float delaySamples, float gain)
        {
            auto& line = delayLines[static_cast<size_t> (channel)];
            const float delayed = line.popSample (0, delaySamples);
            const float internal = input + gain * delayed;
            line.pushSample (0, internal);
            return delayed - gain * internal;
        }

    private:
        std::array<DelayLine, 2> delayLines;
    };
}
