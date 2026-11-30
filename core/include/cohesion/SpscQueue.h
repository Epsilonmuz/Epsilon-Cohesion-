// Epsilon Cohesion — bounded single-producer / single-consumer FIFO.
//
// Real-time contract (producer side = audio thread):
//   * push() never allocates, never locks, never blocks, never throws.
//   * When full, push() drops the item and increments an overflow counter so the
//     consumer can report an honest "analysis gap" instead of silently lying.
// Storage is allocated once in the constructor.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace cohesion
{
template <typename T>
class SpscQueue
{
    static_assert (std::is_trivially_copyable_v<T>, "SpscQueue items must be trivially copyable");

public:
    explicit SpscQueue (std::size_t capacity)
        : size (capacity + 1), slots (std::make_unique<T[]> (capacity + 1)) {}

    SpscQueue (const SpscQueue&) = delete;
    SpscQueue& operator= (const SpscQueue&) = delete;

    std::size_t capacity() const noexcept { return size - 1; }

    // Producer thread only.
    bool push (const T& item) noexcept
    {
        const auto w = writeIndex.load (std::memory_order_relaxed);
        const auto next = w + 1 == size ? 0 : w + 1;
        if (next == readIndex.load (std::memory_order_acquire))
        {
            overflowCount.fetch_add (1, std::memory_order_relaxed);
            return false;
        }
        slots[w] = item;
        writeIndex.store (next, std::memory_order_release);
        return true;
    }

    // Consumer thread only.
    bool pop (T& out) noexcept
    {
        const auto r = readIndex.load (std::memory_order_relaxed);
        if (r == writeIndex.load (std::memory_order_acquire))
            return false;
        out = slots[r];
        readIndex.store (r + 1 == size ? 0 : r + 1, std::memory_order_release);
        return true;
    }

    // Consumer thread only: discards everything currently queued.
    void drain() noexcept
    {
        T scratch;
        while (pop (scratch)) {}
    }

    // Any thread. Monotonic; consumers diff successive reads.
    std::uint64_t overflows() const noexcept { return overflowCount.load (std::memory_order_relaxed); }

private:
    const std::size_t size;
    std::unique_ptr<T[]> slots;
    alignas (64) std::atomic<std::size_t> writeIndex { 0 };
    alignas (64) std::atomic<std::size_t> readIndex { 0 };
    alignas (64) std::atomic<std::uint64_t> overflowCount { 0 };
};
} // namespace cohesion
