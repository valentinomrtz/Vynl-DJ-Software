#include "vynl/Waveform.h"
#include <algorithm>

namespace vynl {

Waveform analyseWaveform(const Track& track, int framesPerPoint) {
    Waveform result;
    if (!track.valid() || framesPerPoint <= 0) return result;

    const auto total = track.left.size();
    const auto step = static_cast<std::size_t>(framesPerPoint);
    result.framesPerPoint = framesPerPoint;
    result.points.reserve((total + step - 1) / step);

    for (std::size_t start = 0; start < total; start += step) {
        const auto end = std::min(start + step, total);
        WavePoint p;
        for (auto i = start; i < end; ++i) {
            p.min = std::min({p.min, track.left[i], track.right[i]});
            p.max = std::max({p.max, track.left[i], track.right[i]});
        }
        result.points.push_back(p);
    }
    return result;
}

} // namespace vynl
