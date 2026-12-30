#include "ChannelStrip.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace vynl {

namespace {
constexpr int kUpdateFrames = 32; // los coeficientes se recalculan cada tantos frames
constexpr std::array<double, 3> kBandHz{200.0, 1000.0, 3500.0};
constexpr float kDamping = 1.0f / 1.1f; // resonancia suave del filtro

float towards(float current, float target, float step) noexcept {
    return current + std::clamp(target - current, -step, step);
}
} // namespace

void ChannelStrip::prepare(double sampleRate) noexcept {
    *this = {};
    rate_ = sampleRate;
}

float ChannelStrip::Biquad::run(float x, std::size_t c) noexcept {
    const float y = b0 * x + s1[c];
    s1[c] = b1 * x - a1 * y + s2[c];
    s2[c] = b2 * x - a2 * y;
    // Sin entrada, el estado decae hasta denormales: se corta antes.
    if (std::abs(s1[c]) < 1.0e-15f) s1[c] = 0.0f;
    if (std::abs(s2[c]) < 1.0e-15f) s2[c] = 0.0f;
    return y;
}

// Filtros de Robert Bristow-Johnson: estante, campana y estante. A 0 dB no alteran la señal.
void ChannelStrip::setBand(std::size_t band, float db) noexcept {
    auto& f = bands_[band];
    if (db == 0.0f) {
        f.b0 = 1.0f;
        f.b1 = f.a1;
        f.b2 = f.a2;
        return;
    }
    const double a = std::pow(10.0, db / 40.0);
    const double w = 2.0 * std::numbers::pi * kBandHz[band] / rate_;
    const double cosine = std::cos(w);
    double b0, b1, b2, a0, a1, a2;
    if (band == 1) {
        const double alpha = std::sin(w) / (2.0 * 0.5);
        b0 = 1.0 + alpha * a; b1 = -2.0 * cosine; b2 = 1.0 - alpha * a;
        a0 = 1.0 + alpha / a; a1 = b1;            a2 = 1.0 - alpha / a;
    } else {
        const double sign = band == 0 ? 1.0 : -1.0;
        const double root = 2.0 * std::sqrt(a) * std::sin(w) / std::numbers::sqrt2;
        b0 = a * ((a + 1.0) - sign * (a - 1.0) * cosine + root);
        b1 = sign * 2.0 * a * ((a - 1.0) - sign * (a + 1.0) * cosine);
        b2 = a * ((a + 1.0) - sign * (a - 1.0) * cosine - root);
        a0 = (a + 1.0) + sign * (a - 1.0) * cosine + root;
        a1 = sign * -2.0 * ((a - 1.0) + sign * (a + 1.0) * cosine);
        a2 = (a + 1.0) + sign * (a - 1.0) * cosine - root;
    }
    f.b0 = static_cast<float>(b0 / a0);
    f.b1 = static_cast<float>(b1 / a0);
    f.b2 = static_cast<float>(b2 / a0);
    f.a1 = static_cast<float>(a1 / a0);
    f.a2 = static_cast<float>(a2 / a0);
}

void ChannelStrip::setFilter(float position) noexcept {
    const float amount = std::abs(position);
    wet_ = std::min(1.0f, amount / 0.05f); // entra fundido para no dar un salto
    const double hz = position < 0.0f ? 18000.0 * std::pow(80.0 / 18000.0, amount)
                                      : 20.0 * std::pow(8000.0 / 20.0, amount);
    g_ = static_cast<float>(std::tan(std::numbers::pi * std::min(hz, 0.45 * rate_) / rate_));
    h_ = 1.0f / (1.0f + g_ * (g_ + kDamping));
}

float ChannelStrip::runFilter(float x, std::size_t c) noexcept {
    const float v3 = x - ic2_[c];
    const float v1 = h_ * (ic1_[c] + g_ * v3);
    const float v2 = ic2_[c] + g_ * v1;
    ic1_[c] = 2.0f * v1 - ic1_[c];
    ic2_[c] = 2.0f * v2 - ic2_[c];
    if (std::abs(ic1_[c]) < 1.0e-15f) ic1_[c] = 0.0f;
    if (std::abs(ic2_[c]) < 1.0e-15f) ic2_[c] = 0.0f;
    const float filtered = filter_ < 0.0f ? v2 : x - kDamping * v1 - v2;
    return x + wet_ * (filtered - x);
}

void ChannelStrip::update(const StripSettings& target) noexcept {
    const auto seconds = static_cast<float>(kUpdateFrames / rate_);
    if (trimDb_ != target.trim) {
        trimDb_ = target.trim;
        trimTarget_ = std::pow(10.0f, trimDb_ / 20.0f);
    }
    for (std::size_t i = 0; i < 3; ++i) {
        if (eqDb_[i] == target.eq[i]) continue;
        eqDb_[i] = towards(eqDb_[i], target.eq[i], 900.0f * seconds); // de tope a tope en unos 35 ms
        setBand(i, eqDb_[i]);
    }
    if (filter_ != target.filter) {
        const float next = towards(filter_, target.filter, 20.0f * seconds);
        // Al cruzar el centro se pasa por cero: ahí el filtro no suena y puede cambiar de tipo.
        filter_ = filter_ * next < 0.0f ? 0.0f : next;
        setFilter(filter_);
    }
}

StereoSample ChannelStrip::process(StereoSample in, const StripSettings& target) noexcept {
    if (untilUpdate_-- <= 0) {
        untilUpdate_ = kUpdateFrames - 1;
        update(target);
    }
    if (trim_ != trimTarget_) {
        trim_ += (trimTarget_ - trim_) * 0.004f;
        if (std::abs(trimTarget_ - trim_) < 1.0e-5f) trim_ = trimTarget_;
    }
    std::array<float, 2> x{in.left * trim_, in.right * trim_};
    for (std::size_t c = 0; c < 2; ++c) {
        for (auto& band : bands_) x[c] = band.run(x[c], c);
        x[c] = runFilter(x[c], c);
    }
    return {x[0], x[1]};
}

} // namespace vynl
