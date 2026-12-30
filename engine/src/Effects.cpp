#include "FxRack.h"

namespace vynl {

namespace {
constexpr auto kEchoes = "Ecos y reverbs";
constexpr auto kModulation = "Modulación";
constexpr auto kFilters = "Filtros";
constexpr auto kRhythm = "Ritmo y corte";
constexpr auto kTexture = "Textura";
constexpr auto kMacro = "Combinados";

constexpr std::array<FxInfo, static_cast<std::size_t>(FxType::count)> kCatalog{{
    {FxType::delay, "Delay", "TIEMPO", kEchoes, 0.6f},
    {FxType::delayT3, "Delay T3", "REPETIR", kEchoes, 0.5f},
    {FxType::tapeDelay, "Tape Delay", "TIEMPO", kEchoes, 0.6f},
    {FxType::rampDelay, "Ramp Delay", "DESTINO", kEchoes, 0.3f},
    {FxType::reverb, "Reverb", "TAMAÑO", kEchoes, 0.6f},
    {FxType::reverbT3, "Reverb T3", "TAMAÑO", kEchoes, 0.5f},
    {FxType::iceverb, "Iceverb", "HIELO", kEchoes, 0.5f},
    {FxType::flanger, "Flanger", "RITMO", kModulation, 0.4f},
    {FxType::flangerPulse, "Flanger Pulse", "FUERZA", kModulation, 0.7f},
    {FxType::flangerFlux, "Flanger Flux", "PUNTO", kModulation, 0.5f},
    {FxType::phaser, "Phaser", "RITMO", kModulation, 0.4f},
    {FxType::phaserPulse, "Phaser Pulse", "FUERZA", kModulation, 0.7f},
    {FxType::phaserFlux, "Phaser Flux", "PUNTO", kModulation, 0.5f},
    {FxType::filter, "Filter", "CORTE", kFilters, 0.5f},
    {FxType::filterLfo, "Filter LFO", "RITMO", kFilters, 0.4f},
    {FxType::filterPulse, "Filter Pulse", "FUERZA", kFilters, 0.7f},
    {FxType::filter92, "Filter:92", "CORTE", kFilters, 0.5f},
    {FxType::filter92Lfo, "Filter:92 LFO", "RITMO", kFilters, 0.4f},
    {FxType::filter92Pulse, "Filter:92 Pulse", "FUERZA", kFilters, 0.7f},
    {FxType::peakFilter, "Peak Filter", "TONO", kFilters, 0.5f},
    {FxType::formantFilter, "Formant Filter", "VOCAL", kFilters, 0.2f},
    {FxType::gater, "Gater", "RITMO", kRhythm, 0.6f},
    {FxType::beatmasher, "Beatmasher 2", "LARGO", kRhythm, 0.5f},
    {FxType::beatSlicer, "BeatSlicer", "PATRÓN", kRhythm, 0.4f},
    {FxType::reverseGrain, "Reverse Grain", "GRANO", kRhythm, 0.4f},
    {FxType::bouncer, "Bouncer", "VELOC.", kRhythm, 0.5f},
    {FxType::autoBouncer, "Auto Bouncer", "PATRÓN", kRhythm, 0.4f},
    {FxType::transposeStretch, "Transpose Stretch", "TONO", kTexture, 0.25f},
    {FxType::turntable, "Turntable FX", "FRENO", kRhythm, 0.4f},
    {FxType::ringModulator, "Ring Modulator", "TONO", kTexture, 0.4f},
    {FxType::digitalLoFi, "Digital LoFi", "RUINA", kTexture, 0.5f},
    {FxType::mulhollandDrive, "Mulholland Drive", "FUERZA", kTexture, 0.5f},
    {FxType::wormHole, "WormHole", "FUERZA", kMacro, 0.5f},
    {FxType::laserSlicer, "LaserSlicer", "FUERZA", kMacro, 0.5f},
    {FxType::granuPhase, "GranuPhase", "FUERZA", kMacro, 0.5f},
    {FxType::bassOMatic, "Bass-o-Matic", "FUERZA", kMacro, 0.5f},
    {FxType::polarWind, "PolarWind", "FUERZA", kMacro, 0.5f},
    {FxType::eventHorizon, "EventHorizon", "FUERZA", kMacro, 0.5f},
    {FxType::zzzurp, "Zzzurp", "FUERZA", kMacro, 0.5f},
    {FxType::flightTest, "FlightTest", "FUERZA", kMacro, 0.5f},
    {FxType::strrretchSlow, "Strrretch (Slow)", "ESTIRAR", kMacro, 0.5f},
    {FxType::strrretchFast, "Strrretch (Fast)", "ESTIRAR", kMacro, 0.5f},
    {FxType::darkMatter, "DarkMatter", "FUERZA", kMacro, 0.5f},
}};
} // namespace

std::span<const FxInfo> fxCatalog() { return kCatalog; }

namespace fx {
namespace {
using S = StereoSample;

// Une la función de cada efecto con su estado; reiniciar es volver al estado inicial.
template <typename State, bool Tail = false>
class Fx final : public Effect {
public:
    void reset() noexcept override { state_ = State{}; }
    S run(S in, float a, const Clock& c, Workspace& w) noexcept override { return state_.run(in, a, c, w); }
    bool hasTail() const noexcept override { return Tail; }

private:
    State state_;
};

enum class Motion { manual, lfo, pulse };
float triangle(double phase) noexcept { return static_cast<float>(1.0 - std::abs(2.0 * phase - 1.0)); }
constexpr std::array<double, 7> kSweepBeats{64, 32, 16, 8, 4, 2, 1};

// Posición de 0 a 1 de un efecto que se mueve a mano, al compás o con los golpes.
template <Motion M>
struct Mover {
    Pulse pulse;
    float run(S in, float a, const Clock& c) noexcept {
        if constexpr (M == Motion::manual) return a;
        if constexpr (M == Motion::lfo) return triangle(c.cycle(choose(kSweepBeats, a)));
        if constexpr (M == Motion::pulse) return 0.12f + a * 0.85f * pulse.run(in, c.rate);
    }
};

template <Motion M>
struct Flanger {
    Mover<M> mover;
    Flange flange;
    S run(S in, float a, const Clock& c, Workspace&) noexcept {
        return flange.run(in, 1.0f - mover.run(in, a, c), 0.72f, c.rate);
    }
};

template <Motion M>
struct Phaser {
    Mover<M> mover;
    Phase phase;
    S run(S in, float a, const Clock& c, Workspace&) noexcept { return phase.run(in, mover.run(in, a, c), 0.6f, c.rate); }
};

// Four: cuatro polos en escalera. Si no, dos polos con más resonancia y saturación.
template <Motion M, bool Four>
struct Filter {
    Mover<M> mover;
    Svf first, second;
    Smooth position;
    int count = 0;
    bool highPass = false;
    float wet = 1.0f;
    S run(S in, float a, const Clock& c, Workspace&) noexcept {
        const float x = position.run(mover.run(in, a, c), 120.0f / c.rate);
        if (count-- <= 0) {
            count = 15;
            float hz = exponential(120.0f, 12000.0f, x);
            if constexpr (M == Motion::manual) { // izquierda, paso bajo; derecha, paso alto; centro, nada
                const float side = 2.0f * x - 1.0f;
                highPass = side > 0.0f;
                hz = highPass ? exponential(20.0f, 9000.0f, side) : exponential(18000.0f, 90.0f, -side);
                wet = std::min(1.0f, std::abs(side) * 20.0f);
            }
            first.set(hz, Four ? 0.8f : 2.6f, c.rate);
            second.set(hz, 1.9f, c.rate);
        }
        const auto drive = Four ? in : soft(in * 1.3f) * 0.8f;
        auto out = pick(first.run(drive));
        if constexpr (Four) out = pick(second.run(out));
        return in + (soft(out * 0.8f) * 1.25f - in) * wet;
    }
    S pick(const Svf::Out& o) const noexcept { return highPass ? o.high : o.low; }
};

struct PeakFilter {
    Svf svf;
    Smooth position;
    S run(S in, float a, const Clock& c, Workspace&) noexcept {
        svf.set(exponential(80.0f, 9000.0f, position.run(a, 0.002f)), 5.0f, c.rate);
        return soft(in * 0.55f + svf.run(in).band * 1.1f);
    }
};

struct Formant {
    std::array<Svf, 3> bands;
    Smooth position;
    S run(S in, float a, const Clock& c, Workspace&) noexcept {
        // a, e, i, o, u
        static constexpr std::array<std::array<float, 3>, 5> vowels{{{800, 1150, 2900}, {450, 1800, 2500}, {300, 2250, 3000}, {450, 800, 2830}, {325, 700, 2700}}};
        const float x = std::min(3.999f, position.run(a, 0.002f) * 4.0f);
        const auto i = static_cast<std::size_t>(x);
        const float t = x - static_cast<float>(i);
        static constexpr std::array<float, 3> gains{1.0f, 0.7f, 0.45f};
        S out;
        for (std::size_t b = 0; b < 3; ++b) {
            bands[b].set(vowels[i][b] + (vowels[i + 1][b] - vowels[i][b]) * t, 9.0f, c.rate);
            out = out + bands[b].run(in).band * (gains[b] * 0.45f);
        }
        return soft(out) * 1.3f;
    }
};

constexpr std::array<double, 9> kEchoBeats{0.125, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0};

struct Delay {
    Tap tap;
    Svf low, high;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        low.set(9000.0f, 0.7f, c.rate);
        high.set(130.0f, 0.7f, c.rate);
        const auto echo = tap.read(w.memory, c.samples(choose(kEchoBeats, a)), 0.03f * c.rate);
        const auto shaped = high.run(low.run(echo).low).high;
        // El eco cambia de lado en cada vuelta.
        w.memory.write(soft(S{in.left * 0.95f + shaped.right * 0.58f, in.right * 0.95f + shaped.left * 0.58f}));
        return echo;
    }
};

struct DelayT3 {
    Tap tap;
    Svf filter;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        filter.set(1100.0f, 0.6f, c.rate);
        const auto echo = tap.read(w.memory, c.samples(0.75), 0.03f * c.rate);
        w.memory.write(soft(in * 0.95f + filter.run(echo).band * (1.7f * 0.9f * a)));
        return echo;
    }
};

struct TapeDelay {
    Smooth glide;
    Svf tone;
    double wow = 0.0;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        tone.set(4200.0f, 0.6f, c.rate);
        wow += 0.7 / c.rate;
        if (wow > 1.0) wow -= 1.0;
        // El cambio de tiempo arrastra el tono, como al variar la velocidad de una cinta.
        const float base = glide.run(c.samples(0.25 + 0.75 * a), 2.0f / c.rate);
        const float delay = base * (1.0f + 0.0008f * std::sin(static_cast<float>(2.0 * std::numbers::pi * wow)));
        const auto echo = w.memory.read(delay);
        w.memory.write(soft((in + tone.run(echo).low * 0.72f) * 1.25f) * 0.9f);
        return echo;
    }
};

