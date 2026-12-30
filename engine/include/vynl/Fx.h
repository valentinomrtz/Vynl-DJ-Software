#pragma once
#include <span>

namespace vynl {

// Efectos con el nombre y el comportamiento general de los de Traktor, con algoritmos propios.
enum class FxType {
    delay, delayT3, tapeDelay, rampDelay, reverb, reverbT3, iceverb,
    flanger, flangerPulse, flangerFlux, phaser, phaserPulse, phaserFlux,
    filter, filterLfo, filterPulse, filter92, filter92Lfo, filter92Pulse, peakFilter, formantFilter,
    gater, beatmasher, beatSlicer, reverseGrain, bouncer, autoBouncer, transposeStretch, turntable,
    ringModulator, digitalLoFi, mulhollandDrive,
    wormHole, laserSlicer, granuPhase, bassOMatic, polarWind, eventHorizon, zzzurp, flightTest,
    strrretchSlow, strrretchFast, darkMatter,
    count
};

struct FxInfo {
    FxType type;
    const char* name;
    const char* knob;    // qué cambia el mando
    const char* family;
    float initial;       // valor inicial del mando, de 0 a 1
};
std::span<const FxInfo> fxCatalog(); // en el orden de FxType

constexpr int kFxUnits = 2;
constexpr int kFxSlots = 3;

} // namespace vynl
