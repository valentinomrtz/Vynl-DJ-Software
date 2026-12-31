#include "vynl/Attacks.h"
#include "vynl/Engine.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <string>

using namespace vynl;
using Catch::Matchers::WithinAbs;

namespace {
constexpr double kRate = 48000.0;
using Buffer = std::array<std::vector<float>, 2>;

Buffer render(Engine& e, int frames, int block = 256) {
    Buffer out{std::vector<float>(static_cast<std::size_t>(frames)), std::vector<float>(static_cast<std::size_t>(frames))};
    for (int done = 0; done < frames; done += block) {
        float* channels[] = {out[0].data() + done, out[1].data() + done};
        e.process(channels, 2, std::min(block, frames - done));
    }
    return out;
}

// Bombo, plato y bajo a 120 BPM.
std::unique_ptr<Track> beat(int seconds) {
    auto t = std::make_unique<Track>();
    t->sampleRate = kRate;
    unsigned noise = 1;
    for (int i = 0; i < seconds * 48000; ++i) {
        const double inBeat = (i % 24000) / kRate, offBeat = ((i + 12000) % 24000) / kRate;
        noise = noise * 1664525u + 1013904223u;
        const double hat = (static_cast<double>(noise) / 4294967296.0 - 0.5) * std::exp(-60.0 * offBeat);
        const double kick = std::sin(2.0 * std::numbers::pi * (50.0 * inBeat + 6.0 * (1.0 - std::exp(-30.0 * inBeat)))) * std::exp(-8.0 * inBeat);
        const double bass = 0.15 * std::sin(2.0 * std::numbers::pi * 110.0 * i / kRate);
        t->left.push_back(static_cast<float>(0.5 * kick + 0.3 * hat + bass));
        t->right.push_back(static_cast<float>(0.5 * kick + 0.2 * hat + bass));
    }
    return t;
}

std::unique_ptr<Track> tone(double hz, int frames) {
    auto t = std::make_unique<Track>();
    t->sampleRate = kRate;
    for (int i = 0; i < frames; ++i) t->left.push_back(static_cast<float>(0.4 * std::sin(2.0 * std::numbers::pi * hz * i / kRate)));
    t->right = t->left;
    return t;
}

double frequency(const std::vector<float>& x, std::size_t from) {
    double first = -1.0, last = 0.0;
    int count = 0;
    for (std::size_t i = from + 1; i < x.size(); ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
            last = static_cast<double>(i) - x[i] / (x[i] - x[i - 1]);
            if (first < 0.0) first = last; else ++count;
        }
    return count * kRate / (last - first);
}
}

TEST_CASE("El catalogo esta completo y en orden") {
    REQUIRE(fxCatalog().size() == 43);
    for (std::size_t i = 0; i < fxCatalog().size(); ++i) {
        CHECK(static_cast<std::size_t>(fxCatalog()[i].type) == i);
        CHECK(std::string(fxCatalog()[i].name).size() > 2);
    }
}