struct RampDelay {
    float beats = 1.0f;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        const float target = exponential(0.0625f, 2.0f, a);
        const auto step = static_cast<float>(c.perSample) / 4.0f; // un golpe de diferencia, en cuatro golpes
        beats += std::clamp(target - beats, -step, step);
        const auto echo = w.memory.read(c.samples(beats));
        w.memory.write(soft(in * 0.95f + echo * 0.66f));
        return echo;
    }
};

template <int Kind> // 0 clara, 1 oscura, 2 con filtro resonante
struct Reverb {
    Svf high, ice;
    Smooth tone;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        high.set(Kind == 1 ? 90.0f : 180.0f, 0.7f, c.rate);
        const float size = Kind == 2 ? 0.7f : a;
        auto out = w.hall.run(high.run(in).high * 0.8f, 0.72f + 0.25f * size, Kind == 1 ? 0.55f : 0.22f);
        if constexpr (Kind == 2) {
            ice.set(exponential(500.0f, 7000.0f, tone.run(a, 0.002f)), 7.0f, c.rate);
            out = soft(out * 0.35f + ice.run(out).band * 0.6f);
        }
        return out;
    }
};

struct Gater {
    Smooth gate;
    S run(S in, float a, const Clock& c, Workspace&) noexcept {
        static constexpr std::array<double, 5> beats{1.0, 0.5, 0.25, 0.1875, 0.125};
        const float open = c.cycle(choose(beats, a)) < 0.5 ? 1.0f : 0.0f;
        return in * gate.run(open, 500.0f / c.rate);
    }
};

