#pragma once
#include "KeyLock.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace vynl {

// Limitador del máster. Mira 1,3 ms por delante y baja el volumen antes de que llegue el pico,
// en vez de recortar la onda. Retrasa la señal ese mismo tiempo.
class Limiter {
public:
    void prepare(double rate) noexcept {
        size_ = std::clamp(static_cast<int>(0.0013 * rate), 8, kMax);
        release_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.08 * rate)));
        reset();
    }
    void reset() noexcept {
        delay_.fill({});
        needed_.fill(1.0f);
        smooth_.fill(1.0f);
        sum_ = static_cast<double>(size_);
        held_ = 1.0f;
        at_ = quiet_ = 0;
    }
    StereoSample process(StereoSample in) noexcept {
        const float peak = std::max(std::abs(in.left), std::abs(in.right));
        const auto at = static_cast<std::size_t>(at_);
        needed_[at] = peak > kCeiling ? kCeiling / peak : 1.0f;
        quiet_ = needed_[at] < 1.0f ? size_ : std::max(0, quiet_ - 1);
        float lowest = 1.0f;
        if (quiet_ > 0) // casi nunca hay nada que limitar: solo entonces se busca
            for (int i = 0; i < size_; ++i) lowest = std::min(lowest, needed_[static_cast<std::size_t>(i)]);
        held_ = std::min(lowest, held_ + (1.0f - held_) * release_);
        // La media de lo mínimo llega a su valor justo cuando sale el pico.
        sum_ += static_cast<double>(held_) - static_cast<double>(smooth_[at]);
        smooth_[at] = held_;
        delay_[at] = in;
        at_ = at_ + 1 == size_ ? 0 : at_ + 1;
        const auto out = delay_[static_cast<std::size_t>(at_)];
        const float gain = std::min(1.0f, static_cast<float>(sum_ / size_));
        return {out.left * gain, out.right * gain};
    }

private:
    static constexpr int kMax = 256;
    static constexpr float kCeiling = 0.98f;
    std::array<StereoSample, kMax> delay_{};
    std::array<float, kMax> needed_{}, smooth_{};
    double sum_ = 0.0;
    float held_ = 1.0f, release_ = 0.001f;
    int size_ = 64, at_ = 0, quiet_ = 0;
};

} // namespace vynl
