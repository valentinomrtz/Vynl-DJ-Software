#include "ChannelStrip.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace vynl {

namespace {
constexpr int kUpdateFrames = 32; // los coeficientes se recalculan cada tantos frames
constexpr float kDamping = 1.0f / 1.1f; // resonancia suave del filtro

float towards(float current, float target, float step) noexcept {
    return current + std::clamp(target - current, -step, step);
}
// Al final el paso no llega a mover el número: ahí se cierra, o nunca sería exacto.
void settle(float& current, float target) noexcept {
    const float next = current + (target - current) * 0.004f;
    current = std::abs(target - next) < 1.0e-5f || next == current ? target : next;
}
// Al mínimo, la banda desaparece del todo.
float bandGain(float db) noexcept { return db <= -40.0f ? 0.0f : std::pow(10.0f, db / 20.0f); }
} // namespace

void ChannelStrip::prepare(double sampleRate) noexcept {
    *this = {};
    rate_ = sampleRate;
    eqWetStep_ = static_cast<float>(1.0 / (0.02 * sampleRate));
    for (auto& side : isolators_) {
        side.lowMid.prepare(kLowMidHz, sampleRate);
        side.midHigh.prepare(kMidHighHz, sampleRate);
        side.align.prepare(kMidHighHz, sampleRate);
    }
}

float ChannelStrip::Isolator::run(float x, const std::array<float, 3>& gains) noexcept {
    const auto [low, rest] = lowMid.split(x);
    const auto [mid, high] = midHigh.split(rest);
    return gains[0] * align.align(low) + gains[1] * mid + gains[2] * high;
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
        eqDb_[i] = target.eq[i];
        eqTarget_[i] = bandGain(eqDb_[i]);
    }
    if (filter_ != target.filter) {
        const float next = towards(filter_, target.filter, 20.0f * seconds);
        // Al cruzar el centro se pasa por cero: ahí el filtro no suena y puede cambiar de tipo.
        filter_ = filter_ * next < 0.0f ? 0.0f : next;
        setFilter(filter_);
    }
}

float ChannelStrip::response(const StripSettings& settings, double hz, double sampleRate) noexcept {
    ChannelStrip strip;
    strip.prepare(sampleRate);
    using Complex = std::complex<double>;
    Complex total = std::pow(10.0, settings.trim / 20.0);
    // Las tres bandas salen en fase, así que sus aportaciones se suman sin más.
    const double low = Crossover::lowShare(hz, kLowMidHz), belowHigh = Crossover::lowShare(hz, kMidHighHz);
    total *= low * bandGain(settings.eq[0])
           + (1.0 - low) * (belowHigh * bandGain(settings.eq[1]) + (1.0 - belowHigh) * bandGain(settings.eq[2]));
    if (settings.filter != 0.0f) {
        strip.setFilter(settings.filter);
        const double w = std::tan(std::numbers::pi * std::min(hz, 0.45 * sampleRate) / sampleRate) / strip.g_;
        const Complex denominator(1.0 - w * w, kDamping * w);
        const Complex filtered = (settings.filter < 0.0f ? 1.0 : -w * w) / denominator;
        total *= 1.0 + static_cast<double>(strip.wet_) * (filtered - 1.0);
    }
    return static_cast<float>(std::abs(total));
}

StereoSample ChannelStrip::process(StereoSample in, const StripSettings& target) noexcept {
    if (untilUpdate_-- <= 0) {
        untilUpdate_ = kUpdateFrames - 1;
        update(target);
    }
    if (trim_ != trimTarget_) settle(trim_, trimTarget_);
    bool flat = true;
    for (std::size_t i = 0; i < 3; ++i) {
        settle(eq_[i], eqTarget_[i]);
        flat = flat && eq_[i] == 1.0f;
    }
    eqWet_ = towards(eqWet_, flat ? 0.0f : 1.0f, eqWetStep_);

    std::array<float, 2> x{in.left * trim_, in.right * trim_};
    for (std::size_t c = 0; c < 2; ++c) {
        // Siempre en marcha: así está listo cuando se mueve un mando.
        const float shaped = isolators_[c].run(x[c], eq_);
        if (eqWet_ > 0.0f) x[c] += eqWet_ * (shaped - x[c]);
        x[c] = runFilter(x[c], c);
    }
    return {x[0], x[1]};
}

} // namespace vynl