struct Beatmasher {
    Masher masher;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        static constexpr std::array<double, 7> beats{4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 0.0625};
        return masher.run(in, w.memory, c, choose(beats, a));
    }
};

// Relee trozos ya sonados dentro del mismo compás.
struct BeatSlicer {
    Tap tap;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        static constexpr std::array<std::array<int, 8>, 6> patterns{{
            {0, 0, 2, 2, 4, 4, 6, 6}, {0, 1, 0, 3, 4, 3, 4, 7}, {0, 1, 2, 0, 1, 2, 0, 1},
            {0, 0, 0, 3, 3, 3, 6, 6}, {0, 1, 1, 1, 4, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}}};
        w.memory.write(in);
        const auto slice = static_cast<std::size_t>(c.cycle(4.0) * 8.0) % 8;
        const int back = static_cast<int>(slice) - choose(patterns, a)[slice];
        return tap.read(w.memory, 1.0f + c.samples(0.5 * back), 0.003f * c.rate);
    }
};

struct ReverseGrain {
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        static constexpr std::array<double, 5> beats{2.0, 1.0, 0.5, 0.25, 0.125};
        w.memory.write(in);
        const double grain = choose(beats, a);
        const double phase = c.cycle(grain);
        const float length = c.samples(grain), position = static_cast<float>(phase) * length;
        const float gain = std::min(1.0f, std::min(position, length - position) / (0.004f * c.rate));
        return w.memory.read(1.0f + 2.0f * position) * std::max(0.0f, gain);
    }
};

