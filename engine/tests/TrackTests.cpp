#include "vynl/Engine.h"
#include "vynl/Grid.h"
#include "vynl/Loudness.h"
#include "vynl/Waveform.h"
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

TEST_CASE("La onda refleja los stems quitados") {
    // Bajo de 60 Hz en su stem y voz de 1 kHz en el suyo; de melodía, un pitido de 9 kHz.
    constexpr int frames = 48000;
    Track t;
    t.sampleRate = 48000.0;
    Stems stems;
    for (auto& s : stems.data) s.assign(2 * frames, 0);
    const auto wave = [](double hz, int i) { return static_cast<float>(0.3 * std::sin(2.0 * std::numbers::pi * hz * i / 48000.0)); };
    for (int i = 0; i < frames; ++i) {
        t.left.push_back(wave(60, i) + wave(1000, i) + wave(9000, i));
        for (const std::size_t side : {0u, 1u}) {
            stems.data[1][2 * static_cast<std::size_t>(i) + side] = static_cast<std::int16_t>(wave(60, i) / Stems::kScale);
            stems.data[2][2 * static_cast<std::size_t>(i) + side] = static_cast<std::int16_t>(wave(1000, i) / Stems::kScale);
        }
    }
    t.right = t.left;
    const auto full = analyseWaveform(t, 1024);
    const auto parts = analyseStems(stems, t.sampleRate, 1024);
    REQUIRE(parts[1].points.size() == full.points.size());
    const auto at = [&](StemLevels levels) { return mixStems(full.points[20], parts, 20, levels); };
    const auto all = at({1, 1, 1, 1}), noBass = at({1, 0, 1, 1}), noVoice = at({1, 1, 1, 0}), noMelody = at({1, 1, 0, 1});
    CHECK_THAT(all.low, WithinAbs(full.points[20].low, 0.02));
    CHECK_THAT(all.mid, WithinAbs(full.points[20].mid, 0.02));
    CHECK(noBass.low < 0.1f);
    CHECK(noBass.mid > 0.25f);
    CHECK(noVoice.mid < 0.1f);
    CHECK(noVoice.low > 0.25f);
    CHECK(noMelody.high < 0.1f);
    CHECK(noMelody.low > 0.25f);
    CHECK_THAT(at({1, 0.5f, 1, 1}).low, WithinAbs(0.5 * full.points[20].low, 0.04));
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