TEST_CASE("Cada efecto suena, no se desboca y deja la señal intacta al apagarse") {
    const auto start = [](Engine& e) {
        e.load(0, beat(40));
        render(e, 256);
        e.setGrid(0, 0.0, 24000.0);
        e.play(0);
        render(e, 12032);
    };
    constexpr int kOn = 3 * 48000;
    Engine dry(1);
    start(dry);
    const auto plain = render(dry, kOn + 29 * 48000);
    for (const auto& info : fxCatalog()) {
        for (const float amount : {0.0f, 0.3f, info.initial, 1.0f}) {
            CAPTURE(info.name, amount);
            Engine e(1);
            start(e);
            e.setFxAssign(0, 0, true);
            e.setFxType(0, 0, info.type);
            e.setFxAmount(0, 0, amount);
            e.setFxMix(0, 1.0f);
            e.setFxOn(0, 0, true);
            const auto wet = render(e, kOn);
            double difference = 0.0, energy = 0.0;
            bool sane = true;
            for (std::size_t i = 0; i < wet[0].size(); ++i) {
                sane = sane && std::isfinite(wet[0][i]) && std::abs(wet[0][i]) <= 1.0f;
                difference += std::abs(wet[0][i] - plain[0][i]);
                energy += wet[0][i] * wet[0][i];
            }
            CHECK(sane);
            // Puntos del mando en los que el efecto no debe hacer nada, o casi.
            const bool centred = info.type == FxType::filter || info.type == FxType::filter92;
            const bool fromZero = info.type == FxType::digitalLoFi || info.type == FxType::strrretchSlow || info.type == FxType::strrretchFast
                || info.type == FxType::beatmasher; // repite cuatro golpes de un ritmo que ya es igual en cada golpe
            if (!(centred && amount == 0.5f) && !(fromZero && amount == 0.0f))
                CHECK(difference / static_cast<double>(wet[0].size()) > 0.002);
            if (info.type != FxType::turntable) CHECK(std::sqrt(energy / static_cast<double>(wet[0].size())) > 0.004);

            // Los ecos se apagan solos; el resto se quita al momento.
            const bool tail = std::string(info.family) == fxCatalog()[0].family || info.type == FxType::granuPhase;
            const int wait = tail ? 28 * 48000 : 24000;
            e.setFxOn(0, 0, false);
            render(e, wait);
            const auto after = render(e, 4800);
            float worst = 0.0f;
            for (std::size_t i = 0; i < after[0].size(); ++i)
                worst = std::max(worst, std::abs(after[0][i] - plain[0][static_cast<std::size_t>(kOn + wait) + i]));
            CHECK(worst < 0.0005f);
        }
    }
}

TEST_CASE("Encender, apagar y cambiar efectos con todo puesto no rompe nada") {
    Engine e(2);
    e.load(0, beat(60));
    e.load(1, beat(60));
    render(e, 256);
    e.setGrid(0, 0.0, 24000.0);
    e.play(0);
    e.play(1); // sin rejilla
    for (int unit = 0; unit < kFxUnits; ++unit)
        for (int deck = 0; deck < 2; ++deck) e.setFxAssign(unit, deck, true);
    unsigned random = 7;
    for (int i = 0; i < 1500; ++i) {
        random = random * 1664525u + 1013904223u;
        const int unit = static_cast<int>(random >> 8) % 2, slot = static_cast<int>(random >> 12) % 3;
        e.setFxType(unit, slot, static_cast<FxType>((random >> 16) % 43u));
        e.setFxOn(unit, slot, (random >> 24) % 4u != 0u);
        e.setFxAmount(unit, slot, static_cast<float>((random >> 5) % 100u) / 99.0f);
        e.setFxMix(unit, static_cast<float>((random >> 9) % 100u) / 99.0f);
        if (i % 50 == 0) e.seek(0, (random >> 4) % 2000000u);
        const auto out = render(e, 1500, 128);
        for (const float x : out[0]) REQUIRE((std::isfinite(x) && std::abs(x) <= 1.0f));
    }
}

TEST_CASE("Encender un efecto o cambiarlo por otro no da chasquidos") {
    const auto steepest = [](const Buffer& x) {
        float worst = 0.0f;
        for (std::size_t i = 1; i < x[0].size(); ++i) worst = std::max(worst, std::abs(x[0][i] - x[0][i - 1]));
        return worst;
    };
    for (const auto& info : fxCatalog())
        for (const float amount : {0.2f, 0.5f, 0.9f}) {
            CAPTURE(info.name, amount);
            Engine e(1);
            e.load(0, tone(110.0, 480000));
            render(e, 128);
            e.setGrid(0, 0.0, 24000.0);
            e.setFxAssign(0, 0, true);
            e.setFxType(0, 0, info.type);
            e.setFxAmount(0, 0, amount);
            e.setFxMix(0, 1.0f);
            e.play(0);
            render(e, 24109); // con la onda en lo más alto: ahí un corte es un golpe
            e.setFxOn(0, 0, true);
            const float starting = steepest(render(e, 4800)), running = steepest(render(e, 96000));
            const float allowed = std::max(0.03f, 1.6f * running); // los hay que raspan de por sí
            CHECK(starting < allowed);
            // Con el eco todavía sonando.
            e.setFxType(0, 0, info.type == FxType::filter ? FxType::peakFilter : FxType::filter);
            CHECK(steepest(render(e, 1200)) < allowed);
            e.setFxOn(0, 0, false);
            CHECK(steepest(render(e, 1200)) < allowed);
        }
}

