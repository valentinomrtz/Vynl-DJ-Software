#include "vynl/Engine.h"
#include "vynl/Grid.h"
#include "vynl/Loudness.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <numbers>

// Lo que se calcula de cada canción al cargarla o al corregir su rejilla.
using namespace vynl;
using Catch::Matchers::WithinAbs;

namespace {
std::unique_ptr<Track> sine(double hz, double level, double rate, double seconds) {
    auto owned = std::make_unique<Track>();
    auto& t = *owned;
    t.sampleRate = rate;
    for (int i = 0; i < static_cast<int>(seconds * rate); ++i) t.left.push_back(static_cast<float>(level * std::sin(2.0 * std::numbers::pi * hz * i / rate)));
    t.right = t.left;
    return owned;
}
}

TEST_CASE("Volumen percibido segun la norma") {
    // BS.1770: un seno de 997 Hz a tope en un solo canal mide -3,01; en los dos, 0.
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        CHECK_THAT(measureLoudness(*sine(997.0, 1.0, rate, 5.0)).lufs, WithinAbs(0.0, 0.05));
        CHECK_THAT(measureLoudness(*sine(997.0, 0.1, rate, 5.0)).lufs, WithinAbs(-20.0, 0.05));
    }
    // Los silencios no cuentan.
    const auto quiet = sine(997.0, 0.1, 48000.0, 5.0);
    auto& t = *quiet;
    t.left.resize(48000 * 20);
    t.right.resize(48000 * 20);
    CHECK_THAT(measureLoudness(t).lufs, WithinAbs(-20.0, 0.3));
    CHECK(measureLoudness(Track{}).lufs <= -70.0);
}

TEST_CASE("Ganancia automatica: iguala sin saturar") {
    CHECK_THAT(autoGain({-7.0, 1.0f}), WithinAbs(-4.0, 0.01));
    CHECK_THAT(autoGain({-15.0, 0.4f}), WithinAbs(4.0, 0.01));
    CHECK_THAT(autoGain({-15.0, 0.9f}), WithinAbs(0.915, 0.01)); // la frena el pico
    CHECK_THAT(autoGain({-15.0, 1.2f}), WithinAbs(0.0, 0.01));
    CHECK(autoGain({-70.0, 0.0f}) == 0.0f);

    Engine e(1);
    auto t = std::make_unique<Track>();
    t->left.assign(48000, 0.2f);
    t->right = t->left;
    t->sampleRate = 48000.0;
    e.load(0, std::move(t));
    e.setAutoGain(0, 6.0f);
    e.play(0);
    std::vector<float> l(9600), r(9600);
    float* out[] = {l.data(), r.data()};
    e.process(out, 2, 9600);
    CHECK(std::abs(l.back()) > 0.3f);
}

TEST_CASE("Rejilla: afina lo marcado a mano con los golpes de la cancion") {
    constexpr double rate = 44100.0;
    unsigned noise = 7;
    const auto jitter = [&] { noise = noise * 1664525u + 1013904223u; return (noise / 4294967296.0 - 0.5) * 0.004 * rate; };
    for (const double bpm : {87.3, 124.0, 128.02, 174.0}) {
        CAPTURE(bpm);
        const double period = 60.0 * rate / bpm, first = 5000.0;
        std::vector<std::int64_t> attacks;
        for (int beat = 0; beat < 500; ++beat) { // bombos y platos a contratiempo, con algún golpe suelto
            attacks.push_back(static_cast<std::int64_t>(first + beat * period + jitter()));
            if (beat % 7 == 3) attacks.push_back(static_cast<std::int64_t>(first + (beat + 0.3) * period));
            attacks.push_back(static_cast<std::int64_t>(first + (beat + 0.5) * period + jitter()));
        }
        const auto grid = fitGrid(attacks, rate, {first + 16 * period + 0.04 * rate, bpm * 1.012}, 0.03);
        REQUIRE(grid);
        CHECK_THAT(grid->bpm, WithinAbs(bpm, 0.01));
        CHECK_THAT(grid->firstBeat, WithinAbs(first + 16 * period, 0.004 * rate));
    }
    // Golpes al azar: no se inventa un tempo.
    std::vector<std::int64_t> loose;
    std::int64_t at = 0;
    for (int i = 0; i < 1000; ++i) {
        noise = noise * 1664525u + 1013904223u;
        loose.push_back(at += 5000 + static_cast<std::int64_t>(noise % 40000u));
    }
    CHECK_FALSE(fitGrid(loose, rate, {0.0, 120.0}, 0.03));
    CHECK_FALSE(fitGrid({}, rate, {0.0, 120.0}, 0.03));
}