// Repite la primera parte de cada golpe.
S stutter(S in, double parts, const Clock& c, Workspace& w, Tap& tap) noexcept {
    w.memory.write(in);
    const double part = std::floor(c.cycle(1.0) * parts);
    return tap.read(w.memory, 1.0f + c.samples(part / parts), 0.002f * c.rate);
}

struct Bouncer {
    Tap tap;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        static constexpr std::array<double, 6> parts{2, 3, 4, 6, 8, 16};
        return stutter(in, choose(parts, a), c, w, tap);
    }
};

struct AutoBouncer {
    Tap tap;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        static constexpr std::array<std::array<double, 4>, 5> patterns{{{1, 2, 1, 4}, {2, 2, 4, 8}, {1, 3, 1, 6}, {4, 2, 8, 4}, {2, 4, 8, 16}}};
        const auto beat = static_cast<std::size_t>(c.cycle(4.0) * 4.0) % 4;
        return stutter(in, choose(patterns, a)[beat], c, w, tap);
    }
};

struct Transpose {
    Shifter shifter;
    Smooth ratio;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        w.memory.write(in);
        const float semitones = std::round((a - 0.5f) * 48.0f); // dos octavas a cada lado
        return shifter.run(w.memory, ratio.run(std::exp2(semitones / 12.0f), 0.001f), 0.07f * c.rate);
    }
};

struct Turntable {
    float delay = 1.0f, speed = 1.0f;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        w.memory.write(in);
        speed = std::max(0.0f, speed - 1.0f / c.samples(0.25 + 3.75 * a)); // se para en 1/4 a 4 golpes
        if (speed <= 0.0f) return {};
        delay += 1.0f - speed;
        return w.memory.read(delay) * std::min(1.0f, speed * 8.0f);
    }
};

struct RingModulator {
    double phase = 0.0;
    Smooth hz;
    S run(S in, float a, const Clock& c, Workspace&) noexcept {
        phase += hz.run(exponential(100.0f, 8371.0f, a), 0.002f) / c.rate;
        phase -= std::floor(phase);
        return in * (1.3f * std::sin(static_cast<float>(2.0 * std::numbers::pi * phase)));
    }
};

struct LoFi {
    Crush crush;
    S run(S in, float a, const Clock&, Workspace&) noexcept { return crush.run(in, a); }
};

struct Drive {
    Svf tone, bass;
    S last;
    S run(S in, float a, const Clock& c, Workspace&) noexcept {
        bass.set(60.0f, 0.7f, c.rate);
        tone.set(5500.0f, 0.8f, c.rate);
        const float gain = exponential(1.5f, 30.0f, a);
        const auto pushed = bass.run(in).high * gain + last * (0.35f * a);
        // Algo asimétrica: añade armónicos pares, como una válvula.
        const auto stage = [](float x) { return soft(soft(x + 0.25f) * 1.6f - 0.35f); };
        last = {stage(pushed.left), stage(pushed.right)};
        const auto out = tone.run(last).low;
        return bass.run(out).high * (0.75f - 0.25f * a);
    }
};

