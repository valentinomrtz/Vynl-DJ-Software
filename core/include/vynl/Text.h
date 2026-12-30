#pragma once
#include <string>
#include <string_view>

namespace vynl {

// Datos de una canción de la biblioteca. Texto en UTF-8.
struct TrackInfo {
    std::string title;
    std::string artist;
    double seconds = 0.0; // 0 = desconocida
};

// Minúsculas, sin tildes ni signos, con las palabras separadas por un espacio.
std::string simplify(std::string_view utf8);

} // namespace vynl
