#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace vynl {

enum class Stem { drums, bass, melody, vocals };
constexpr int kStems = 4;

// Batería, bajo y voz por separado, con los mismos frames que su track. La melodía no se guarda:
// es lo que queda al quitarlas, así que los cuatro juntos dan siempre el original exacto.
struct Stems {
    static constexpr float kScale = 2.0f / 32767.0f; // 6 dB de margen
    std::array<std::vector<std::int16_t>, 3> data;   // drums, bass, vocals; izquierda y derecha alternas
};

using StemLevels = std::array<float, kStems>; // en el orden de Stem

} // namespace vynl