// Estira lo que suena con granos y vuelve a coger la música cada cierto tiempo.
template <bool Slow>
struct Stretch {
    float delay = 1.0f, phase = 0.0f;
    std::array<float, 2> grains{1.0f, 1.0f};
    double last = 1.0;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        w.memory.write(in);
        const double cycle = c.cycle(Slow ? 4.0 : 1.0);
        if (cycle < last) delay = 1.0f;
        last = cycle;
        delay += 0.95f * a; // lo que se retrasa la lectura en cada frame
        const float before = phase;
        phase += 1.0f / ((Slow ? 0.09f : 0.035f) * c.rate);
        if (before < 0.5f && phase >= 0.5f) grains[1] = delay;
        if (phase >= 1.0f) { phase -= 1.0f; grains[0] = delay; }
        const float other = phase < 0.5f ? phase + 0.5f : phase - 0.5f;
        const auto window = [](float p) { const float s = std::sin(kPi * p); return s * s; };
        return w.memory.read(grains[0]) * window(phase) + w.memory.read(grains[1]) * window(other);
    }
};

// --- Combinados: un solo mando mueve varias cosas a la vez ---

struct WormHole {
    Svf filter;
    Flange flange;
    Tap tap;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        filter.set(exponential(9000.0f, 350.0f, a), 1.5f + 4.0f * a, c.rate);
        const auto moved = flange.run(filter.run(in).low, triangle(c.cycle(8.0)), 0.5f + 0.35f * a, c.rate);
        const auto echo = tap.read(w.memory, c.samples(0.75), 0.03f * c.rate);
        w.memory.write(soft(moved * 0.8f + echo * (0.75f * a)));
        return soft(moved + echo * a);
    }
};

struct LaserSlicer {
    Masher masher;
    Flange flange;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        static constexpr std::array<double, 5> beats{1.0, 0.5, 0.25, 0.125, 0.0625};
        return flange.run(masher.run(in, w.memory, c, choose(beats, a)), triangle(c.cycle(2.0)), 0.5f + 0.35f * a, c.rate);
    }
};

struct GranuPhase {
    Tap tap;
    Phase phase;
    Smooth gate;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        const float open = gate.run(c.cycle(2.0) >= 0.5 ? 1.0f : 0.0f, 400.0f / c.rate); // golpes 2 y 4
        const auto echo = tap.read(w.memory, c.samples(0.25), 0.02f * c.rate);
        w.memory.write(soft(in * open + echo * (0.35f + 0.5f * a)));
        return phase.run(echo, triangle(c.cycle(4.0)), 0.5f, c.rate);
    }
};

struct BassOMatic {
    Tap tap;
    Svf filter;
    Smooth gate;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        const auto cut = stutter(in, a < 0.5f ? 3.0 : 6.0, c, w, tap);
        filter.set(exponential(6000.0f, 220.0f, a), 2.0f, c.rate);
        const float open = gate.run(c.cycle(1.0 / 3.0) < 1.0 - 0.5 * a ? 1.0f : 0.0f, 500.0f / c.rate);
        return soft(filter.run(cut).low * (1.1f * open));
    }
};

struct PolarWind {
    Flange flange;
    Svf high;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        high.set(exponential(60.0f, 1800.0f, a), 1.2f, c.rate);
        const auto cold = high.run(flange.run(in, triangle(c.cycle(16.0)), 0.8f, c.rate)).high;
        return soft(cold * (1.0f - 0.5f * a) + w.hall.run(cold * 0.7f, 0.8f + 0.16f * a, 0.15f) * a);
    }
};

struct EventHorizon {
    Svf filter;
    Tap tap;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        filter.set(exponential(14000.0f, 180.0f, a), 2.2f, c.rate);
        const auto dark = filter.run(in).low;
        const auto echo = tap.read(w.memory, c.samples(0.5), 0.03f * c.rate);
        w.memory.write(soft(dark * 0.8f + echo * (0.85f * a)));
        return soft(dark * (1.0f - 0.4f * a) + echo * a);
    }
};

struct Zzzurp {
    Masher masher;
    Flange flange;
    Crush crush;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        static constexpr std::array<double, 4> beats{1.0, 0.5, 0.25, 0.125};
        auto x = masher.run(in, w.memory, c, choose(beats, a));
        x = crush.run(flange.run(x, triangle(c.cycle(4.0)), 0.7f, c.rate), 0.65f * a);
        return soft(x + w.hall.run(x * 0.5f, 0.88f, 0.3f) * (0.8f * a));
    }
};

