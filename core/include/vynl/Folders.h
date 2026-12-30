#pragma once
#include <string>
#include <vector>

namespace vynl {

struct Folder {
    std::string name;
    int parent = -1;         // posición en la lista; -1 = primer nivel
    int depth = 0;
    std::vector<int> tracks; // en orden, con las de las subcarpetas
};

// Árbol de carpetas a partir de la carpeta de cada canción, dada como lista de nombres. Cada
// carpeta va seguida de las suyas, por orden alfabético. Sin nombres, la canción no va en ninguna.
std::vector<Folder> buildFolders(const std::vector<std::vector<std::string>>& paths);

} // namespace vynl
