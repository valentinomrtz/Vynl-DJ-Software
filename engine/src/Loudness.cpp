#include "vynl/Loudness.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace vynl {

namespace {
constexpr double kTarget = -11.0; // entre un máster de club (-7) y uno antiguo (-15)
constexpr double kMaxGain = 12.0;
constexpr double kSilence = -70.0;

struct Biquad {
    double b0, b1, b2, a1, a2, z1 = 0.0, z2 = 0.0;
    double process(double x) noexcept {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Ponderación K de la norma, calculada para cualquier frecuencia de muestreo.
Biquad shelf(double rate) {
    const double k = std::tan(std::numbers::pi * 1681.974450955533 / rate), q = 0.7071752369554196;
    const double high = std::pow(10.0, 3.999843853973347 / 20.0), band = std::pow(high, 0.4996667741545416);
    const double a0 = 1.0 + k / q + k * k;
    return {(high + band * k / q + k * k) / a0, 2.0 * (k * k - high) / a0, (high - band * k / q + k * k) / a0,
            2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0};
}
Biquad highPass(double rate) {
    const double k = std::tan(std::numbers::pi * 38.13547087602444 / rate), q = 0.5003270373238773;
    const double a0 = 1.0 + k / q + k * k;
    return {1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0};
}

double toLufs(double energy) { return energy > 0.0 ? -0.691 + 10.0 * std::log10(energy) : -200.0; }
} // namespace

Loudness measureLoudness(const Track& track) {
    Loudness result;
    if (!track.valid()) return result;
    const auto hop = static_cast<std::size_t>(std::max(1.0, 0.1 * track.sampleRate));
    std::vector<double> tenths; // energía media de cada décima de segundo
    std::array<std::array<Biquad, 2>, 2> filters{{{shelf(track.sampleRate), highPass(track.sampleRate)},
                                                  {shelf(track.sampleRate), highPass(track.sampleRate)}}};
    double sum = 0.0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < track.left.size(); ++i) {
        result.peak = std::max({result.peak, std::abs(track.left[i]), std::abs(track.right[i])});
        const double l = filters[0][1].process(filters[0][0].process(track.left[i]));
        const double r = filters[1][1].process(filters[1][0].process(track.right[i]));
        sum += l * l + r * r;
        if (++count == hop) {
            tenths.push_back(sum / static_cast<double>(hop));
            sum = 0.0;
            count = 0;
        }
    }
    std::vector<double> blocks; // de 400 ms, cada 100
    for (std::size_t i = 3; i < tenths.size(); ++i) blocks.push_back(0.25 * (tenths[i] + tenths[i - 1] + tenths[i - 2] + tenths[i - 3]));
    const auto average = [&](double gate) {
        double total = 0.0;
        std::size_t n = 0;
        for (const double b : blocks)
            if (toLufs(b) > gate) { total += b; ++n; }
        return n > 0 ? toLufs(total / static_cast<double>(n)) : kSilence;
    };
    const double first = average(kSilence);
    if (first > kSilence) result.lufs = average(std::max(kSilence, first - 10.0));
    return result;
}

float autoGain(const Loudness& loudness) noexcept {
    if (loudness.lufs <= kSilence || loudness.peak <= 0.0f) return 0.0f;
    double gain = std::clamp(kTarget - loudness.lufs, -kMaxGain, kMaxGain);
    if (gain > 0.0) gain = std::min(gain, std::max(0.0, -20.0 * std::log10(static_cast<double>(loudness.peak))));
    return static_cast<float>(gain);
}

} // namespace vynl
