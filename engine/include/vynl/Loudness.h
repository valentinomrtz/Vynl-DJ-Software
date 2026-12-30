#pragma once
#include "vynl/Track.h"

namespace vynl {

struct Loudness {
    double lufs = -70.0; // volumen percibido de la canción entera (ITU-R BS.1770, con sus puertas)
    float peak = 0.0f;
};

// No es para el hilo de audio.
Loudness measureLoudness(const Track& track);

// Decibelios para que la canción suene como las demás. Al subir no se pasa del pico: no satura.
float autoGain(const Loudness& loudness) noexcept;

} // namespace vynl
