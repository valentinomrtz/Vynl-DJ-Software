#include "FxRack.h"

namespace vynl {

using fx::operator+;
using fx::operator*;

struct FxRack::Slot {
    Slot() {
        for (std::size_t i = 0; i < effects.size(); ++i) effects[i] = fx::makeEffect(static_cast<FxType>(i));
    }
    std::array<std::unique_ptr<fx::Effect>, static_cast<std::size_t>(FxType::count)> effects;
    fx::Workspace work;
    FxSlotSettings target;
    FxType type = FxType::delay;
    bool running = false;
    float level = 0.0f;  // encendido, con fundido
    float amount = 0.5f;
    float leaving = 1.0f; // al cambiar de efecto, lo que queda del eco del anterior
    int silent = 0;      // frames seguidos sin señal en la cola

    fx::Effect& effect() const { return *effects[static_cast<std::size_t>(type)]; }

    StereoSample process(StereoSample in, float mix, const fx::Clock& clock, float smoothing) noexcept;
};

FxRack::FxRack() {
    for (auto& unit : slots_)
        for (auto& slot : unit) slot = std::make_unique<Slot>();
}
FxRack::~FxRack() = default;

void FxRack::prepare(double sampleRate) {
    smoothing_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.01 * sampleRate)));
    for (auto& unit : slots_)
        for (auto& slot : unit) {
            slot->work.memory.prepare(8.0, sampleRate);
            slot->work.hall.prepare(sampleRate);
            slot->running = false;
            slot->level = 0.0f;
        }
}

void FxRack::configure(int unit, const FxUnitSettings& settings) noexcept {
    const auto u = static_cast<std::size_t>(unit);
    mix_[u] = settings.mix;
    for (std::size_t i = 0; i < kFxSlots; ++i) slots_[u][i]->target = settings.slots[i];
}

bool FxRack::idle() const noexcept {
    for (const auto& unit : slots_)
        for (const auto& slot : unit)
            if (slot->running || slot->target.on) return false;
    return true;
}

StereoSample FxRack::Slot::process(StereoSample in, float mix, const fx::Clock& clock, float smoothing) noexcept {
    const bool wanted = target.on && target.type == type;
    if (!running) {
        if (!target.on) return in;
        type = target.type;
        effect().reset();
        work.memory.clear();
        work.hall.clear();
        amount = target.amount;
        level = 0.0f;
        leaving = 1.0f;
        silent = 0;
        running = true;
    }
    const float step = 1.0f / (0.006f * clock.rate);
    level = std::clamp(level + (wanted ? step : -step), 0.0f, 1.0f);
    amount += (target.amount - amount) * smoothing;

    auto& current = effect();
    const bool tail = current.hasTail();
    auto wet = current.run(tail ? in * level : in, amount, clock, work);
    if (!(fx::peakOf(wet) < 8.0f)) { // también atrapa NaN: mejor un corte que un estruendo
        effect().reset();
        work.memory.clear();
        work.hall.clear();
        wet = {};
    }
    if (tail) {
        // El eco se suma: hasta la mitad del recorrido, la señal original no baja.
        const float dry = 1.0f - level * (1.0f - std::min(1.0f, 2.0f * (1.0f - mix)));
        silent = fx::peakOf(wet) < 2.0e-5f ? silent + 1 : 0;
        const bool changed = target.on && target.type != type;
        leaving = std::clamp(leaving + (changed ? -step : step), 0.0f, 1.0f);
        if (level <= 0.0f && (leaving <= 0.0f || silent > static_cast<int>(2.5f * clock.rate))) running = false;
        return in * dry + wet * (leaving * std::min(1.0f, 2.0f * mix));
    }
    if (level <= 0.0f && !wanted) running = false;
    const float blend = mix * level;
    return in * (1.0f - blend) + wet * blend;
}

StereoSample FxRack::process(StereoSample in, const fx::Clock& clock) noexcept {
    for (std::size_t u = 0; u < kFxUnits; ++u) {
        mixNow_[u] += (mix_[u] - mixNow_[u]) * smoothing_;
        for (auto& slot : slots_[u])
            if (slot->running || slot->target.on) in = slot->process(in, mixNow_[u], clock, smoothing_);
    }
    return in;
}

} // namespace vynl
