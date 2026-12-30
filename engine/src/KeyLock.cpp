#include "KeyLock.h"
#include <algorithm>
#include <cmath>

namespace vynl {

namespace {
constexpr double kCheckSeconds = 0.004;   // cada cuánto se revisa la deriva
constexpr double kMaxDrift = 0.007;       // deriva que obliga a saltar
constexpr double kSearch = 0.010;         // margen de búsqueda a cada lado
constexpr double kCompare = 0.018;        // tramo de onda que se compara
constexpr double kSpliceFade = 0.010;
constexpr double kAttackFade = 0.005;
constexpr double kAttackHold = 0.035;     // tras un golpe no se salta

float hermite(float a, float b, float c, float d, float t) noexcept {
    const float c1 = 0.5f * (c - a);
    const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * d;
    const float c3 = 0.5f * (d - a) + 1.5f * (b - c);
    return ((c3 * t + c2) * t + c1) * t + b;
}
} // namespace

StereoSample readTrack(const Track& track, double position) noexcept {
    const auto frames = track.frames();
    const auto index = static_cast<std::int64_t>(std::floor(position));
    const auto t = static_cast<float>(position - static_cast<double>(index));
    const auto at = [frames](const std::vector<float>& data, std::int64_t i) noexcept {
        return i >= 0 && i < frames ? data[static_cast<std::size_t>(i)] : 0.0f;
    };
    const auto channel = [&](const std::vector<float>& data) noexcept {
        return hermite(at(data, index - 1), at(data, index), at(data, index + 1), at(data, index + 2), t);
    };
    return {channel(track.left), channel(track.right)};
}

StereoSample readTrack(const Track& track, double position, const StemLevels& levels) noexcept {
    auto out = readTrack(track, position);
    const auto* stems = track.stems();
    if (stems == nullptr || levels == StemLevels{1.0f, 1.0f, 1.0f, 1.0f}) return out;
    const float rest = levels[static_cast<std::size_t>(Stem::melody)];
    out.left *= rest;
    out.right *= rest;
    constexpr std::array<Stem, 3> order{Stem::drums, Stem::bass, Stem::vocals};
    const auto frames = track.frames();
    const auto index = static_cast<std::int64_t>(std::floor(position));
    const auto t = static_cast<float>(position - static_cast<double>(index));
    for (std::size_t s = 0; s < 3; ++s) {
        const float gain = (levels[static_cast<std::size_t>(order[s])] - rest) * Stems::kScale;
        if (gain == 0.0f) continue;
        const auto* data = stems->data[s].data();
        const auto at = [&](std::int64_t i, int side) noexcept {
            return i >= 0 && i < frames ? static_cast<float>(data[2 * i + side]) : 0.0f;
        };
        const auto channel = [&](int side) noexcept {
            return hermite(at(index - 1, side), at(index, side), at(index + 1, side), at(index + 2, side), t);
        };
        out.left += gain * channel(0);
        out.right += gain * channel(1);
    }
    return out;
}

void KeyLock::reset(double position) noexcept {
    current_ = incoming_ = position;
    fade_ = wait_ = 0;
}

void KeyLock::fadeTo(double position, double seconds) noexcept {
    incoming_ = position;
    fade_ = fadeLength_ = std::max(1, static_cast<int>(seconds * outputRate_));
}

double KeyLock::bestMatch(const Track& track, double centre) const noexcept {
    const auto frames = track.frames();
    const auto mono = [&](std::int64_t i) noexcept {
        if (i < 0 || i >= frames) return 0.0f;
        const auto n = static_cast<std::size_t>(i);
        return track.left[n] + track.right[n];
    };
    const auto here = static_cast<std::int64_t>(current_);
    const auto base = static_cast<std::int64_t>(centre);
    const auto length = static_cast<std::int64_t>(kCompare * track.sampleRate);
    const auto range = static_cast<std::int64_t>(kSearch * track.sampleRate);
    const auto score = [&](std::int64_t offset, std::int64_t step) noexcept {
        float product = 0.0f, energy = 1.0e-9f;
        for (std::int64_t i = 0; i < length; i += step) {
            const float candidate = mono(base + offset + i);
            product += mono(here + i) * candidate;
            energy += candidate * candidate;
        }
        return product / std::sqrt(energy);
    };
    // Primero a saltos y después fino alrededor del mejor.
    constexpr std::int64_t coarse = 6;
    std::int64_t best = 0;
    float bestScore = score(0, coarse);
    for (std::int64_t offset = -range; offset <= range; offset += coarse)
        if (const float s = score(offset, coarse); s > bestScore) {
            bestScore = s;
            best = offset;
        }
    const auto around = best;
    bestScore = score(best, 2);
    for (std::int64_t offset = around - coarse; offset <= around + coarse; ++offset)
        if (const float s = score(offset, 2); s > bestScore) {
            bestScore = s;
            best = offset;
        }
    // La fracción se conserva para que el salto sea de un número entero de frames.
    return static_cast<double>(base + best) + (current_ - std::floor(current_));
}

void KeyLock::plan(const Track& track, double nominal, double tempo, double pitch) noexcept {
    const double unit = track.sampleRate / outputRate_, step = unit * pitch;
    const auto next = std::lower_bound(track.attacks.begin(), track.attacks.end(), static_cast<std::int64_t>(nominal));
    if (next != track.attacks.end()) {
        // Frames de salida hasta el golpe. Si está cerca, se entra ya en la posición que llega clavada.
        const double until = (static_cast<double>(*next) - nominal) / (tempo * unit);
        // El margen incluye un salto entero: mientras dura no se revisa nada.
        if (until <= (kAttackFade + kSpliceFade + 2.0 * kCheckSeconds) * outputRate_) {
            const double exact = static_cast<double>(*next) - until * step;
            if (std::abs(exact - current_) > 1.0) fadeTo(exact, std::min(kAttackFade, std::max(0.001, until / outputRate_)));
            wait_ = static_cast<int>(until + kAttackHold * outputRate_);
            return;
        }
    }
    if (std::abs(current_ - nominal) < kMaxDrift * track.sampleRate) return;
    // Se apunta algo por delante de la deriva, para que el siguiente salto tarde más.
    const double lead = std::clamp((tempo - pitch) * 0.05, -0.004, 0.004) * track.sampleRate;
    fadeTo(bestMatch(track, nominal + lead), kSpliceFade);
}

StereoSample KeyLock::next(const Track& track, double nominal, double tempo, double pitch, const StemLevels& levels) noexcept {
    if (fade_ == 0 && --wait_ <= 0) {
        wait_ = static_cast<int>(kCheckSeconds * outputRate_);
        plan(track, nominal, tempo, pitch);
    }
    const double step = pitch * track.sampleRate / outputRate_;
    auto out = readTrack(track, current_, levels);
    current_ += step;
    if (fade_ > 0) {
        const float x = 1.0f - static_cast<float>(fade_) / static_cast<float>(fadeLength_);
        const float w = x * x * (3.0f - 2.0f * x);
        const auto in = readTrack(track, incoming_, levels);
        out.left += (in.left - out.left) * w;
        out.right += (in.right - out.right) * w;
        incoming_ += step;
        if (--fade_ == 0) current_ = incoming_;
    }
    return out;
}

} // namespace vynl
