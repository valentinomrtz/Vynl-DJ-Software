#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "vynl/Matching.h"

namespace vynl {

enum class SearchField { any, title, artist };

struct SearchResult {
    std::vector<int> rows;    // posiciones en la biblioteca, lo más parecido primero
    bool approximate = false; // no había nada exacto: son nombres parecidos
};

// Buscador de la biblioteca, sin distinguir mayúsculas, tildes ni signos.
class SearchIndex {
public:
    // folders: nombre de la carpeta de cada canción, opcional. Solo cuenta al buscar en todo.
    explicit SearchIndex(const std::vector<TrackInfo>& library, const std::vector<std::string>& folders = {});
    // Todas las palabras tienen que aparecer, aunque sea a medias. Sin texto, devuelve todo.
    SearchResult find(std::string_view text, SearchField field = SearchField::any) const;

private:
    struct Entry {
        std::string title, artist, folder;
    };
    std::vector<Entry> entries_;
};

} // namespace vynl
