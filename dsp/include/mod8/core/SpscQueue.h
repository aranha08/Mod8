#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace mod8
{

// Lock-free single-producer / single-consumer queue of trivially copyable
// items. Used to hand effect instances between the message and audio threads.
template <typename T, size_t Capacity>
class SpscQueue
{
    static_assert ((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
    bool push (const T& item) noexcept
    {
        const size_t w = writeIdx.load (std::memory_order_relaxed);
        const size_t r = readIdx.load (std::memory_order_acquire);
        if (w - r >= Capacity)
            return false;
        items[w & (Capacity - 1)] = item;
        writeIdx.store (w + 1, std::memory_order_release);
        return true;
    }

    bool pop (T& out) noexcept
    {
        const size_t r = readIdx.load (std::memory_order_relaxed);
        const size_t w = writeIdx.load (std::memory_order_acquire);
        if (r == w)
            return false;
        out = items[r & (Capacity - 1)];
        readIdx.store (r + 1, std::memory_order_release);
        return true;
    }

    bool empty() const noexcept
    {
        return readIdx.load (std::memory_order_acquire) == writeIdx.load (std::memory_order_acquire);
    }

private:
    std::array<T, Capacity> items {};
    std::atomic<size_t> writeIdx { 0 }, readIdx { 0 };
};

} // namespace mod8
