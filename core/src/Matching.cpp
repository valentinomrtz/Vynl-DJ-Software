#include "vynl/Matching.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <sstream>

namespace vynl {

namespace {
// Letras de U+00C0 a U+017F sin su tilde. Un espacio significa separador.
constexpr std::string_view kLatin =
    "aaaaaaaceeeeiiiidnooooo ouuuuypsaaaaaaaceeeeiiiidnooooo ouuuuypy" // 00C0-00FF
    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkkllllllll" // 0100-0140
    "llnnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs"; // 0141-017F
static_assert(kLatin.size() == 0x180 - 0xC0);

std::uint32_t nextCodepoint(std::string_view text, std::size_t& i) {
    const auto lead = static_cast<unsigned char>(text[i++]);
    if (lead < 0x80) return lead;
    const int extra = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : lead >= 0xC0 ? 1 : 0;
    if (extra == 0) return ' ';
    std::uint32_t code = lead & (0x3Fu >> extra);
    for (int k = 0; k < extra; ++k) {
        if (i >= text.size() || (static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) return ' ';
        code = (code << 6) | (static_cast<unsigned char>(text[i++]) & 0x3Fu);
    }
    return code;
}

std::vector<std::string> words(std::string_view text) {
    std::istringstream stream{simplify(text)};
    std::vector<std::string> result{std::istream_iterator<std::string>{stream}, {}};
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

template <std::size_t N>
void removeWords(std::vector<std::string>& from, const std::array<std::string_view, N>& unwanted) {
    std::erase_if(from, [&](const std::string& word) {
        return std::find(unwanted.begin(), unwanted.end(), word) != unwanted.end();
    });
}

int shared(const std::vector<std::string>& a, const std::vector<std::string>& b) {
    std::vector<std::string> both;
    std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(both));
    return static_cast<int>(both.size());
}

bool contains(const std::vector<std::string>& all, const std::vector<std::string>& part) {
    return std::includes(all.begin(), all.end(), part.begin(), part.end());
}

double similarity(const std::vector<std::string>& a, const std::vector<std::string>& b) {
    if (a.empty() || b.empty()) return 0.0;
    return 2.0 * shared(a, b) / static_cast<double>(a.size() + b.size());
}

bool startsWithGuest(std::string_view simplified) {
    for (const std::string_view mark : {"feat ", "ft ", "featuring ", "with ", "con "})
        if (simplified.starts_with(mark)) return true;
    return false;
}
} // namespace

std::string simplify(std::string_view utf8) {
    std::string result;
    const auto separate = [&] { if (!result.empty() && result.back() != ' ') result += ' '; };
    for (std::size_t i = 0; i < utf8.size();) {
        const auto start = i;
        const auto code = nextCodepoint(utf8, i);
        if (code < 0x80) {
            const auto c = static_cast<char>(code);
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) result += c;
            else if (c >= 'A' && c <= 'Z') result += static_cast<char>(c - 'A' + 'a');
            else if (c != '\'') separate(); // "don't" es una sola palabra
        } else if (code >= 0xC0 && code < 0x180) {
            const char plain = kLatin[code - 0xC0];
            if (plain == ' ') separate(); else result += plain;
        } else if (code == 0x2019 || (code >= 0x300 && code < 0x370)) {
            // apóstrofo tipográfico y tildes combinadas: se omiten
        } else if (code < 0xC0 || (code >= 0x2000 && code < 0x2070)) {
            separate(); // signos y espacios especiales
        } else {
            result.append(utf8.substr(start, i - start)); // otros alfabetos, tal cual
        }
    }
    if (!result.empty() && result.back() == ' ') result.pop_back();
    return result;
}

LocalMatcher::Entry LocalMatcher::analyse(const TrackInfo& info) {
    // Separa "Título (Versión) [Sello]" y "Título - Versión".
    std::string base, version, guests;
    const auto addExtra = [&](std::string_view part) {
        (startsWithGuest(simplify(part) + ' ') ? guests : version).append(part).append(" ");
    };
    std::string_view title = info.title;
    const bool artistInTitle = info.artist.empty();
    if (const auto dash = title.find(" - "); dash != std::string_view::npos && !artistInTitle) {
        addExtra(title.substr(dash + 3));
        title = title.substr(0, dash);
    }
    for (std::size_t i = 0; i < title.size();) {
        const char open = title[i];
        const auto close = open == '(' ? title.find(')', i) : open == '[' ? title.find(']', i)
                                                                          : std::string_view::npos;
        if (close != std::string_view::npos) {
            addExtra(title.substr(i + 1, close - i - 1));
            base += ' ';
            i = close + 1;
        } else {
            base += open;
            ++i;
        }
    }

    Entry entry;
    entry.seconds = info.seconds;
    entry.title = words(base);
    entry.artist = words(info.artist + ' ' + guests);
    entry.version = words(version);
    entry.everything = words(info.title + ' ' + info.artist);
    static constexpr std::array<std::string_view, 5> guestWords{"feat", "ft", "featuring", "and", "the"};
    static constexpr std::array<std::string_view, 9> neutral{
        "original", "mix", "version", "remaster", "remastered", "album", "explicit", "official", "audio"};
    removeWords(entry.title, guestWords);
    removeWords(entry.artist, guestWords);
    if (entry.title.empty()) entry.title = words(base); // títulos como "The The"
    removeWords(entry.version, neutral);
    // "Remastered 2011": el año no distingue la versión.
    std::erase_if(entry.version, [](const std::string& w) {
        return w.size() == 4 && (w.starts_with("19") || w.starts_with("20"))
            && std::all_of(w.begin(), w.end(), [](char c) { return c >= '0' && c <= '9'; });
    });
    return entry;
}

LocalMatcher::LocalMatcher(const std::vector<TrackInfo>& library) {
    entries_.reserve(library.size());
    for (const auto& info : library) entries_.push_back(analyse(info));
}

double LocalMatcher::score(const Entry& wanted, const Entry& local, MatchLevel& level) {
    level = MatchLevel::none;
    double title = 0.0;
    bool artist = false;
    bool sameVersion = wanted.version == local.version;

    if (local.artist.empty()) {
        // Archivos sin etiquetar, con el artista dentro del título.
        if (wanted.artist.empty() || !contains(local.everything, wanted.title)) return 0.0;
        title = 1.0;
        artist = shared(local.everything, wanted.artist) > 0;
        sameVersion = contains(local.everything, wanted.version) && local.version.empty() == wanted.version.empty();
    } else {
        title = similarity(wanted.title, local.title);
        // El nombre completo de alguno de los dos, o al menos la mitad de sus palabras.
        const auto smaller = std::min(wanted.artist.size(), local.artist.size());
        artist = smaller > 0 && 2 * shared(wanted.artist, local.artist) >= static_cast<int>(smaller);
    }
    if (!artist || title < 0.75) return 0.0;

    const bool known = wanted.seconds > 0.0 && local.seconds > 0.0;
    const double gap = known ? std::abs(wanted.seconds - local.seconds) : 0.0;
    const bool exact = title >= 1.0 && sameVersion && gap <= 5.0;
    level = exact ? MatchLevel::exact : MatchLevel::probable;
    return title + (sameVersion ? 0.5 : 0.0) + (known ? 0.4 * std::max(0.0, 1.0 - gap / 60.0) : 0.1);
}

Match LocalMatcher::find(const TrackInfo& wanted) const {
    const auto target = analyse(wanted);
    Match best;
    double bestScore = 0.0;
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        MatchLevel level{};
        const double value = score(target, entries_[i], level);
        if (level > best.level || (level == best.level && value > bestScore)) {
            best = {level, static_cast<int>(i)};
            bestScore = value;
        }
    }
    return best.level == MatchLevel::none ? Match{} : best;
}

} // namespace vynl
