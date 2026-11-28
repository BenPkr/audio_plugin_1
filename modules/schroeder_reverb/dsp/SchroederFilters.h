#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

namespace schroeder
{
    inline constexpr std::array<std::array<int, 4>, 3> combDelayPresets {{
        {{ 1321, 1559, 1789, 1987 }},
        {{ 661, 797, 941, 1093 }},
        {{ 1993, 2281, 2579, 2861 }}
    }};

    inline constexpr std::array<std::array<int, 4>, 3> allpassDelayPresets {{
        {{ 4410, 1471, 491, 163 }},
        {{ 223, 347, 0, 0 }},
        {{ 557, 419, 277, 151 }}
    }};

    class FeedbackCombFilter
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
        }

        void reset()
        {
            for (auto& channel : delayLines)
                for (auto& line : channel)
                    line.reset();
        }

        float processSample (int channel, float input, float delaySamples, float feedback)
        {
            auto& inputLine = delayLines[static_cast<size_t> (channel)][0];
            auto& outputLine = delayLines[static_cast<size_t> (channel)][1];
            const float delayedInput = inputLine.popSample (0, delaySamples);
            const float delayedOutput = outputLine.popSample (0, delaySamples);
            const float output = delayedInput + feedback * delayedOutput;
            inputLine.pushSample (0, input);
            outputLine.pushSample (0, output);
            return output;
        }

    private:
        std::array<std::array<DelayLine, 2>, 2> delayLines;
    };

    class AllpassSection
    {
    public:
        using DelayLine = juce::dsp::DelayLine<
            float, juce::dsp::DelayLineInterpolationTypes::Linear>;

        void prepare (double sampleRate, int maximumDelaySamples)
        {
            const juce::dsp::ProcessSpec spec { sampleRate, 1, 1 };
            for (auto& channel : delayLines)
            {
                channel.setMaximumDelayInSamples (maximumDelaySamples);
                channel.prepare (spec);
                channel.reset();
            }
        }

        void reset()
        {
            for (auto& channel : delayLines)
                channel.reset();
        }

        float processSample (int channel,
                             float input,
                             float delaySamples,
                             float gain,
                             bool active)
        {
            auto& line = delayLines[static_cast<size_t> (channel)];
            const float delayed = line.popSample (0, delaySamples);
            const float v = input + gain * delayed;
            line.pushSample (0, v);
            return active ? delayed - gain * v : input;
        }

    private:
        std::array<DelayLine, 2> delayLines;
    };
}
