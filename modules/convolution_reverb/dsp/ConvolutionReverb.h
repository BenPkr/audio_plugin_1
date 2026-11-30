#pragma once

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <random>
#include <utility>

namespace conv_reverb
{
    inline constexpr std::array<const char*, 4> roomNames {
        "Tight Vocal Booth (0.35 s)",
        "Wood Scoring Stage (1.10 s)",
        "Symphony Concert Hall (2.10 s)",
        "Stone Cathedral (4.20 s)"
    };

    class ConvolutionReverb final : private juce::Thread
    {
    public:
        static constexpr size_t previewSize = 128;

        ConvolutionReverb()
            : juce::Thread ("Convolution IR Builder"),
              convolutionQueue (32),
              convolution (juce::dsp::Convolution::Latency { 512 }, convolutionQueue)
        {
            for (auto& sample : irPreview)
                sample.store (0.0f, std::memory_order_relaxed);
        }

        ~ConvolutionReverb() override
        {
            stopThread (-1);
        }

        void prepare (double sampleRate, int maximumBlockSize, int numChannels,
                      int roomPreset, float irLength, bool reverse)
        {
            stopThread (-1);
            currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
            activeChannels = juce::jlimit (1, 2, numChannels);
            maxBlockSize = juce::jmax (1, maximumBlockSize);
            const juce::dsp::ProcessSpec spec {
                currentSampleRate, static_cast<juce::uint32> (activeChannels),
                static_cast<juce::uint32> (maxBlockSize)
            };
            predelayLines.prepare (spec);
            dryAlignmentLines.prepare (spec);
            predelayLines.setMaximumDelayInSamples (
                static_cast<int> (std::ceil (0.150 * currentSampleRate)) + 4);
            dryAlignmentLines.setMaximumDelayInSamples (juce::jmax (
                4, static_cast<int> (std::ceil (0.1 * currentSampleRate))));

            for (auto& filter : dampingFilters)
            {
                filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
                filter.setResonance (0.70710678f);
                filter.prepare (spec);
                filter.reset();
            }

            predelay.reset (currentSampleRate, 0.03);
            wetMix.reset (currentSampleRate, 0.03);
            dampingCutoff.reset (currentSampleRate, 0.03);
            predelay.setCurrentAndTargetValue (0.015f);
            wetMix.setCurrentAndTargetValue (0.35f);
            dampingCutoff.setCurrentAndTargetValue (14000.0f);
            dryScratch.setSize (activeChannels, maxBlockSize, false, false, true);

            auto initialIr = makeShapedImpulseResponse (roomPreset, irLength, reverse);
            publishPreview (initialIr);
            convolution.loadImpulseResponse (std::move (initialIr), currentSampleRate,
                juce::dsp::Convolution::Stereo::yes,
                juce::dsp::Convolution::Trim::no,
                juce::dsp::Convolution::Normalise::no);
            convolution.prepare (spec);
            convolutionLatency = convolution.getLatency();
            dryAlignmentLines.reset();
            convolution.reset();

            requestedRoom.store (juce::jlimit (0, 3, roomPreset), std::memory_order_relaxed);
            requestedLength.store (juce::jlimit (0.1f, 1.0f, irLength),
                                   std::memory_order_relaxed);
            requestedReverse.store (reverse, std::memory_order_relaxed);
            requestGeneration.fetch_add (1, std::memory_order_release);
            lastAudioRoom = juce::jlimit (0, 3, roomPreset);
            lastAudioLength = juce::jlimit (0.1f, 1.0f, irLength);
            lastAudioReverse = reverse;
            readyImpulseResponses.reset();
            startThread();
        }

        int getLatencySamples() const noexcept
        {
            return convolutionLatency;
        }

        void reset()
        {
            stopThread (-1);
            predelayLines.reset();
            dryAlignmentLines.reset();
            for (auto& filter : dampingFilters)
                filter.reset();
            convolution.reset();
        }

