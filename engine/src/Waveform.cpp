#include "vynl/Waveform.h"
#include "Crossover.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace vynl {

namespace {
float usualPeak(const std::vector<WavePoint>& points, float WavePoint::*band) {
    std::vector<float> values;
    values.reserve(points.size());
    for (const auto& p : points) values.push_back(p.*band);
    const auto at = values.begin() + static_cast<std::ptrdiff_t>((values.size() - 1) * 98 / 100);
    std::nth_element(values.begin(), at, values.end());
    return *at;
}

// sample(i) da los dos canales.
template <typename Sample>
Waveform analyse(Sample sample, std::size_t total, double sampleRate, int framesPerPoint) {
    Waveform result;
    if (total == 0 || framesPerPoint <= 0 || !(sampleRate > 0.0)) return result;


    const auto step = static_cast<std::size_t>(framesPerPoint);
    result.framesPerPoint = framesPerPoint;
    result.points.reserve((total + step - 1) / step);

    // Cortes de 24 dB por octava, para que un bombo no aparezca también en los medios.
    Crossover lowCut, highCut;
    lowCut.prepare(kLowMidHz, sampleRate);
    highCut.prepare(kMidHighHz, sampleRate);

    for (std::size_t start = 0; start < total; start += step) {
        const auto end = std::min(start + step, total);
        WavePoint p;
        for (auto i = start; i < end; ++i) {
            const auto [left, right] = sample(i);
            p.min = std::min({p.min, left, right});
            p.max = std::max({p.max, left, right});
            const float x = 0.5f * (left + right);
            const auto [low, rest] = lowCut.split(x);
            const auto [mid, high] = highCut.split(rest);
            p.low = std::max(p.low, std::abs(low));
            p.mid = std::max(p.mid, std::abs(mid));
            p.high = std::max(p.high, std::abs(high));
        }
        result.points.push_back(p);
    }
    result.lowPeak = usualPeak(result.points, &WavePoint::low);
    result.midPeak = usualPeak(result.points, &WavePoint::mid);
    result.highPeak = usualPeak(result.points, &WavePoint::high);
    return result;
}
} // namespace

Waveform analyseWaveform(const Track& track, int framesPerPoint) {
    if (!track.valid()) return {};
    return analyse([&](std::size_t i) { return std::pair(track.left[i], track.right[i]); }, track.left.size(), track.sampleRate, framesPerPoint);
}

StemWaves analyseStems(const Stems& stems, double sampleRate, int framesPerPoint) {
    StemWaves result;
    for (std::size_t s = 0; s < result.size(); ++s) {
        const auto& data = stems.data[s];
        result[s] = analyse([&](std::size_t i) {
            return std::pair(static_cast<float>(data[2 * i]) * Stems::kScale, static_cast<float>(data[2 * i + 1]) * Stems::kScale);
        }, data.size() / 2, sampleRate, framesPerPoint);
    }
    return result;
}

WavePoint mixStems(const WavePoint& full, const StemWaves& stems, std::size_t index, const StemLevels& levels) noexcept {
    constexpr std::array<Stem, 3> order{Stem::drums, Stem::bass, Stem::vocals};
    const float melody = levels[static_cast<std::size_t>(Stem::melody)];
    WavePoint out = full;
    for (const auto band : {&WavePoint::low, &WavePoint::mid, &WavePoint::high}) {
        // Los picos no se suman; las energías, casi.
        float rest = full.*band * (full.*band), sum = 0.0f;
        for (std::size_t s = 0; s < 3; ++s) {
            if (index >= stems[s].points.size()) continue;
            const float peak = stems[s].points[index].*band, level = levels[static_cast<std::size_t>(order[s])];
            rest -= peak * peak;
            sum += level * level * peak * peak;
        }
        out.*band = std::min(full.*band, std::sqrt(sum + melody * melody * std::max(0.0f, rest)));
    }
    return out;
}

} // namespace vynl
