#pragma once
#include <cstdint>
#include <vector>

namespace vynl {

// Track decodificado por completo en memoria. Inmutable una vez cargado en un deck.
struct Track {
    std::vector<float> left;
    std::vector<float> right; // mismo tamaño que left
    double sampleRate = 44100.0;
    std::vector<std::int64_t> attacks; // golpes, en orden; los usa el bloqueo de tono (véase Attacks.h)

    std::int64_t frames() const noexcept { return static_cast<std::int64_t>(left.size()); }
    bool valid() const noexcept {
        return !left.empty() && left.size() == right.size() && sampleRate > 0.0;
    }
};

} // namespace vynl
