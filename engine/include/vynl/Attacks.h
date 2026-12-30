#pragma once
#include "vynl/Track.h"

namespace vynl {

// Busca los golpes marcados del track (bombos, cajas...). No es para el hilo de audio.
std::vector<std::int64_t> findAttacks(const Track& track);

} // namespace vynl