        void processBlock (juce::AudioBuffer<float>& buffer,
                           int roomPreset,
                           float predelayMs,
                           float irLength,
                           bool reverse,
                           float cutoffHz,
                           float mix)
        {
            const int channels = juce::jmin (buffer.getNumChannels(), activeChannels);
            const int totalSamples = buffer.getNumSamples();
            if (channels == 0 || totalSamples == 0)
                return;

            roomPreset = juce::jlimit (0, 3, roomPreset);
            irLength = juce::jlimit (0.1f, 1.0f, irLength);
            predelayMs = juce::jlimit (0.0f, 150.0f, predelayMs);
            cutoffHz = juce::jlimit (
                10.0f, juce::jmin (20000.0f, static_cast<float> (currentSampleRate) * 0.49f),
                cutoffHz);
            mix = juce::jlimit (0.0f, 1.0f, mix);

            loadReadyImpulseResponse();

            if (roomPreset != lastAudioRoom || std::abs (irLength - lastAudioLength) >= 0.009f
                || reverse != lastAudioReverse)
            {
                requestedRoom.store (roomPreset, std::memory_order_relaxed);
                requestedLength.store (irLength, std::memory_order_relaxed);
                requestedReverse.store (reverse, std::memory_order_relaxed);
                requestGeneration.fetch_add (1, std::memory_order_release);
                lastAudioRoom = roomPreset;
                lastAudioLength = irLength;
                lastAudioReverse = reverse;
            }

            predelay.setTargetValue (predelayMs * 0.001f);
            wetMix.setTargetValue (mix);
            dampingCutoff.setTargetValue (cutoffHz);

            int offset = 0;
            while (offset < totalSamples)
            {
                const int blockSamples = juce::jmin (maxBlockSize, totalSamples - offset);
                for (int channel = 0; channel < channels; ++channel)
                    dryScratch.copyFrom (channel, 0, buffer, channel, offset, blockSamples);

                for (int sample = 0; sample < blockSamples; ++sample)
                {
                    const float predelaySamples = predelay.getNextValue()
                                                * static_cast<float> (currentSampleRate);
                    for (int channel = 0; channel < channels; ++channel)
                    {
                        const float input = buffer.getSample (channel, offset + sample);
                        const float delayed = predelayLines.popSample (
                            channel, predelaySamples);
                        predelayLines.pushSample (channel, input);
                        buffer.setSample (channel, offset + sample, delayed);
                    }
                }

                juce::dsp::AudioBlock<float> audioBlock (buffer);
                auto block = audioBlock.getSubBlock (static_cast<size_t> (offset),
                                                     static_cast<size_t> (blockSamples));
                convolution.process (juce::dsp::ProcessContextReplacing<float> (block));

                for (int sample = 0; sample < blockSamples; ++sample)
                {
                    const float currentMix = wetMix.getNextValue();
                    const float cutoff = dampingCutoff.getNextValue();
                    for (int channel = 0; channel < channels; ++channel)
                    {
                        auto& filter = dampingFilters[static_cast<size_t> (channel)];
                        filter.setCutoffFrequency (cutoff);
                        const float wet = filter.processSample (
                            channel, buffer.getSample (channel, offset + sample));
                        const float dry = dryScratch.getSample (channel, sample);
                        const float latencyAlignedDry = dryAlignmentLines.popSample (
                            channel, static_cast<float> (convolutionLatency));
                        dryAlignmentLines.pushSample (channel, dry);
                        buffer.setSample (channel, offset + sample,
                                          latencyAlignedDry * (1.0f - currentMix)
                                          + wet * currentMix);
                    }
                }
                offset += blockSamples;
            }
        }

        float getPreviewSample (size_t index) const noexcept
        {
            return index < previewSize ? irPreview[index].load (std::memory_order_relaxed) : 0.0f;
        }

        size_t getPreviewLength() const noexcept
        {
            return previewLength.load (std::memory_order_relaxed);
        }

    private:
        struct RoomDefinition
        {
            struct Vector
            {
                float x;
                float y;
                float z;

                Vector operator- (const Vector& other) const
                {
                    return { x - other.x, y - other.y, z - other.z };
                }

                float length() const
                {
                    return std::sqrt (x * x + y * y + z * z);
                }
            };

            Vector dimensions;
            float absorption;
            float decaySeconds;
            float tailCutoffHz;
            unsigned int seed;
        };

        static RoomDefinition getRoomDefinition (int room)
        {
            switch (room)
            {
                case 0: return { { 3.2f, 2.8f, 2.5f }, 0.45f, 0.35f, 9000.0f, 9127u };
                case 1: return { { 11.0f, 8.0f, 5.0f }, 0.25f, 1.10f, 7000.0f, 19391u };
                case 2: return { { 28.0f, 18.0f, 14.0f }, 0.14f, 2.10f, 5600.0f, 28711u };
                default: return { { 45.0f, 24.0f, 22.0f }, 0.08f, 4.20f, 3900.0f, 39989u };
            }
        }

        using Vector = RoomDefinition::Vector;

        static float imageCoordinate (int index, float source, float roomLength)
        {
            return 2.0f * static_cast<float> (index) * roomLength
                 + ((index % 2 == 0) ? source : -source);
        }

