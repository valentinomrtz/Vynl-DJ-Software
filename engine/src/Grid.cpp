#include "vynl/Grid.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace vynl {

namespace {
constexpr std::size_t kMaxAttacks = 2000, kMinAttacks = 16;
constexpr double kMinStrength = 0.35; // 1 = todos los golpes clavados, 0 = al azar

// Cuánto coinciden los golpes con negras, corcheas y semicorcheas. Mirar las tres evita que los
// platos a contratiempo anulen a los bombos.
using Harmonics = std::array<std::complex<double>, 3>;
Harmonics match(const std::vector<std::int64_t>& attacks, std::size_t count, double origin, double period) {
    Harmonics sum{};
    for (std::size_t i = 0; i < count; ++i) {
        const auto one = std::polar(1.0, 2.0 * std::numbers::pi * (static_cast<double>(attacks[i]) - origin) / period);
        const auto two = one * one;
        sum[0] += one;
        sum[1] += two;
        sum[2] += two * two;
    }
    for (auto& s : sum) s /= static_cast<double>(count);
    return sum;
}
double score(const Harmonics& h) { return std::norm(h[0]) + std::norm(h[1]) + std::norm(h[2]); }
} // namespace

std::optional<Grid> fitGrid(const std::vector<std::int64_t>& attacks, double sampleRate, Grid guess, double tolerance) {
    if (!(sampleRate > 0.0) || !(guess.bpm > 0.0) || !std::isfinite(guess.bpm) || !std::isfinite(guess.firstBeat)
        || !(tolerance > 0.0) || attacks.size() < kMinAttacks) return {};
    const auto count = std::min(attacks.size(), kMaxAttacks);
    // Con el origen en medio, un error de tempo desplaza lo mismo hacia los dos lados.
    const double length = static_cast<double>(attacks[count - 1] - attacks[0]);
    const double origin = static_cast<double>(attacks[0]) + 0.5 * length;
    const double beats = std::max(1.0, length * guess.bpm / (60.0 * sampleRate));
    const auto period = [&](double bpm) { return 60.0 * sampleRate / bpm; };

    double best = guess.bpm, bestScore = -1.0;
    const auto search = [&](double centre, double range, double step) {
        for (double r = -range; r <= range; r += step) {
            const double bpm = centre * (1.0 + r);
            if (const double s = score(match(attacks, count, origin, period(bpm))); s > bestScore) {
                bestScore = s;
                best = bpm;
            }
        }
    };
    const double step = 0.1 / beats; // un paso mueve los extremos la quinta parte de una semicorchea
    search(guess.bpm, tolerance, step);
    const double coarse = best;
    search(coarse, step, step / 20.0);

    const auto found = match(attacks, count, origin, period(best));
    std::size_t strongest = 0;
    for (std::size_t h = 1; h < found.size(); ++h)
        if (std::abs(found[h]) > 1.3 * std::abs(found[strongest])) strongest = h;
    if (std::abs(found[strongest]) < kMinStrength) return {};
    // De las posiciones posibles, la más cercana al golpe marcado.
    const double unit = period(best) / static_cast<double>(1u << strongest);
    const double phase = origin + std::arg(found[strongest]) / (2.0 * std::numbers::pi) * unit;
    return Grid{phase + std::round((guess.firstBeat - phase) / unit) * unit, best};
}

} // namespace vynl
