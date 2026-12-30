#include "vynl/Key.h"
#include "vynl/Matching.h"
#include <catch2/catch_test_macros.hpp>

using namespace vynl;

static MatchLevel level(TrackInfo wanted, TrackInfo local) {
    return LocalMatcher({std::move(local)}).find(wanted).level;
}

TEST_CASE("Simplificar texto") {
    CHECK(simplify("  Rosalía — MALAMENTE (Cap.1) ") == "rosalia malamente cap 1");
    CHECK(simplify("Don\u2019t Stop") == "dont stop");
    CHECK(simplify("Bj\u00F6rk \u00D1u \u0141\u00F3d\u017A") == "bjork nu lodz");
    CHECK(simplify("Кино") == "Кино");
    CHECK(simplify("roto\xC3") == "roto");
    CHECK(simplify("").empty());
}

TEST_CASE("Coincidencias exactas") {
    CHECK(level({"Marea baja", "Costa Norte", 240}, {"MAREA BAJA", "costa norte", 242}) == MatchLevel::exact);
    CHECK(level({"Marea baja", "Costa Norte", 240}, {"Marea baja (Original Mix)", "Costa Norte", 240}) == MatchLevel::exact);
    CHECK(level({"Marea baja - Remastered 2011", "Costa Norte", 240}, {"Marea baja", "Costa Norte", 0}) == MatchLevel::exact);
    CHECK(level({"Relé (Vera Lux Remix)", "Polígono", 380}, {"Rele - Vera Lux Remix", "Poligono", 381}) == MatchLevel::exact);
    CHECK(level({"Relé", "Polígono, Ana", 200}, {"Relé (feat. Ana)", "Polígono", 200}) == MatchLevel::exact);
}

TEST_CASE("Archivos con el artista en el titulo") {
    CHECK(level({"BAE", "DJ HEARTSTRING", 232}, {"BAE - DJ HEARTSTRING", "", 233}) == MatchLevel::exact);
    CHECK(level({"BAE", "Otro Grupo", 232}, {"BAE - DJ HEARTSTRING", "", 233}) == MatchLevel::none);
}

TEST_CASE("Otra version no se da por buena") {
    CHECK(level({"Relé", "Polígono", 200}, {"Relé (Vera Lux Remix)", "Polígono", 200}) == MatchLevel::probable);
    CHECK(level({"Relé", "Polígono", 200}, {"Relé (Extended Mix)", "Polígono", 390}) == MatchLevel::probable);
    CHECK(level({"Relé", "Polígono", 200}, {"Relé", "Polígono", 390}) == MatchLevel::probable);
}

TEST_CASE("Canciones distintas") {
    CHECK(level({"Relé", "Polígono", 200}, {"Relé", "Costa Norte", 200}) == MatchLevel::none);
    CHECK(level({"Relé", "Polígono", 200}, {"Subsuelo", "Polígono", 200}) == MatchLevel::none);
    CHECK(level({"", "", 0}, {"Relé", "Polígono", 200}) == MatchLevel::none);
    CHECK(LocalMatcher({}).find({"Relé", "Polígono", 200}).index == -1);
}

TEST_CASE("Entre varias gana la version correcta") {
    const LocalMatcher matcher({{"Relé (Extended Mix)", "Polígono", 390},
                                {"Relé (Vera Lux Remix)", "Polígono", 380},
                                {"Relé", "Polígono", 201}});
    CHECK(matcher.find({"Relé", "Polígono", 200}).index == 2);
    CHECK(matcher.find({"Relé - Vera Lux Remix", "Polígono", 380}).index == 1);
    CHECK(matcher.find({"Relé - Extended Mix", "Polígono", 390}).level == MatchLevel::exact);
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
