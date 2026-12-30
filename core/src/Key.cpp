#include "vynl/Key.h"

namespace vynl {

namespace {
struct Wheel { int hour = 0; bool major = false; };
bool known(Key key) { return key >= 0 && key < 24; }
Wheel wheel(Key key) {
    const bool major = key < 12;
    const int relativeMajor = major ? key : (key + 3) % 12;
    return {(7 + relativeMajor * 7) % 12 + 1, major}; // do mayor = 8B; cada quinta, una hora
}
} // namespace

std::string camelot(Key key) {
    if (!known(key)) return {};
    const auto w = wheel(key);
    return std::to_string(w.hour) + (w.major ? "B" : "A");
}

bool compatible(Key a, Key b) {
    if (!known(a) || !known(b)) return false;
    const auto x = wheel(a), y = wheel(b);
    const int distance = (x.hour - y.hour + 12) % 12;
    return x.major == y.major ? distance <= 1 || distance == 11 : distance == 0;
}

} // namespace vynl
