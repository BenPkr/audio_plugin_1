#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <vector>

namespace pv::dsp
{

class CircularAudioBuffer
{
public:
    void setCapacity (std::size_t capacity)
    {
        samples_.assign (capacity, 0.0f);
        writePosition_.store (0, std::memory_order_relaxed);
        readPosition_.store (0, std::memory_order_relaxed);
    }

    void clear() noexcept
    {
        std::fill (samples_.begin(), samples_.end(), 0.0f);
        writePosition_.store (0, std::memory_order_relaxed);
        readPosition_.store (0, std::memory_order_relaxed);
    }

    std::size_t capacity() const noexcept
    {
        return samples_.size();
    }

    // Queue operations are single-producer/single-consumer; indexed operations are single-threaded.
    bool tryPush (float sample) noexcept
    {
        const auto capacity = samples_.size();

        if (capacity == 0)
            return false;

        const auto writePosition = writePosition_.load (std::memory_order_relaxed);
        const auto readPosition = readPosition_.load (std::memory_order_acquire);

        if (writePosition - readPosition >= capacity)
            return false;

        samples_[writePosition % capacity] = sample;
        writePosition_.store (writePosition + 1, std::memory_order_release);
        return true;
    }

    bool tryPop (float& sample) noexcept
    {
        const auto capacity = samples_.size();

        if (capacity == 0)
            return false;

        const auto readPosition = readPosition_.load (std::memory_order_relaxed);
        const auto writePosition = writePosition_.load (std::memory_order_acquire);

        if (readPosition == writePosition)
            return false;

        sample = samples_[readPosition % capacity];
        readPosition_.store (readPosition + 1, std::memory_order_release);
        return true;
    }

    float readAt (std::size_t position) const noexcept
    {
        return samples_.empty() ? 0.0f : samples_[position % samples_.size()];
    }

    void writeAt (std::size_t position, float sample) noexcept
    {
        if (! samples_.empty())
            samples_[position % samples_.size()] = sample;
    }

    void addAt (std::size_t position, float sample) noexcept
    {
        if (! samples_.empty())
            samples_[position % samples_.size()] += sample;
    }

    void clearAt (std::size_t position) noexcept
    {
        if (! samples_.empty())
            samples_[position % samples_.size()] = 0.0f;
    }

private:
    std::vector<float> samples_;
    std::atomic<std::size_t> writePosition_ { 0 };
    std::atomic<std::size_t> readPosition_ { 0 };
};

} // namespace pv::dsp
