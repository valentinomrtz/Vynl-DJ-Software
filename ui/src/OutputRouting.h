#pragma once
#include <algorithm>
#include <optional>

namespace routing {

inline constexpr int kWantedOutputs = 4; // máster 1-2 y auriculares 3-4

// Canales que la salida tiene de verdad. En modo compartido, Windows acepta cualquier
// número y lo mezcla: pedir 4 en una tarjeta estéreo colaría la preescucha en el máster.
constexpr int physicalOutputs(int offered, std::optional<int> native, bool exclusive) {
    if (exclusive || !native.has_value()) return offered;
    return std::min(offered, *native);
}

// Con un dispositivo nuevo se abren todos los canales útiles; con el mismo se respeta
// la selección manual, salvo que pase de los canales reales.
constexpr int outputsToOpen(int active, int physical, bool newDevice) {
    const int useful = std::clamp(physical, 1, kWantedOutputs);
    return newDevice || active > useful ? useful : active;
}

} // namespace routing
