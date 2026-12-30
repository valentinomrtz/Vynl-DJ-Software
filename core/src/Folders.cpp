#include "vynl/Folders.h"
#include <algorithm>
#include <map>
#include "vynl/Matching.h"

namespace vynl {

namespace {
struct Node {
    std::string name;
    std::map<std::string, Node> children; // por nombre simplificado, para ordenar sin tildes
    std::vector<int> tracks;
};

void flatten(const Node& node, int parent, int depth, std::vector<Folder>& out) {
    for (const auto& [key, child] : node.children) {
        const int index = static_cast<int>(out.size());
        out.push_back({child.name, parent, depth, child.tracks});
        flatten(child, index, depth + 1, out);
    }
}
} // namespace

std::vector<Folder> buildFolders(const std::vector<std::vector<std::string>>& paths) {
    Node root;
    for (std::size_t i = 0; i < paths.size(); ++i) {
        auto* node = &root;
        for (const auto& name : paths[i]) {
            // El nombre exacto detrás: dos carpetas parecidas no se mezclan.
            node = &node->children[simplify(name) + '\n' + name];
            node->name = name;
            node->tracks.push_back(static_cast<int>(i));
        }
    }
    std::vector<Folder> result;
    flatten(root, -1, 0, result);
    return result;
}

} // namespace vynl
