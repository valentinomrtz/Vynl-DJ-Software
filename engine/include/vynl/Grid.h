#pragma once
#include <cstdint>
#include <optional>
#include <vector>

namespace vynl {

struct Grid {
    double firstBeat = 0.0; // en frames
    double bpm = 0.0;
};

// Afina una rejilla aproximada con los golpes de la canción (véase Attacks.h). Busca el tempo a
// no más de tolerance (0,03 = 3 %) y conserva el golpe marcado. Vacío si la canción no lleva un
// tempo fijo. No es para el hilo de audio.
std::optional<Grid> fitGrid(const std::vector<std::int64_t>& attacks, double sampleRate, Grid guess, double tolerance);

} // namespace vynl
