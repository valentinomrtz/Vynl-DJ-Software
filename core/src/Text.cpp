#include "vynl/Text.h"
#include <cstdint>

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

} // namespace vynl