TEST_CASE("El delay repite al tempo y sigue al cerrar el fader") {
    Engine e(1);
    auto t = std::make_unique<Track>();
    t->sampleRate = kRate;
    t->left.assign(480000, 0.0f);
    for (std::size_t i = 0; i < 40; ++i) t->left[1000 + i] = 0.8f;
    t->right = t->left;
    e.load(0, std::move(t));
    render(e, 256);
    e.setGrid(0, 0.0, 24000.0);
    e.setFxAssign(1, 0, true);
    e.setFxType(1, 2, FxType::delay);
    e.setFxAmount(1, 2, 0.4f); // medio golpe
    e.setFxOn(1, 2, true);
    e.play(0);
    render(e, 2000);
    e.setVolume(0, 0.0f);
    const auto out = render(e, 40000);
    const auto peak = std::max_element(out[0].begin(), out[0].end());
    CHECK(*peak > 0.3f);
    CHECK(std::abs((peak - out[0].begin()) - (1000 + 12000 - 2000)) < 60);
}

TEST_CASE("Con el tono bloqueado cambia la velocidad y no el tono") {
    for (const double tempo : {0.9, 0.97, 1.04, 1.1}) {
        CAPTURE(tempo);
        Engine e(1);
        e.load(0, tone(440.0, 480000));
        e.setTempo(0, tempo);
        e.setKeyLock(0, true);
        render(e, 9600);
        e.play(0);
        const auto out = render(e, 192000);
        CHECK_THAT(frequency(out[0], 4800), WithinAbs(440.0, 1.0));
        CHECK_THAT(e.readDeck(0).position, WithinAbs(192000.0 * tempo, 2.0));
        float step = 0.0f, low = 1.0f;
        for (std::size_t i = 4801; i < out[0].size(); ++i) step = std::max(step, std::abs(out[0][i] - out[0][i - 1]));
        for (std::size_t i = 4800; i + 200 < out[0].size(); i += 100)
            low = std::min(low, *std::max_element(out[0].begin() + static_cast<std::ptrdiff_t>(i), out[0].begin() + static_cast<std::ptrdiff_t>(i + 200)));
        CHECK(step < 0.05f); // sin chasquidos
        CHECK(low > 0.36f);  // sin huecos: el seno mide 0,4
        // Sin bloqueo, el tono sigue al tempo.
        e.setKeyLock(0, false);
        CHECK_THAT(frequency(render(e, 48000)[0], 4800), WithinAbs(440.0 * tempo, 1.0));
    }
}

TEST_CASE("Cambiar el tono no cambia el tempo") {
    for (const int semitones : {-6, -3, -1, 1, 2, 4, 6})
        for (const bool lock : {false, true}) {
            CAPTURE(semitones, lock);
            const double tempo = 1.03;
            Engine e(1);
            e.load(0, tone(440.0, 480000));
            e.setTempo(0, tempo);
            e.setKeyLock(0, lock);
            e.setKeyShift(0, semitones);
            render(e, 9600);
            e.play(0);
            const auto out = render(e, 192000);
            const double wanted = 440.0 * std::exp2(semitones / 12.0) * (lock ? 1.0 : tempo);
            CHECK_THAT(frequency(out[0], 4800), WithinAbs(wanted, 0.004 * wanted)); // menos de 7 centésimas de semitono
            CHECK_THAT(e.readDeck(0).position, WithinAbs(192000.0 * tempo, 2.0));
            float step = 0.0f, low = 1.0f;
            for (std::size_t i = 4801; i < out[0].size(); ++i) step = std::max(step, std::abs(out[0][i] - out[0][i - 1]));
            for (std::size_t i = 4800; i + 200 < out[0].size(); i += 100)
                low = std::min(low, *std::max_element(out[0].begin() + static_cast<std::ptrdiff_t>(i), out[0].begin() + static_cast<std::ptrdiff_t>(i + 200)));
            CHECK(step < 0.06f);
            CHECK(low > 0.3f);
            // Cambiarlo sonando no da chasquidos, y al volver a 0 queda como estaba.
            e.setKeyShift(0, 0);
            const auto back = render(e, 48000);
            for (std::size_t i = 1; i < back[0].size(); ++i) step = std::max(step, std::abs(back[0][i] - back[0][i - 1]));
            CHECK(step < 0.06f);
            CHECK_THAT(frequency(back[0], 9600), WithinAbs(lock ? 440.0 : 440.0 * tempo, 1.0));
        }
}

