#pragma once
#include "Crossover.h"
#include "Deck.h"
#include <array>

namespace vynl {

// Valores que fija el usuario. Ganancias en dB.
struct StripSettings {
    float trim = 0.0f;
    std::array<float, 3> eq{}; // graves, medios, agudos
    float filter = 0.0f;       // -1 paso bajo, 0 nada, 1 paso alto
};

// Ganancia, ecualizador y filtro de un canal. Solo hilo de audio.
class ChannelStrip {
public:
    void prepare(double sampleRate) noexcept;
    StereoSample process(StereoSample in, const StripSettings& target) noexcept;

    // Cuánto amplifica o atenúa el canal a una frecuencia, ya con los valores asentados.
    static float response(const StripSettings& settings, double hz, double sampleRate) noexcept;

private:
    // Aislador de tres bandas de un lado (izquierdo o derecho).
    struct Isolator {
        Crossover lowMid, midHigh, align;
        float run(float x, const std::array<float, 3>& gains) noexcept;
    };
    void update(const StripSettings& target) noexcept;
    void setFilter(float position) noexcept;
    float runFilter(float x, std::size_t channel) noexcept;

    double rate_ = 48000.0;
    int untilUpdate_ = 0;
    float trimDb_ = 0.0f, trimTarget_ = 1.0f, trim_ = 1.0f;
    std::array<float, 3> eqDb_{}, eqTarget_{1.0f, 1.0f, 1.0f}, eq_{1.0f, 1.0f, 1.0f};
    std::array<Isolator, 2> isolators_{};
    float eqWet_ = 0.0f; // con el EQ plano, la señal pasa intacta
    float eqWetStep_ = 0.0f;
    float filter_ = 0.0f;
    // Filtro de estado variable
    float g_ = 0.0f, h_ = 1.0f, wet_ = 0.0f;
    std::array<float, 2> ic1_{}, ic2_{};
};

} // namespace vynl
