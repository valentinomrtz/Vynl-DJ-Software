#pragma once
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

private:
    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        std::array<float, 2> s1{}, s2{};
        float run(float x, std::size_t channel) noexcept;
    };
    void update(const StripSettings& target) noexcept;
    void setBand(std::size_t band, float db) noexcept;
    void setFilter(float position) noexcept;
    float runFilter(float x, std::size_t channel) noexcept;

    double rate_ = 48000.0;
    int untilUpdate_ = 0;
    float trimDb_ = 0.0f, trimTarget_ = 1.0f, trim_ = 1.0f;
    std::array<float, 3> eqDb_{};
    std::array<Biquad, 3> bands_{};
    float filter_ = 0.0f;
    // Filtro de estado variable
    float g_ = 0.0f, h_ = 1.0f, wet_ = 0.0f;
    std::array<float, 2> ic1_{}, ic2_{};
};

} // namespace vynl
