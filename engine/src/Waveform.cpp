#include "vynl/Waveform.h"
#include "Crossover.h"
#include <algorithm>
#include <cmath>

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
} // namespace

Waveform analyseWaveform(const Track& track, int framesPerPoint) {
    Waveform result;
    if (!track.valid() || framesPerPoint <= 0) return result;

    const auto total = track.left.size();
    const auto step = static_cast<std::size_t>(framesPerPoint);
    result.framesPerPoint = framesPerPoint;
    result.points.reserve((total + step - 1) / step);

    // Cortes de 24 dB por octava, para que un bombo no aparezca también en los medios.
    Crossover lowCut, highCut;
    lowCut.prepare(kLowMidHz, track.sampleRate);
    highCut.prepare(kMidHighHz, track.sampleRate);

    for (std::size_t start = 0; start < total; start += step) {
        const auto end = std::min(start + step, total);
        WavePoint p;
        for (auto i = start; i < end; ++i) {
            p.min = std::min({p.min, track.left[i], track.right[i]});
            p.max = std::max({p.max, track.left[i], track.right[i]});
            const float x = 0.5f * (track.left[i] + track.right[i]);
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

} // namespace vynl
