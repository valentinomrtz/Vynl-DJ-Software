#pragma once
#include "KeyLock.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

// Piezas con las que se construyen los efectos. Solo hilo de audio, salvo prepare().
namespace vynl::fx {

constexpr float kPi = std::numbers::pi_v<float>;

inline StereoSample operator+(StereoSample a, StereoSample b) noexcept { return {a.left + b.left, a.right + b.right}; }
inline StereoSample operator-(StereoSample a, StereoSample b) noexcept { return {a.left - b.left, a.right - b.right}; }
inline StereoSample operator*(StereoSample a, float g) noexcept { return {a.left * g, a.right * g}; }
inline float peakOf(StereoSample a) noexcept { return std::max(std::abs(a.left), std::abs(a.right)); }
// Saturación suave y barata, acotada a ±1.
inline float soft(float x) noexcept {
    x = std::clamp(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
inline StereoSample soft(StereoSample a) noexcept { return {soft(a.left), soft(a.right)}; }
inline float quiet(float x) noexcept { return std::abs(x) < 1.0e-15f ? 0.0f : x; } // evita denormales
inline float exponential(float low, float high, float x) noexcept { return low * std::pow(high / low, x); }
template <typename T, std::size_t N>
T choose(const std::array<T, N>& values, float x) noexcept {
    return values[static_cast<std::size_t>(std::clamp(x * static_cast<float>(N), 0.0f, static_cast<float>(N) - 1.0f))];
}

// Tiempo musical del deck.
struct Clock {
    double beat = 0.0;       // posición en golpes
    double perSample = 1.0 / 24000.0;
    float rate = 48000.0f;
    float samples(double beats) const noexcept { return static_cast<float>(beats / perSample); }
    double cycle(double beats) const noexcept { // de 0 a 1 dentro de un ciclo de tantos golpes
        const double x = beat / beats;
        return x - std::floor(x);
    }
};

constexpr float kStartSeconds = 0.003f; // lo que se guarda entra fundido: su principio se oye al releerlo

// Memoria circular. Vaciarla es inmediato: lo no escrito desde entonces se lee como silencio.
class Memory {
public:
    void prepare(double seconds, double rate) {
        std::size_t size = 1;
        while (static_cast<double>(size) < seconds * rate) size *= 2;
        data_.assign(size, {});
        start_ = std::max(1.0f, kStartSeconds * static_cast<float>(rate));
        clear();
    }
    void clear() noexcept { head_ = written_ = 0; }
    void write(StereoSample s) noexcept {
        data_[head_] = static_cast<float>(written_) < start_ ? s * (static_cast<float>(written_) / start_) : s;
        head_ = (head_ + 1) & (data_.size() - 1);
        written_ = std::min(written_ + 1, data_.size());
    }
    // Lo escrito hace tantos frames; 1 es lo último.
    StereoSample read(float delay) const noexcept {
        delay = std::max(1.0f, delay);
        const auto whole = static_cast<std::size_t>(delay);
        const float t = delay - static_cast<float>(whole);
        return at(whole) * (1.0f - t) + at(whole + 1) * t;
    }

private:
    StereoSample at(std::size_t delay) const noexcept {
        return delay > written_ ? StereoSample{} : data_[(head_ - delay) & (data_.size() - 1)];
    }
    std::vector<StereoSample> data_;
    std::size_t head_ = 0, written_ = 0;
    float start_ = 1.0f;
};

// Lectura con retardo que cambia de sitio fundiendo, sin variar el tono.
class Tap {
public:
    void reset() noexcept { *this = {}; }
    StereoSample read(const Memory& memory, float wanted, float fadeFrames) noexcept {
        if (!started_) { from_ = to_ = wanted; started_ = true; }
        if (mix_ >= 1.0f) {
            from_ = to_;
            if (std::abs(wanted - to_) > 0.5f) { to_ = wanted; mix_ = 0.0f; }
        }
        if (mix_ >= 1.0f) return memory.read(to_);
        mix_ = std::min(1.0f, mix_ + 1.0f / fadeFrames);
        return memory.read(from_) * (1.0f - mix_) + memory.read(to_) * mix_;
    }

private:
    float from_ = 0.0f, to_ = 0.0f, mix_ = 1.0f;
    bool started_ = false;
};

// Filtro de estado variable, estéreo.
class Svf {
public:
    struct Out { StereoSample low, band, high; };
    void set(float hz, float q, float rate) noexcept {
        if (hz == hz_ && q == q_) return;
        hz_ = hz;
        q_ = q;
        g_ = std::tan(kPi * std::clamp(hz, 10.0f, 0.45f * rate) / rate);
        k_ = 1.0f / q;
        h_ = 1.0f / (1.0f + g_ * (g_ + k_));
    }
    Out run(StereoSample x) noexcept {
        const auto l = side(x.left, a_[0], b_[0]);
        const auto r = side(x.right, a_[1], b_[1]);
        return {{l[0], r[0]}, {l[1], r[1]}, {l[2], r[2]}};
    }

private:
    std::array<float, 3> side(float x, float& a, float& b) const noexcept {
        const float band = h_ * (a + g_ * (x - b));
        const float low = b + g_ * band;
        a = quiet(2.0f * band - a);
        b = quiet(2.0f * low - b);
        return {low, band, x - k_ * band - low};
    }
    float hz_ = -1.0f, q_ = -1.0f, g_ = 0.0f, k_ = 1.0f, h_ = 1.0f;
    std::array<float, 2> a_{}, b_{};
};

struct Smooth {
    float value = 0.0f;
    bool started = false;
    float run(float target, float amount) noexcept {
        if (!started) { value = target; started = true; }
        return value += (target - value) * amount;
    }
};

// Sube de golpe con cada pico de la música y cae poco a poco.
class Pulse {
public:
    float run(StereoSample in, float rate) noexcept {
        const float level = peakOf(in);
        fast_ += (level - fast_) * std::min(1.0f, 700.0f / rate);
        slow_ += (level - slow_) * std::min(1.0f, 12.0f / rate);
        if (hold_ > 0.0f) hold_ -= 1.0f;
        else if (fast_ > 1.4f * slow_ + 0.01f) { target_ = 1.0f; hold_ = 0.12f * rate; }
        target_ *= 1.0f - 7.0f / rate;
        value_ += (target_ - value_) * std::min(1.0f, 400.0f / rate);
        return value_;
    }

private:
    float fast_ = 0.0f, slow_ = 0.0f, hold_ = 0.0f, target_ = 0.0f, value_ = 0.0f;
};

class Flange {
public:
    StereoSample run(StereoSample in, float position, float feedback, float rate) noexcept {
        const float ms = exponential(0.25f, 7.0f, std::clamp(position, 0.0f, 1.0f));
        const float delay = std::clamp(delay_.run(ms * 0.001f * rate, 0.002f), 1.0f, static_cast<float>(line_.size() - 3));
        const float spread = std::min(delay * 1.12f, static_cast<float>(line_.size() - 3));
        const StereoSample wet{read(delay).left, read(spread).right};
        start_ = std::min(1.0f, start_ + 1.0f / (kStartSeconds * rate));
        line_[head_] = soft(in * start_ + wet * feedback);
        head_ = (head_ + 1) % line_.size();
        return (in + wet) * 0.7f;
    }

private:
    StereoSample read(float delay) const noexcept {
        const auto whole = static_cast<std::size_t>(delay);
        const float t = delay - static_cast<float>(whole);
        const auto at = [this](std::size_t d) { return line_[(head_ + line_.size() - d) % line_.size()]; };
        return at(whole) * (1.0f - t) + at(whole + 1) * t;
    }
    std::array<StereoSample, 2048> line_{}; // 7 ms hasta 192 kHz
    std::size_t head_ = 0;
    float start_ = 0.0f;
    Smooth delay_;
};

class Phase {
public:
    StereoSample run(StereoSample in, float position, float feedback, float rate) noexcept {
        if (count_-- <= 0) {
            count_ = 15;
            const float hz = exponential(180.0f, 5000.0f, std::clamp(smooth_.run(position, 0.05f), 0.0f, 1.0f));
            for (std::size_t side = 0; side < 2; ++side) {
                const float t = std::tan(kPi * std::min(hz * (side == 0 ? 1.0f : 1.25f), 0.45f * rate) / rate);
                a_[side] = (t - 1.0f) / (t + 1.0f);
            }
        }
        const auto side = [&](float x, std::size_t s) {
            float y = soft(x + feedback * last_[s]);
            for (auto& z : stages_[s]) {
                const float v = a_[s] * y + z;
                z = quiet(y - a_[s] * v);
                y = v;
            }
            last_[s] = y;
            return 0.7f * (x + y);
        };
        return {side(in.left, 0), side(in.right, 1)};
    }

private:
    std::array<std::array<float, 8>, 2> stages_{};
    std::array<float, 2> a_{}, last_{};
    int count_ = 0;
    Smooth smooth_;
};

// Reverberación con ocho líneas realimentadas por una matriz de Hadamard.
class Hall {
public:
    void prepare(double rate) {
        constexpr std::array<double, 8> ms{29.7, 37.1, 41.1, 43.7, 53.3, 61.9, 71.3, 79.1};
        for (std::size_t i = 0; i < 8; ++i) lines_[i].assign(static_cast<std::size_t>(ms[i] * 0.001 * rate) | 1u, 0.0f);
        constexpr std::array<double, 4> diffusion{4.7, 7.3, 11.9, 17.1};
        for (std::size_t i = 0; i < 4; ++i) spread_[i].assign(static_cast<std::size_t>(diffusion[i] * 0.001 * rate) | 1u, {});
        clear();
    }
    void clear() noexcept {
        for (auto& line : lines_) std::fill(line.begin(), line.end(), 0.0f);
        for (auto& line : spread_) std::fill(line.begin(), line.end(), StereoSample{});
        damp_ = {};
        at_ = {};
        spreadAt_ = {};
    }
    // decay: ganancia por vuelta (hasta 0,98); damping: 0 brillante, 1 apagada.
    StereoSample run(StereoSample in, float decay, float damping) noexcept {
        for (std::size_t i = 0; i < 4; ++i) {
            auto& cell = spread_[i][spreadAt_[i]];
            const auto out = cell - in * 0.6f;
            cell = in + out * 0.6f;
            cell = {quiet(cell.left), quiet(cell.right)};
            if (++spreadAt_[i] >= spread_[i].size()) spreadAt_[i] = 0;
            in = out;
        }
        std::array<float, 8> x{};
        for (std::size_t i = 0; i < 8; ++i) {
            const float s = lines_[i][at_[i]];
            damp_[i] = quiet(s + (damp_[i] - s) * damping);
            x[i] = damp_[i];
        }
        const StereoSample out{0.35f * (x[0] - x[2] + x[4] - x[6]), 0.35f * (x[1] - x[3] + x[5] - x[7])};
        for (std::size_t step = 4; step > 0; step /= 2)
            for (std::size_t i = 0; i < 8; i += 2 * step)
                for (std::size_t k = i; k < i + step; ++k) {
                    const float a = x[k], b = x[k + step];
                    x[k] = a + b;
                    x[k + step] = a - b;
                }
        for (std::size_t i = 0; i < 8; ++i) {
            lines_[i][at_[i]] = 0.35355339f * decay * x[i] + 0.5f * (i % 2 == 0 ? in.left : in.right);
            if (++at_[i] >= lines_[i].size()) at_[i] = 0;
        }
        return out;
    }

private:
    std::array<std::vector<float>, 8> lines_;
    std::array<std::vector<StereoSample>, 4> spread_;
    std::array<float, 8> damp_{};
    std::array<std::size_t, 8> at_{};
    std::array<std::size_t, 4> spreadAt_{};
};

// Reduce bits y frecuencia de muestreo.
class Crush {
public:
    StereoSample run(StereoSample in, float amount) noexcept {
        phase_ += exponential(1.0f, 0.03f, amount);
        if (phase_ >= 1.0f) {
            phase_ -= 1.0f;
            const float steps = std::exp2(11.0f - 8.5f * amount);
            held_ = {std::round(in.left * steps) / steps, std::round(in.right * steps) / steps};
        }
        return held_;
    }

private:
    StereoSample held_;
    float phase_ = 1.0f;
};

// Repite el principio de lo grabado desde que se activó, en trozos de tantos golpes.
class Masher {
public:
    void reset() noexcept { *this = {}; }
    StereoSample run(StereoSample in, Memory& memory, const Clock& clock, double beats) noexcept {
        if (perBeat_ <= 0.0) perBeat_ = 1.0 / clock.perSample;
        if (static_cast<double>(recorded_) < 4.0 * perBeat_) {
            memory.write(in);
            ++recorded_;
        }
        const double length = std::max(64.0, beats * perBeat_);
        const double position = std::fmod(elapsed_, length);
        elapsed_ += 1.0;
        const float edge = 0.003f * clock.rate;
        if (elapsed_ <= length && recorded_ >= static_cast<std::int64_t>(elapsed_)) // primera vuelta
            return in * std::min(1.0f, static_cast<float>(length - position) / edge);
        const float wanted = static_cast<float>(static_cast<double>(recorded_) - position);
        const float gain = std::min(1.0f, std::min(static_cast<float>(position), static_cast<float>(length - position)) / edge);
        return wanted < 1.0f ? in : memory.read(wanted) * gain;
    }

private:
    double perBeat_ = 0.0, elapsed_ = 0.0;
    std::int64_t recorded_ = 0;
};

// Dos lecturas solapadas que suben o bajan el tono de lo que entra.
class Shifter {
public:
    StereoSample run(const Memory& memory, float ratio, float grain) noexcept {
        phase_ += (1.0f - ratio) / grain;
        phase_ -= std::floor(phase_);
        const float other = phase_ < 0.5f ? phase_ + 0.5f : phase_ - 0.5f;
        const auto window = [](float p) { const float s = std::sin(kPi * p); return s * s; };
        return memory.read(2.0f + phase_ * grain) * window(phase_) + memory.read(2.0f + other * grain) * window(other);
    }

private:
    float phase_ = 0.0f;
};

} // namespace vynl::fx
