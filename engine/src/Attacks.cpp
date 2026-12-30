#include "vynl/Attacks.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace vynl {

std::vector<std::int64_t> findAttacks(const Track& track) {
    std::vector<std::int64_t> result;
    if (!track.valid()) return result;
    // Un golpe es un tramo de 1,5 ms con mucha más energía que los 20 ms anteriores. Se mira dos
    // veces: con casi toda la señal, para bombos, y solo con lo agudo, para que un bajo sostenido
    // no tape platos y cajas.
    const auto hop = std::max<std::int64_t>(1, static_cast<std::int64_t>(0.0015 * track.sampleRate));
    constexpr std::size_t kHistory = 13;
    constexpr std::array<float, 2> kRise{5.0f, 9.0f}; // en agudos los golpes destacan mucho más
    constexpr std::array<float, 2> kEmphasis{0.7f, 0.97f};
    std::array<std::vector<float>, 2> energy;
    std::array<float, 2> floor{};
    for (std::size_t band = 0; band < 2; ++band) {
        auto& e = energy[band];
        e.reserve(static_cast<std::size_t>(track.frames() / hop + 1));
        float before = 0.0f;
        for (std::int64_t start = 0; start + hop <= track.frames(); start += hop) {
            float sum = 0.0f;
            for (auto i = static_cast<std::size_t>(start); i < static_cast<std::size_t>(start + hop); ++i) {
                const float x = track.left[i] + track.right[i];
                const float bright = x - kEmphasis[band] * before;
                before = x;
                sum += bright * bright;
            }
            e.push_back(sum / static_cast<float>(hop));
        }
        if (e.empty()) return result;
        auto sorted = e;
        const auto loud = sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() * 9 / 10);
        std::nth_element(sorted.begin(), loud, sorted.end());
        floor[band] = 0.05f * *loud;
    }

    const auto rises = [&](std::size_t band, std::size_t i) {
        const auto& e = energy[band];
        if (e[i] < floor[band]) return false;
        const auto available = std::min(kHistory, i);
        float past = 1.0e-9f;
        for (std::size_t k = 1; k <= available; ++k) past += e[i - k] / static_cast<float>(available);
        return e[i] > kRise[band] * past;
    };
    const auto gap = static_cast<std::int64_t>(0.05 * track.sampleRate);
    for (std::size_t i = 0; i < energy[0].size(); ++i) {
        const auto frame = static_cast<std::int64_t>(i) * hop;
        if ((result.empty() || frame - result.back() >= gap) && (rises(0, i) || rises(1, i))) result.push_back(frame);
    }
    return result;
}

} // namespace vynl
