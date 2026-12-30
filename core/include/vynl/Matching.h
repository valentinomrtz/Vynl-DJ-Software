#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace vynl {

// Datos de una canción, venga de un servicio o de la biblioteca local. Texto en UTF-8.
struct TrackInfo {
    std::string title;
    std::string artist;
    double seconds = 0.0; // 0 = desconocida
};

enum class MatchLevel {
    none,
    probable, // misma canción, pero quizá otra versión: conviene revisarla
    exact
};

struct Match {
    MatchLevel level = MatchLevel::none;
    int index = -1; // posición en la lista local
};

// Busca en la biblioteca local el equivalente de una canción por título, artista,
// versión y duración.
class LocalMatcher {
public:
    explicit LocalMatcher(const std::vector<TrackInfo>& library);
    Match find(const TrackInfo& wanted) const;

private:
    using Words = std::vector<std::string>; // ordenadas y sin repetir
    struct Entry {
        Words title;
        Words artist;
        Words version;
        Words everything;
        double seconds = 0.0;
    };

    static Entry analyse(const TrackInfo& info);
    static double score(const Entry& wanted, const Entry& local, MatchLevel& level);

    std::vector<Entry> entries_;
};

// Minúsculas, sin tildes ni signos, con las palabras separadas por un espacio.
std::string simplify(std::string_view utf8);

} // namespace vynl
