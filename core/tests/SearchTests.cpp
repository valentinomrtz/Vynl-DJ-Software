#include "vynl/Search.h"
#include <catch2/catch_test_macros.hpp>

using namespace vynl;
using Rows = std::vector<int>;

static const SearchIndex library({
    {"One More Time", "Daft Punk"},            // 0
    {"Harder Better Faster", "Daft Punk"},     // 1
    {"Punk Rocker", "Teddybears"},             // 2
    {"Malamente", "ROSALÍA"},                  // 3
    {"Thunderstruck", "AC/DC"},                // 4
    {"Time", "Pachanga Boys"},                 // 5
    {"Spunky", "Otro"},                        // 6
});

TEST_CASE("Buscar por titulo, artista o ambos") {
    CHECK(library.find("").rows.size() == 7);
    CHECK(library.find("daft punk", SearchField::artist).rows == Rows{0, 1});
    CHECK(library.find("punk", SearchField::title).rows == Rows{2, 6});
    CHECK(library.find("punk", SearchField::artist).rows == Rows{0, 1});
    CHECK(library.find("rosalia").rows == Rows{3});
    CHECK(library.find("daft time").rows == Rows{0});
    CHECK(library.find("har fas").rows == Rows{1}); // palabras a medias
}

TEST_CASE("Lo mas parecido sale primero") {
    CHECK(library.find("time").rows == Rows{5, 0});
    CHECK(library.find("punk").rows == Rows{2, 0, 1, 6});
}

TEST_CASE("Con erratas propone parecidas") {
    const auto r = library.find("dafft punk");
    CHECK(r.approximate);
    CHECK(r.rows == Rows{0, 1});
    CHECK(library.find("acdc").rows == Rows{4});
    CHECK(library.find("thunderstrcuk").rows == Rows{4});
    CHECK(library.find("xyz").rows.empty());
    CHECK_FALSE(library.find("time").approximate);
}
