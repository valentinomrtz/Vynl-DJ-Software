#pragma once
#include <string>

namespace vynl {

// Tonalidad: 0-11 mayores de do a si, 12-23 menores de do a si (la numeración de Traktor).
// Cualquier otro valor significa desconocida.
using Key = int;
constexpr Key kUnknownKey = -1;

std::string camelot(Key key);       // "8A"; vacío si no se conoce
bool compatible(Key a, Key b);      // misma, vecina o relativa en la rueda de Camelot

} // namespace vynl