TEST_CASE("Con el tono bloqueado los golpes caen en su sitio y suenan una vez") {
    auto t = beat(40);
    t->attacks = findAttacks(*t);
    CHECK(t->attacks.size() >= 79); // 80 golpes en 40 s
    // Golpes esperados: bombo cada 24000 y plato a contratiempo.
    for (const auto a : t->attacks) {
        const auto off = a % 12000;
        CHECK(std::min(off, 12000 - off) < 300);
    }
    Engine e(1);
    e.load(0, std::move(t));
    e.setTempo(0, 1.06);
    e.setKeyLock(0, true);
    render(e, 9600);
    e.play(0);
    const auto out = render(e, 480000);
    // Primer instante en que cada plato supera un umbral en agudos.
    const double spacing = 24000.0 / 1.06;
    double worst = 0.0;
    int found = 0;
    for (int n = 1; n < 20; ++n) {
        const double expected = (n + 0.5) * spacing;
        const auto from = static_cast<std::size_t>(expected - 1200.0);
        for (std::size_t i = from; i < from + 2400; ++i) {
            const float bright = out[0][i] - 2.0f * out[0][i - 1] + out[0][i - 2];
            if (std::abs(bright) < 0.09f) continue;
            worst = std::max(worst, std::abs(static_cast<double>(i) - expected));
            ++found;
            break;
        }
    }
    CHECK(found == 19);
    CHECK(worst < 0.002 * kRate); // menos de 2 ms
}

TEST_CASE("La grabacion recibe el master aunque la salida vaya dividida") {
    Engine e(1);
    e.load(0, tone(200.0, 48000));
    e.setTwoChannelMode(TwoChannelMode::splitCue);
    e.setMasterGain(0.5f);
    e.play(0);
    std::vector<float> a(9600), b(9600), left(9600), right(9600);
    float* out[] = {a.data(), b.data()};
    float* tap[] = {left.data(), right.data()};
    e.process(out, 2, 9600, tap);
    CHECK_THAT(*std::max_element(left.begin() + 4800, left.end()), WithinAbs(0.2, 0.005));
    CHECK(left == right);
    e.process(nullptr, 0, 64, tap);
}

TEST_CASE("Coste del bloqueo de tono", "[.coste]") {
    for (const bool lock : {false, true}) {
        Engine e(2);
        for (int d = 0; d < 2; ++d) {
            auto t = beat(20);
            t->attacks = findAttacks(*t);
            e.load(d, std::move(t));
            e.setTempo(d, 1.06);
            e.setKeyLock(d, lock);
            e.play(d);
        }
        render(e, 4800);
        std::vector<double> blocks;
        for (int i = 0; i < 3750; ++i) {
            const auto start = std::chrono::steady_clock::now();
            render(e, 128, 128);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            blocks.push_back(100.0 * s / (128.0 / kRate));
        }
        std::sort(blocks.begin(), blocks.end());
        WARN((lock ? "con" : "sin") << " bloqueo, dos decks, por bloque: mitad " << blocks[1875] << " %, 1 de cada 100 " << blocks[3712] << " %, los tres peores " << blocks[3747] << ", " << blocks[3748] << ", " << blocks[3749] << " %");
    }
}

