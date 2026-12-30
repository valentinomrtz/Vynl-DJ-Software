#pragma once
#include "vynl/Track.h"
#include <vector>

namespace vynl {

struct WavePoint {
    float min = 0.0f;
    float max = 0.0f;
    // Pico de cada banda, para colorear la onda.
    float low = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
};

// Resumen de picos: un punto por cada framesPerPoint frames. No es para el hilo de audio.
struct Waveform {
    int framesPerPoint = 0;
    std::vector<WavePoint> points;
    // Pico habitual de cada banda (percentil 98): permite dibujar las tres con buen tamaño.
    float lowPeak = 0.0f, midPeak = 0.0f, highPeak = 0.0f;
};

Waveform analyseWaveform(const Track& track, int framesPerPoint);

} // namespace vynl
