#pragma once
#include "FxTools.h"
#include "vynl/Fx.h"
#include <memory>

namespace vynl {

struct FxSlotSettings {
    FxType type = FxType::delay;
    bool on = false;
    float amount = 0.5f;
};
struct FxUnitSettings {
    std::array<FxSlotSettings, kFxSlots> slots;
    float mix = 0.5f;
};

namespace fx {
struct Workspace {
    Memory memory;
    Hall hall;
};

class Effect {
public:
    virtual ~Effect() = default;
    virtual void reset() noexcept = 0;
    virtual StereoSample run(StereoSample in, float amount, const Clock& clock, Workspace& work) noexcept = 0;
    virtual bool hasTail() const noexcept { return false; } // ecos: al apagarlos se dejan terminar
};
std::unique_ptr<Effect> makeEffect(FxType type);
} // namespace fx

// Los efectos de un deck: dos unidades de tres efectos en cadena. Solo hilo de audio, salvo prepare().
class FxRack {
public:
    FxRack();
    ~FxRack();
    void prepare(double sampleRate);
    // Antes de cada bloque. Una unidad sin asignar al deck llega con todo apagado.
    void configure(int unit, const FxUnitSettings& settings) noexcept;
    bool idle() const noexcept;
    StereoSample process(StereoSample in, const fx::Clock& clock) noexcept;

private:
    struct Slot;
    std::array<std::array<std::unique_ptr<Slot>, kFxSlots>, kFxUnits> slots_;
    std::array<float, kFxUnits> mix_{}, mixNow_{};
    float smoothing_ = 0.005f;
};

} // namespace vynl