TEST_CASE("Coste de cada efecto", "[.coste]") {
    for (const auto& info : fxCatalog()) {
        Engine e(1);
        e.load(0, beat(12));
        e.setFxAssign(0, 0, true);
        e.setFxType(0, 0, info.type);
        e.setFxAmount(0, 0, info.initial);
        e.setFxOn(0, 0, true);
        e.play(0);
        render(e, 4800);
        const auto start = std::chrono::steady_clock::now();
        render(e, 480000, 128);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        WARN(info.name << ": " << 10.0 * seconds << " %");
    }
}

TEST_CASE("Con los stems otra vez enteros suena el original exacto") {
    Engine touched(1), untouched(1);
    for (auto* e : {&touched, &untouched}) {
        auto t = tone(330.0, 240000);
        auto stems = std::make_unique<Stems>();
        for (auto& s : stems->data)
            for (int i = 0; i < 2 * 240000; ++i) s.push_back(static_cast<std::int16_t>(i % 700));
        REQUIRE(t->attach(std::move(stems)));
        e->load(0, std::move(t));
        e->play(0);
    }
    touched.setStemLevel(0, Stem::drums, 0.0f);
    render(touched, 24000);
    touched.setStemLevel(0, Stem::drums, 1.0f);
    render(touched, 48000);
    render(untouched, 72000);
    CHECK(render(touched, 4800) == render(untouched, 4800));
}

TEST_CASE("Los stems se quitan y se ponen sin tocar el original") {
    // Cada stem, un tono distinto; la melodía es lo que sobra.
    constexpr int frames = 96000;
    const std::array<double, 4> hz{100.0, 200.0, 400.0, 800.0};
    const auto wave = [&](std::size_t s, int i) { return 0.2 * std::sin(2.0 * std::numbers::pi * hz[s] * i / kRate); };
    auto t = std::make_unique<Track>();
    t->sampleRate = kRate;
    auto stems = std::make_unique<Stems>();
    for (int i = 0; i < frames; ++i) {
        t->left.push_back(static_cast<float>(wave(0, i) + wave(1, i) + wave(2, i) + wave(3, i)));
        const std::array<std::size_t, 3> stored{0, 1, 3};
        for (std::size_t k = 0; k < 3; ++k)
            for (int side = 0; side < 2; ++side)
                stems->data[k].push_back(static_cast<std::int16_t>(std::lround(wave(stored[k], i) / Stems::kScale)));
    }
    t->right = t->left;
    Engine e(1);
    e.load(0, std::move(t));
    render(e, 256);
    const void* id = e.readDeck(0).track;
    e.play(0);
    const auto level = [&](double f) {
        const auto out = render(e, 9600);
        double re = 0.0, im = 0.0;
        for (std::size_t i = 4800; i < 9600; ++i) {
            const double a = 2.0 * std::numbers::pi * f * static_cast<double>(i) / kRate;
            re += out[0][i] * std::cos(a);
            im += out[0][i] * std::sin(a);
        }
        return 2.0 * std::hypot(re, im) / 4800.0;
    };
    e.setStemLevel(0, Stem::vocals, 0.0f);
    CHECK_THAT(level(800.0), WithinAbs(0.2, 0.002)); // aún no hay stems
    auto wrong = std::make_unique<Stems>();
    CHECK_FALSE(e.attachStems(id, std::move(wrong)));
    REQUIRE(e.attachStems(id, std::move(stems)));
    e.seek(0, 0.0);
    CHECK(level(800.0) < 0.001);
    CHECK_THAT(level(400.0), WithinAbs(0.2, 0.002));
    e.seek(0, 0.0);
    e.setStemLevel(0, Stem::vocals, 1.0f);
    e.setStemLevel(0, Stem::melody, 0.0f);
    e.setStemLevel(0, Stem::drums, 0.5f);
    CHECK(level(400.0) < 0.001);
    CHECK_THAT(level(100.0), WithinAbs(0.1, 0.002));
    CHECK_THAT(level(800.0), WithinAbs(0.2, 0.002));
}
