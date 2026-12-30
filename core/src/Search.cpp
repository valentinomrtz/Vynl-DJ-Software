#include "vynl/Search.h"
#include <algorithm>
#include <iterator>
#include <optional>
#include <sstream>

namespace vynl {

namespace {
using Words = std::vector<std::string>;

Words split(const std::string& simplified) {
    std::istringstream stream{simplified};
    return {std::istream_iterator<std::string>{stream}, {}};
}

std::string joined(const Words& words) {
    std::string result;
    for (const auto& w : words) result += w;
    return result;
}

// Letras de diferencia entre lo escrito y el principio de una palabra.
std::size_t typos(const std::string& typed, const std::string& word) {
    std::vector<std::size_t> row(word.size() + 1);
    for (std::size_t j = 0; j < row.size(); ++j) row[j] = j;
    for (std::size_t i = 1; i <= typed.size(); ++i) {
        std::size_t diagonal = row[0];
        row[0] = i;
        for (std::size_t j = 1; j <= word.size(); ++j) {
            const auto changed = diagonal + (typed[i - 1] == word[j - 1] ? 0u : 1u);
            diagonal = row[j];
            row[j] = std::min({changed, row[j] + 1, row[j - 1] + 1});
        }
    }
    return *std::min_element(row.begin(), row.end());
}

// 0: empieza así; 1: cada palabra empieza una palabra; 2: aparece por dentro.
std::optional<int> rank(const std::string& text, const std::string& query, const Words& wanted) {
    int worst = 0;
    for (const auto& w : wanted) {
        if (text.find(w) == std::string::npos) return std::nullopt;
        if (!text.starts_with(w) && text.find(' ' + w) == std::string::npos) worst = 2;
    }
    return text.starts_with(query) ? 0 : std::max(1, worst);
}

bool similar(const std::string& text, const Words& wanted) {
    const auto words = split(text);
    return std::all_of(wanted.begin(), wanted.end(), [&](const std::string& w) {
        const std::size_t allowed = w.size() >= 8 ? 2 : w.size() >= 4 ? 1 : 0;
        return std::any_of(words.begin(), words.end(), [&](const std::string& word) { return typos(w, word) <= allowed; });
    });
}
} // namespace

SearchIndex::SearchIndex(const std::vector<TrackInfo>& library, const std::vector<std::string>& folders) {
    entries_.reserve(library.size());
    for (std::size_t i = 0; i < library.size(); ++i)
        entries_.push_back({simplify(library[i].title), simplify(library[i].artist), i < folders.size() ? simplify(folders[i]) : std::string()});
}

SearchResult SearchIndex::find(std::string_view text, SearchField field) const {
    const auto query = simplify(text);
    const auto wanted = split(query);
    std::vector<std::pair<int, int>> found; // orden y posición
    SearchResult result;
    const auto visit = [&](auto&& test) {
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            const auto& e = entries_[i];
            std::optional<int> best;
            if (field != SearchField::artist) best = test(e.title);
            if (field != SearchField::title)
                if (const auto r = test(e.artist); r && (!best || *r < *best)) best = r;
            // Con palabras de las dos cosas a la vez: "daft one more".
            if (field == SearchField::any && !best)
                if (test(e.artist + ' ' + e.title)) best = 3;
            if (field == SearchField::any && !best && !e.folder.empty())
                if (test(e.artist + ' ' + e.title + ' ' + e.folder)) best = 4;
            if (best) found.emplace_back(*best, static_cast<int>(i));
        }
    };
    visit([&](const std::string& s) { return rank(s, query, wanted); });
    if (found.empty() && !wanted.empty()) {
        result.approximate = true;
        const auto compact = joined(wanted); // "acdc" y "AC/DC"
        visit([&](const std::string& s) -> std::optional<int> {
            if (compact.size() >= 4 && joined(split(s)).find(compact) != std::string::npos) return 0;
            return similar(s, wanted) ? std::optional<int>(1) : std::nullopt;
        });
    }
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& f : found) result.rows.push_back(f.second);
    return result;
}

} // namespace vynl