struct FlightTest {
    Svf filter;
    Tap tap;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        filter.set(exponential(200.0f, 7000.0f, a), 6.0f, c.rate);
        const auto rising = in * (1.0f - 0.7f * a) + filter.run(in).band * 0.35f;
        const auto echo = tap.read(w.memory, c.samples(0.75), 0.03f * c.rate);
        w.memory.write(soft(rising * 0.8f + echo * (0.5f + 0.42f * a)));
        return soft(rising + echo * (0.3f + 0.7f * a));
    }
};

struct DarkMatter {
    Crush crush;
    Tap tap;
    float level = 0.0f;
    S run(S in, float a, const Clock& c, Workspace& w) noexcept {
        const auto rough = crush.run(in, 0.35f + 0.6f * a);
        const auto echo = tap.read(w.memory, c.samples(0.375), 0.03f * c.rate);
        w.memory.write(soft(rough * 0.7f + echo * (0.7f * a)));
        const auto sum = rough + echo * a;
        const float peak = peakOf(sum);
        level += (peak - level) * (peak > level ? 0.01f : 0.0002f);
        return soft(sum * (0.6f / std::max(0.2f, level)));
    }
};

template <typename State, bool Tail = false>
std::unique_ptr<Effect> make() { return std::make_unique<Fx<State, Tail>>(); }
} // namespace

std::unique_ptr<Effect> makeEffect(FxType type) {
    using M = Motion;
    switch (type) {
        case FxType::delay: return make<Delay, true>();
        case FxType::delayT3: return make<DelayT3, true>();
        case FxType::tapeDelay: return make<TapeDelay, true>();
        case FxType::rampDelay: return make<RampDelay, true>();
        case FxType::reverb: return make<Reverb<0>, true>();
        case FxType::reverbT3: return make<Reverb<1>, true>();
        case FxType::iceverb: return make<Reverb<2>, true>();
        case FxType::flanger: return make<Flanger<M::lfo>>();
        case FxType::flangerPulse: return make<Flanger<M::pulse>>();
        case FxType::flangerFlux: return make<Flanger<M::manual>>();
        case FxType::phaser: return make<Phaser<M::lfo>>();
        case FxType::phaserPulse: return make<Phaser<M::pulse>>();
        case FxType::phaserFlux: return make<Phaser<M::manual>>();
        case FxType::filter: return make<Filter<M::manual, true>>();
        case FxType::filterLfo: return make<Filter<M::lfo, true>>();
        case FxType::filterPulse: return make<Filter<M::pulse, true>>();
        case FxType::filter92: return make<Filter<M::manual, false>>();
        case FxType::filter92Lfo: return make<Filter<M::lfo, false>>();
        case FxType::filter92Pulse: return make<Filter<M::pulse, false>>();
        case FxType::peakFilter: return make<PeakFilter>();
        case FxType::formantFilter: return make<Formant>();
        case FxType::gater: return make<Gater>();
        case FxType::beatmasher: return make<Beatmasher>();
        case FxType::beatSlicer: return make<BeatSlicer>();
        case FxType::reverseGrain: return make<ReverseGrain>();
        case FxType::bouncer: return make<Bouncer>();
        case FxType::autoBouncer: return make<AutoBouncer>();
        case FxType::transposeStretch: return make<Transpose>();
        case FxType::turntable: return make<Turntable>();
        case FxType::ringModulator: return make<RingModulator>();
        case FxType::digitalLoFi: return make<LoFi>();
        case FxType::mulhollandDrive: return make<Drive>();
        case FxType::wormHole: return make<WormHole>();
        case FxType::laserSlicer: return make<LaserSlicer>();
        case FxType::granuPhase: return make<GranuPhase, true>();
        case FxType::bassOMatic: return make<BassOMatic>();
        case FxType::polarWind: return make<PolarWind>();
        case FxType::eventHorizon: return make<EventHorizon>();
        case FxType::zzzurp: return make<Zzzurp>();
        case FxType::flightTest: return make<FlightTest>();
        case FxType::strrretchSlow: return make<Stretch<true>>();
        case FxType::strrretchFast: return make<Stretch<false>>();
        case FxType::darkMatter: return make<DarkMatter>();
        case FxType::count: break;
    }
    return make<Delay, true>();
}
} // namespace fx
} // namespace vynl
