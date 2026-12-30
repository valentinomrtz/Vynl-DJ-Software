#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace vynl {

// Límites entre graves, medios y agudos, comunes al ecualizador y a la forma de onda.
constexpr double kLowMidHz = 220.0;
constexpr double kMidHighHz = 2800.0;

// Reparte la señal en dos con filtros de Linkwitz-Riley de cuarto orden (24 dB por octava).
// La suma de las dos partes conserva el nivel a cualquier frecuencia; solo gira la fase.
class Crossover {
public:
    struct Parts {
        float low = 0.0f, high = 0.0f;
    };

    void prepare(double hz, double rate) noexcept {
        *this = {};
        g_ = static_cast<float>(std::tan(std::numbers::pi * std::min(hz, 0.45 * rate) / rate));
        h_ = 1.0f / (1.0f + g_ * (g_ + kDamping));
    }
    Parts split(float x) noexcept {
        const auto first = run(stages_[0], x);
        return {run(stages_[1], first.low).low, run(stages_[2], first.high).high};
    }
    // El mismo giro de fase que split(), sin repartir: iguala una banda que no pasa por él.
    float align(float x) noexcept {
        const auto parts = run(stages_[0], x);
        return parts.low + parts.high - kDamping * parts.band;
    }
    // Parte que va a los graves a una frecuencia, de 0 a 1.
    static double lowShare(double hz, double cut) noexcept { return 1.0 / (1.0 + std::pow(hz / cut, 4.0)); }

private:
    static constexpr float kDamping = std::numbers::sqrt2_v<float>;
    struct Stage {
        float a = 0.0f, b = 0.0f;
    };
    struct Outputs {
        float low, band, high;
    };
    Outputs run(Stage& s, float x) const noexcept {
        const float band = h_ * (s.a + g_ * (x - s.b));
        const float low = s.b + g_ * band;
        s.a = 2.0f * band - s.a;
        s.b = 2.0f * low - s.b;
        // Sin entrada, el estado decae hasta denormales: se corta antes.
        if (std::abs(s.a) < 1.0e-15f) s.a = 0.0f;
        if (std::abs(s.b) < 1.0e-15f) s.b = 0.0f;
        return {low, band, x - kDamping * band - low};
    }
    float g_ = 0.0f, h_ = 1.0f;
    std::array<Stage, 3> stages_{};
};

} // namespace vynl
