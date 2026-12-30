#include "vynl/Key.h"
#include "vynl/Text.h"
#include <catch2/catch_test_macros.hpp>

using namespace vynl;

TEST_CASE("Simplificar texto") {
    CHECK(simplify("  Rosalía — MALAMENTE (Cap.1) ") == "rosalia malamente cap 1");
    CHECK(simplify("Don\u2019t Stop") == "dont stop");
    CHECK(simplify("Bj\u00F6rk \u00D1u \u0141\u00F3d\u017A") == "bjork nu lodz");
    CHECK(simplify("Кино") == "Кино");
    CHECK(simplify("roto\xC3") == "roto");
    CHECK(simplify("").empty());
}

TEST_CASE("Tonalidades en la rueda de Camelot") {
    CHECK(camelot(0) == "8B");   // do mayor
    CHECK(camelot(7) == "9B");   // sol mayor
    CHECK(camelot(21) == "8A");  // la menor
    CHECK(camelot(15) == "2A");  // mi bemol menor
    CHECK(camelot(5) == "7B");   // fa mayor
    CHECK(camelot(-1).empty());
    CHECK(camelot(24).empty());
    CHECK(compatible(0, 21));
    CHECK(compatible(0, 7));
    CHECK(compatible(0, 5));
    CHECK_FALSE(compatible(0, 2));
    CHECK_FALSE(compatible(7, 21));
    CHECK_FALSE(compatible(-1, 0));
    CHECK(transpose(11, 1) == 0);
    CHECK(transpose(12, -1) == 23);
    CHECK(transpose(-1, 3) == -1);
    CHECK(matchingShift(0, 7) == 0);
    for (int a = 0; a < 24; ++a)
        for (int b = 0; b < 24; ++b) CHECK(compatible(transpose(a, matchingShift(a, b)), b));
}
