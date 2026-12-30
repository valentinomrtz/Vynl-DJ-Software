#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>
#include "vynl/Stems.h"

namespace vynl {

// Track decodificado por completo en memoria. Inmutable una vez cargado en un deck.
struct Track {
    std::vector<float> left;
    std::vector<float> right; // mismo tamaño que left
    double sampleRate = 44100.0;
    std::vector<std::int64_t> attacks; // golpes, en orden; los usa el bloqueo de tono (véase Attacks.h)

    // Los stems llegan después, con el track ya puesto. Se ponen una sola vez, desde el hilo de
    // control, y viven lo mismo que el track; el audio los ve cuando están completos.
    bool attach(std::unique_ptr<const Stems> stems) const {
        if (stems == nullptr || stemsOwner_ != nullptr) return false;
        for (const auto& s : stems->data)
            if (s.size() != 2 * left.size()) return false;
        stemsOwner_ = std::move(stems);
        stems_.store(stemsOwner_.get(), std::memory_order_release);
        return true;
    }
    const Stems* stems() const noexcept { return stems_.load(std::memory_order_acquire); }

    std::int64_t frames() const noexcept { return static_cast<std::int64_t>(left.size()); }
    bool valid() const noexcept {
        return !left.empty() && left.size() == right.size() && sampleRate > 0.0;
    }

private:
    mutable std::unique_ptr<const Stems> stemsOwner_;
    mutable std::atomic<const Stems*> stems_{nullptr};
};

} // namespace vynl