        juce::AudioBuffer<float> makeBaseImpulseResponse (int room) const
        {
            const auto definition = getRoomDefinition (room);
            const int length = juce::jmax (64, static_cast<int> (
                std::ceil (definition.decaySeconds * currentSampleRate)));
            juce::AudioBuffer<float> impulse (2, length);
            impulse.clear();

            constexpr float speedOfSound = 343.0f;
            const Vector source {
                definition.dimensions.x * 0.32f,
                definition.dimensions.y * 0.41f,
                1.35f
            };
            const std::array<Vector, 2> listeners {{
                { definition.dimensions.x * 0.55f - 0.12f,
                  definition.dimensions.y * 0.57f, 1.55f },
                { definition.dimensions.x * 0.55f + 0.12f,
                  definition.dimensions.y * 0.57f, 1.55f }
            }};

            for (int imageX = -2; imageX <= 2; ++imageX)
                for (int imageY = -2; imageY <= 2; ++imageY)
                    for (int imageZ = -2; imageZ <= 2; ++imageZ)
                    {
                        const int reflectionOrder = std::abs (imageX)
                                                  + std::abs (imageY)
                                                  + std::abs (imageZ);
                        const Vector image {
                            imageCoordinate (imageX, source.x, definition.dimensions.x),
                            imageCoordinate (imageY, source.y, definition.dimensions.y),
                            imageCoordinate (imageZ, source.z, definition.dimensions.z)
                        };

                        for (int channel = 0; channel < 2; ++channel)
                        {
                            const auto delta = image - listeners[static_cast<size_t> (channel)];
                            const float distance = juce::jmax (0.25f, delta.length());
                            const int sample = juce::jlimit (
                                0, length - 1,
                                juce::roundToInt (distance * static_cast<float> (currentSampleRate)
                                                  / speedOfSound));
                            const float reflection = std::pow (
                                1.0f - definition.absorption, static_cast<float> (reflectionOrder));
                            const float amplitude = reflection / distance;
                            impulse.addSample (channel, sample, amplitude);
                        }
                    }

            std::mt19937 random (definition.seed);
            std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
            const int tailStart = juce::jlimit (
                0, length - 1, juce::roundToInt (0.045f * static_cast<float> (currentSampleRate)));
            for (int channel = 0; channel < 2; ++channel)
            {
                float filteredNoise = 0.0f;
                for (int sample = tailStart; sample < length; ++sample)
                {
                    const float time = static_cast<float> (sample - tailStart)
                                     / static_cast<float> (currentSampleRate);
                    const float decay = std::pow (10.0f, -3.0f * time / definition.decaySeconds);
                    const float cutoff = definition.tailCutoffHz
                                       * (0.25f + 0.75f * std::exp (
                                           -time / (0.5f * definition.decaySeconds)));
                    const float pole = std::exp (-2.0f * juce::MathConstants<float>::pi
                                                 * cutoff
                                                 / static_cast<float> (currentSampleRate));
                    filteredNoise = (1.0f - pole) * noise (random) + pole * filteredNoise;
                    impulse.addSample (channel, sample, 0.025f * decay * filteredNoise);
                }
            }

            float peak = 0.0f;
            for (int channel = 0; channel < 2; ++channel)
                for (int sample = 0; sample < length; ++sample)
                    peak = juce::jmax (peak, std::abs (impulse.getSample (channel, sample)));
            if (peak > 0.0f)
                impulse.applyGain (0.5f / peak);
            return impulse;
        }

        juce::AudioBuffer<float> makeShapedImpulseResponse (int room,
                                                            float lengthPercent,
                                                            bool reverse) const
        {
            auto source = makeBaseImpulseResponse (juce::jlimit (0, 3, room));
            const int totalLength = source.getNumSamples();
            const int targetLength = juce::jlimit (
                64, totalLength, static_cast<int> (static_cast<float> (totalLength)
                                                  * juce::jlimit (0.1f, 1.0f, lengthPercent)));
            juce::AudioBuffer<float> shaped (2, targetLength);
            for (int channel = 0; channel < 2; ++channel)
                shaped.copyFrom (channel, 0, source, channel, 0, targetLength);

            const int fadeSamples = juce::jmax (1, juce::roundToInt (
                0.015f * static_cast<float> (currentSampleRate)));
            const int fadeStart = juce::jmax (0, targetLength - fadeSamples);
            for (int channel = 0; channel < 2; ++channel)
            {
                auto* samples = shaped.getWritePointer (channel);
                for (int sample = fadeStart; sample < targetLength; ++sample)
                {
                    const float position = static_cast<float> (sample - fadeStart)
                                         / static_cast<float> (juce::jmax (1, targetLength - fadeStart));
                    const float gain = 0.5f * (1.0f + std::cos (
                        juce::MathConstants<float>::pi * position));
                    samples[sample] *= gain;
                }
            }

            if (reverse)
            {
                const int fadeInSamples = juce::jmax (1, juce::roundToInt (
                    0.005f * static_cast<float> (currentSampleRate)));
                for (int channel = 0; channel < 2; ++channel)
                {
                    auto* samples = shaped.getWritePointer (channel);
                    std::reverse (samples, samples + targetLength);
                    for (int sample = 0; sample < juce::jmin (fadeInSamples, targetLength); ++sample)
                    {
                        const float gain = static_cast<float> (sample)
                                         / static_cast<float> (fadeInSamples);
                        samples[sample] *= gain;
                        samples[targetLength - 1 - sample] *= gain;
                    }
                }
            }
            return shaped;
        }

