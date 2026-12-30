#pragma once
#include <array>
#include <atomic>
#include <cstddef>

namespace vynl {

// Cola sin bloqueos para un único productor y un único consumidor.
// Capacidad útil: Size - 1.
template <typename T, std::size_t Size>
class SpscQueue {
    static_assert((Size & (Size - 1)) == 0, "Size debe ser potencia de 2");

public:
    bool push(const T& item) noexcept {
        const auto w = write_.load(std::memory_order_relaxed);
        const auto next = (w + 1) & (Size - 1);
        if (next == read_.load(std::memory_order_acquire)) return false;
        items_[w] = item;
        write_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(T& item) noexcept {
        const auto r = read_.load(std::memory_order_relaxed);
        if (r == write_.load(std::memory_order_acquire)) return false;
        item = items_[r];
        read_.store((r + 1) & (Size - 1), std::memory_order_release);
        return true;
    }

private:
    std::array<T, Size> items_{};
    alignas(64) std::atomic<std::size_t> write_{0};
    alignas(64) std::atomic<std::size_t> read_{0};
};

} // namespace vynl
