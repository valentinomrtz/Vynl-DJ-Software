#include "vynl/Waveform.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace vynl {

Waveform analyseWaveform(const Track& track, int framesPerPoint) {
    Waveform result;
    if (!track.valid() || framesPerPoint <= 0) return result;

    const auto total = track.left.size();
    const auto step = static_cast<std::size_t>(framesPerPoint);
    result.framesPerPoint = framesPerPoint;
    result.points.reserve((total + step - 1) / step);

    const auto coefficient = [&track](double hz) {
        return static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * hz / track.sampleRate));
    };
    const float lowAmount = coefficient(250.0), highAmount = coefficient(2500.0);
    float low1 = 0.0f, low2 = 0.0f, high1 = 0.0f;

    for (std::size_t start = 0; start < total; start += step) {
        const auto end = std::min(start + step, total);
        WavePoint p;
        for (auto i = start; i < end; ++i) {
            p.min = std::min({p.min, track.left[i], track.right[i]});
            p.max = std::max({p.max, track.left[i], track.right[i]});
            const float x = 0.5f * (track.left[i] + track.right[i]);
            low1 += lowAmount * (x - low1);
            low2 += lowAmount * (low1 - low2);
            high1 += highAmount * (x - high1);
            p.low = std::max(p.low, std::abs(low2));
            p.mid = std::max(p.mid, std::abs(high1 - low2));
            p.high = std::max(p.high, std::abs(x - high1));
        }
        result.points.push_back(p);
    }
    return result;
}

} // namespace vynl