        void publishPreview (const juce::AudioBuffer<float>& impulse)
        {
            const int samples = impulse.getNumSamples();
            previewLength.store (static_cast<size_t> (samples), std::memory_order_relaxed);
            for (size_t bin = 0; bin < previewSize; ++bin)
            {
                const int start = static_cast<int> (bin) * samples
                                / static_cast<int> (previewSize);
                const int end = juce::jmax (start + 1, (static_cast<int> (bin) + 1) * samples
                                                       / static_cast<int> (previewSize));
                float peak = 0.0f;
                for (int sample = start; sample < juce::jmin (end, samples); ++sample)
                    peak = juce::jmax (peak, juce::jmax (
                        std::abs (impulse.getSample (0, sample)),
                        std::abs (impulse.getSample (1, sample))));
                irPreview[bin].store (peak, std::memory_order_relaxed);
            }
        }

        void loadReadyImpulseResponse()
        {
            int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
            readyImpulseResponses.prepareToRead (1, start1, size1, start2, size2);

            if (size1 + size2 == 0)
                return;

            const int index = size1 > 0 ? start1 : start2;
            auto impulse = std::move (readyImpulseResponseBuffers[static_cast<size_t> (index)]);
            readyImpulseResponses.finishedRead (1);
            convolution.loadImpulseResponse (std::move (impulse), currentSampleRate,
                juce::dsp::Convolution::Stereo::yes,
                juce::dsp::Convolution::Trim::no,
                juce::dsp::Convolution::Normalise::no);
        }

        void run() override
        {
            auto handledGeneration = requestGeneration.load (std::memory_order_acquire);
            while (! threadShouldExit())
            {
                wait (20);
                if (threadShouldExit())
                    break;

                const auto generation = requestGeneration.load (std::memory_order_acquire);
                if (generation == handledGeneration)
                    continue;

                const int room = requestedRoom.load (std::memory_order_relaxed);
                const float length = requestedLength.load (std::memory_order_relaxed);
                const bool reverse = requestedReverse.load (std::memory_order_relaxed);
                auto impulse = makeShapedImpulseResponse (room, length, reverse);
                if (generation != requestGeneration.load (std::memory_order_acquire))
                    continue;

                bool published = false;
                while (! threadShouldExit()
                       && generation == requestGeneration.load (std::memory_order_acquire))
                {
                    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
                    readyImpulseResponses.prepareToWrite (1, start1, size1, start2, size2);
                    if (size1 + size2 > 0)
                    {
                        const int index = size1 > 0 ? start1 : start2;
                        readyImpulseResponseBuffers[static_cast<size_t> (index)] = std::move (impulse);
                        publishPreview (readyImpulseResponseBuffers[static_cast<size_t> (index)]);
                        readyImpulseResponses.finishedWrite (1);
                        published = true;
                        break;
                    }

                    wait (5);
                }

                if (published)
                    handledGeneration = generation;
            }
        }

        double currentSampleRate { 44100.0 };
        int activeChannels { 2 };
        int maxBlockSize { 512 };
        int convolutionLatency { 0 };
        juce::dsp::ConvolutionMessageQueue convolutionQueue;
        juce::dsp::Convolution convolution;
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> predelayLines;
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> dryAlignmentLines;
        std::array<juce::dsp::StateVariableTPTFilter<float>, 2> dampingFilters;
        juce::AudioBuffer<float> dryScratch;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> predelay;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> wetMix;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> dampingCutoff;
        std::array<std::atomic<float>, previewSize> irPreview;
        juce::AbstractFifo readyImpulseResponses { 2 };
        std::array<juce::AudioBuffer<float>, 2> readyImpulseResponseBuffers;
        std::atomic<size_t> previewLength { 0 };
        std::atomic<int> requestedRoom { 2 };
        std::atomic<float> requestedLength { 1.0f };
        std::atomic<bool> requestedReverse { false };
        std::atomic<unsigned int> requestGeneration { 0 };
        int lastAudioRoom { -1 };
        float lastAudioLength { -1.0f };
        bool lastAudioReverse { false };
    };
}
