#include "vynl/Engine.h"
#include "vynl/Waveform.h"
#include "../../ui/src/OutputRouting.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <new>
#include <numbers>
#include <thread>

// Cuenta las peticiones de memoria hechas mientras process() está en marcha.
namespace {
thread_local bool audioSection = false;
std::atomic<int> audioAllocations{0};
void note() noexcept { if (audioSection) ++audioAllocations; }
}
void* operator new(std::size_t size) {
    note();
    if (void* p = std::malloc(size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { note(); std::free(p); }
void operator delete(void* p, std::size_t) noexcept { note(); std::free(p); }

using namespace vynl;
using Catch::Matchers::WithinAbs;

namespace {
constexpr double kRate = 48000.0;

std::unique_ptr<const Track> constant(float value, int frames, double rate = kRate) {
    auto t = std::make_unique<Track>();
    t->left.assign(static_cast<std::size_t>(frames), value);
    t->right = t->left;
    t->sampleRate = rate;
    return t;
}

std::unique_ptr<const Track> sine(double hz, int frames, double rate = kRate) {
    auto t = std::make_unique<Track>();
    for (int i = 0; i < frames; ++i)
        t->left.push_back(static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * hz * i / rate)));
    t->right = t->left;
    t->sampleRate = rate;
    return t;
}

struct Output {
    std::array<std::vector<float>, 4> data;
    float last(int channel) const { return data[static_cast<std::size_t>(channel)].back(); }
};

Output run(Engine& engine, int frames, int channels = 4, int block = 128) {
    Output out;
    for (auto& d : out.data) d.assign(static_cast<std::size_t>(frames), -9.0f);
    for (int done = 0; done < frames; done += block) {
        std::array<float*, 4> pointers{};
        for (std::size_t c = 0; c < 4; ++c) pointers[c] = out.data[c].data() + done;
        audioSection = true;
        engine.process(pointers.data(), channels, std::min(block, frames - done));
        audioSection = false;
    }
    return out;
}

float biggestStep(const std::vector<float>& x) {
    float biggest = 0.0f;
    for (std::size_t i = 1; i < x.size(); ++i) biggest = std::max(biggest, std::abs(x[i] - x[i - 1]));
    return biggest;
}
}

TEST_CASE("Sin track hay silencio y play no arranca") {
    Engine e(2);
    e.play(0);
    const auto out = run(e, 512);
    for (const auto& c : out.data)
        CHECK(std::all_of(c.begin(), c.end(), [](float x) { return x == 0.0f; }));
    CHECK_FALSE(e.readDeck(0).playing);
}

TEST_CASE("Play suena por el master y pausa conserva la posicion") {
    Engine e(2);
    REQUIRE(e.load(0, constant(0.5f, 48000)));
    e.play(0);
    CHECK_THAT(run(e, 4800).last(0), WithinAbs(0.5, 1e-4));
    CHECK_THAT(e.readDeck(0).position, WithinAbs(4800.0, 1e-6));
    e.pause(0);
    CHECK(run(e, 4800).last(0) == 0.0f);
    CHECK_THAT(e.readDeck(0).position, WithinAbs(4800.0, 1e-6));
}

TEST_CASE("El tempo y la frecuencia del archivo fijan la velocidad") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.1f, 200000, 44100.0)));
    e.play(0);
    run(e, 48000);
    CHECK_THAT(e.readDeck(0).position, WithinAbs(44100.0, 0.01));

    e.setTempo(0, 1.08);
    run(e, 9600); // deja asentar el suavizado
    const double before = e.readDeck(0).position;
    run(e, 48000);
    CHECK_THAT(e.readDeck(0).position - before, WithinAbs(44100.0 * 1.08, 0.5));
}

TEST_CASE("Cue: marca, preescucha mantenida y vuelta") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 96000)));
    e.seek(0, 1000.0);
    e.cuePress(0);
    e.cueRelease(0);
    run(e, 128);
    CHECK(e.readDeck(0).cuePoint == 1000.0);
    CHECK_FALSE(e.readDeck(0).playing);

    e.cuePress(0);
    run(e, 1280);
    CHECK(e.readDeck(0).playing);
    e.cueRelease(0);
    run(e, 128);
    CHECK_FALSE(e.readDeck(0).playing);
    CHECK(e.readDeck(0).position == 1000.0);

    SECTION("play con el cue mantenido sigue sonando al soltar") {
        e.cuePress(0);
        run(e, 128);
        e.play(0);
        e.cueRelease(0);
        run(e, 128);
        CHECK(e.readDeck(0).playing);
    }
    SECTION("cue mientras suena vuelve al punto y para") {
        e.play(0);
        run(e, 5000);
        e.cuePress(0);
        run(e, 128);
        CHECK_FALSE(e.readDeck(0).playing);
        CHECK(e.readDeck(0).position == 1000.0);
    }
}

TEST_CASE("El PFL sale por 3-4 antes del fader y no toca el master") {
    Engine e(2);
    REQUIRE(e.load(0, constant(0.5f, 96000)));
    e.setVolume(0, 0.0f);
    e.setPfl(0, true);
    e.play(0);
    auto out = run(e, 9600);
    CHECK_THAT(out.last(0), WithinAbs(0.0, 1e-4));
    CHECK_THAT(out.last(2), WithinAbs(0.5, 1e-4));
    CHECK_THAT(out.last(3), WithinAbs(0.5, 1e-4));

    e.setPfl(0, false);
    CHECK_THAT(run(e, 9600).last(2), WithinAbs(0.0, 1e-4));

    e.setTwoChannelMode(TwoChannelMode::splitCue);
    e.setPfl(0, true);
    out = run(e, 9600, 2);
    CHECK_THAT(out.last(0), WithinAbs(0.0, 1e-4));
    CHECK_THAT(out.last(1), WithinAbs(0.5, 1e-4));
}

TEST_CASE("Play, pausa y saltos no producen chasquidos") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.8f, 480000)));
    e.play(0);
    float step = biggestStep(run(e, 960).data[0]);
    e.seek(0, 100000.0);
    step = std::max(step, biggestStep(run(e, 960).data[0]));
    e.pause(0);
    step = std::max(step, biggestStep(run(e, 960).data[0]));
    CHECK(step < 0.02f);
}

TEST_CASE("La interpolacion conserva un seno al cambiar el tempo") {
    Engine e(1);
    REQUIRE(e.load(0, sine(440.0, 200000)));
    e.setTempo(0, 1.05);
    run(e, 48000);
    e.play(0);
    const auto out = run(e, 48000).data[0];
    const double w = 2.0 * std::numbers::pi * 440.0 * 1.05 / kRate;
    double error = 0.0;
    for (std::size_t i = 1000; i < out.size(); ++i)
        error = std::max(error, std::abs(out[i] - 0.5 * std::sin(w * static_cast<double>(i))));
    CHECK(error < 1e-3);
}

TEST_CASE("El final del track para el deck") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 1000)));
    e.play(0);
    run(e, 2000);
    CHECK_FALSE(e.readDeck(0).playing);
    CHECK(e.readDeck(0).position == 1000.0);
}

TEST_CASE("La salida nunca pasa de 0 dBFS") {
    Engine e(4);
    for (int d = 0; d < 4; ++d) {
        REQUIRE(e.load(d, constant(0.9f, 48000)));
        e.play(d);
    }
    const auto out = run(e, 9600).data[0];
    CHECK(*std::max_element(out.begin(), out.end()) == 1.0f);
}

TEST_CASE("Entradas no validas se rechazan") {
    Engine e(1);
    CHECK_FALSE(e.load(0, nullptr));
    CHECK_FALSE(e.load(0, std::make_unique<Track>()));
    CHECK_FALSE(e.load(5, constant(0.5f, 10)));
    CHECK(e.tracksAlive() == 0);
    CHECK_FALSE(e.play(-1));
    CHECK_FALSE(e.seek(0, std::numeric_limits<double>::quiet_NaN()));
    REQUIRE(e.load(0, constant(0.5f, 48000)));
    e.setTempo(0, std::numeric_limits<double>::quiet_NaN());
    e.setVolume(0, std::numeric_limits<float>::infinity());
    e.play(0);
    CHECK_THAT(run(e, 4800).last(0), WithinAbs(0.5, 1e-4));
}

TEST_CASE("El hilo de audio no pide ni libera memoria y los tracks se recuperan") {
    Engine e(2);
    audioAllocations = 0;
    for (int i = 0; i < 200; ++i) {
        // La carga llega con las colas del track anterior todavía sonando.
        e.pause(i % 2);
        REQUIRE(e.load(i % 2, constant(0.5f, 48000)));
        e.play(i % 2);
        e.seek(i % 2, 500.0);
        run(e, 1024);
    }
    CHECK(audioAllocations == 0);
    e.collect();
    CHECK(e.tracksAlive() == 2);
}

TEST_CASE("Con el audio parado las cargas tienen limite") {
    Engine e(1);
    int accepted = 0;
    while (accepted < 100 && e.load(0, constant(0.1f, 8))) ++accepted;
    CHECK(accepted == 32);
    run(e, 1024);
    e.collect();
    CHECK(e.tracksAlive() == 1);
}

TEST_CASE("Control y audio en hilos distintos") {
    Engine e(2);
    std::atomic<bool> stop{false};
    std::atomic<bool> bad{false};
    std::thread audio([&] {
        std::array<std::array<float, 64>, 4> buffer{};
        std::array<float*, 4> p{buffer[0].data(), buffer[1].data(), buffer[2].data(), buffer[3].data()};
        while (!stop) {
            e.process(p.data(), 4, 64);
            for (float x : buffer[0]) if (!(std::abs(x) <= 1.0f)) bad = true;
        }
    });
    for (int i = 0; i < 2000; ++i) {
        e.pause(i % 2);
        e.load(i % 2, constant(0.5f, 4096));
        e.play(i % 2);
        e.setTempo(i % 2, 0.9 + 0.001 * (i % 100));
        e.collect();
        if (i % 16 == 0) std::this_thread::yield();
    }
    stop = true;
    audio.join();
    CHECK_FALSE(bad);
}

TEST_CASE("Play con el cue mantenido deja sonando, con la orden que usa la interfaz") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 96000)));
    e.cuePress(0);
    run(e, 128);
    e.togglePlay(0);
    e.cueRelease(0);
    run(e, 128);
    CHECK(e.readDeck(0).playing);
    e.togglePlay(0);
    run(e, 128);
    CHECK_FALSE(e.readDeck(0).playing);
    e.togglePlay(0);
    run(e, 128);
    CHECK(e.readDeck(0).playing);
}

TEST_CASE("Cue tras el final vuelve al punto sin moverlo") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 10000)));
    e.seek(0, 1000.0);
    e.cuePress(0);
    e.cueRelease(0);
    SECTION("tras reproducir hasta el final") {
        e.play(0);
        run(e, 12000);
        CHECK(e.readDeck(0).position == 10000.0);
        e.cuePress(0);
        e.cueRelease(0);
    }
    SECTION("si acaba con el cue mantenido, al soltar vuelve") {
        e.cuePress(0);
        run(e, 12000);
        e.cueRelease(0);
    }
    run(e, 128);
    CHECK(e.readDeck(0).cuePoint == 1000.0);
    CHECK(e.readDeck(0).position == 1000.0);
    e.play(0);
    run(e, 128);
    CHECK(e.readDeck(0).playing);
}

TEST_CASE("No se puede cargar sobre un deck que suena, ni en el mismo bloque") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 96000)));
    run(e, 128);
    const auto* original = e.readDeck(0).track;
    REQUIRE(original != nullptr);
    e.play(0);
    REQUIRE(e.load(0, constant(0.1f, 96000)));
    CHECK_THAT(run(e, 4800).last(0), WithinAbs(0.5, 1e-4));
    CHECK(e.readDeck(0).track == original);
    CHECK(e.readDeck(0).rejectedLoads == 1);
    e.collect();
    CHECK(e.tracksAlive() == 1);
}

TEST_CASE("Varias cargas seguidas no liberan un track que aun se funde") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 96000)));
    e.play(0);
    run(e, 960);
    e.pause(0);
    for (int i = 0; i < 5; ++i) REQUIRE(e.load(0, constant(0.1f, 96000)));
    run(e, 16, 4, 16); // más corto que el fundido
    e.collect();
    CHECK(e.tracksAlive() == 2);
    run(e, 960);
    e.collect();
    CHECK(e.tracksAlive() == 1);
}

TEST_CASE("El final del track se funde") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.8f, 5000)));
    e.play(0);
    CHECK(biggestStep(run(e, 9600).data[0]) < 0.02f);
}

TEST_CASE("Un bloque de cero frames aplica ordenes sin avanzar") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 5000)));
    e.seek(0, 100.0);
    e.process(nullptr, 0, 0);
    CHECK(e.readDeck(0).position == 100.0);
}

TEST_CASE("Cambiar la frecuencia de salida conserva la velocidad") {
    Engine e(1);
    REQUIRE(e.load(0, constant(0.5f, 200000)));
    e.play(0);
    run(e, 4800);
    e.prepare(96000.0);
    const double before = e.readDeck(0).position;
    run(e, 96000);
    CHECK_THAT(e.readDeck(0).position - before, WithinAbs(48000.0, 0.01));
}

TEST_CASE("Salidas de 1, 2, 3 y 6 canales y punteros nulos") {
    for (int channels : {1, 2, 3, 6}) {
        Engine e(1);
        REQUIRE(e.load(0, constant(0.5f, 48000)));
        e.setPfl(0, true);
        e.play(0);
        std::vector<std::vector<float>> data(6, std::vector<float>(4800, -9.0f));
        std::array<float*, 6> out{};
        for (std::size_t c = 0; c < 6; ++c) out[c] = data[c].data();
        out[0] = nullptr;
        e.process(out.data(), channels, 4800);
        CHECK(data[0].back() == -9.0f);
        for (std::size_t c = 1; c < 6; ++c) {
            const double expected = static_cast<int>(c) >= channels ? -9.0 : c < 4 ? 0.5 : 0.0;
            CHECK_THAT(data[c].back(), WithinAbs(expected, 1e-3));
        }
    }
}

TEST_CASE("La cola se llena, se vacia y da la vuelta en orden") {
    SpscQueue<int, 4> q;
    int next = 0, value = 0;
    for (int round = 0; round < 5; ++round) {
        for (int i = 0; i < 3; ++i) REQUIRE(q.push(next + i));
        CHECK_FALSE(q.push(99));
        for (int i = 0; i < 3; ++i) {
            REQUIRE(q.pop(value));
            CHECK(value == next + i);
        }
        CHECK_FALSE(q.pop(value));
        next += 3;
    }
}

TEST_CASE("Eleccion de canales de salida") {
    CHECK(routing::physicalOutputs(6, 2, false) == 2);            // Realtek compartida
    CHECK(routing::physicalOutputs(4, std::nullopt, false) == 4); // ASIO
    CHECK(routing::physicalOutputs(4, 2, true) == 4);             // exclusivo: formatos reales
    CHECK(routing::outputsToOpen(4, 2, true) == 2);
    CHECK(routing::outputsToOpen(2, 4, true) == 4);  // de estéreo a la S2: recupera auriculares
    CHECK(routing::outputsToOpen(2, 4, false) == 2); // selección manual
    CHECK(routing::outputsToOpen(4, 2, false) == 2);
    CHECK(routing::outputsToOpen(10, 10, true) == 4);
}

TEST_CASE("La forma de onda recoge los picos y el tramo final incompleto") {
    Track t;
    t.left = {0.1f, 0.9f, 0.0f, 0.2f, 0.3f};
    t.right = {-0.5f, 0.0f, 0.0f, 0.0f, -0.1f};
    const auto w = analyseWaveform(t, 2);
    REQUIRE(w.points.size() == 3);
    CHECK(w.points[0].max == 0.9f);
    CHECK(w.points[0].min == -0.5f);
    CHECK(w.points[2].min == -0.1f);
    CHECK(analyseWaveform(t, 0).points.empty());
}

namespace {
float level(const std::vector<float>& x) { // eficaz de la segunda mitad
    double sum = 0.0;
    for (std::size_t i = x.size() / 2; i < x.size(); ++i) sum += x[i] * x[i];
    return static_cast<float>(std::sqrt(sum / static_cast<double>(x.size() / 2)));
}
template <typename Setup>
float relativeLevel(double hz, Setup setup) {
    Engine e(1);
    e.load(0, sine(hz, 96000));
    e.play(0);
    setup(e);
    return level(run(e, 48000).data[0]) / (0.5f / std::numbers::sqrt2_v<float>);
}
}

TEST_CASE("El ecualizador actua en su banda y respeta las demas") {
    CHECK_THAT(relativeLevel(1000.0, [](Engine&) {}), WithinAbs(1.0, 1e-3));
    CHECK(relativeLevel(40.0, [](Engine& e) { e.setEq(0, EqBand::low, -40.0f); }) < 0.03f);
    CHECK(relativeLevel(5000.0, [](Engine& e) { e.setEq(0, EqBand::low, -40.0f); }) > 0.95f);
    CHECK(relativeLevel(1000.0, [](Engine& e) { e.setEq(0, EqBand::mid, -40.0f); }) < 0.03f);
    CHECK(relativeLevel(14000.0, [](Engine& e) { e.setEq(0, EqBand::high, -40.0f); }) < 0.05f);
    CHECK(relativeLevel(60.0, [](Engine& e) { e.setEq(0, EqBand::high, -40.0f); }) > 0.95f);
    CHECK_THAT(relativeLevel(30.0, [](Engine& e) { e.setEq(0, EqBand::low, 6.0f); }), WithinAbs(1.995, 0.1));
    // Quitar los medios no toca los extremos.
    CHECK(relativeLevel(60.0, [](Engine& e) { e.setEq(0, EqBand::mid, -40.0f); }) > 0.95f);
    CHECK(relativeLevel(12000.0, [](Engine& e) { e.setEq(0, EqBand::mid, -40.0f); }) > 0.95f);
    // Con las tres bandas iguales, el nivel es uniforme también en los cortes.
    for (const double hz : {100.0, 220.0, 700.0, 2800.0, 9000.0})
        CHECK_THAT(relativeLevel(hz, [](Engine& e) {
            for (const auto band : {EqBand::low, EqBand::mid, EqBand::high}) e.setEq(0, band, -6.0f);
        }), WithinAbs(0.501, 0.01));
}

TEST_CASE("Un archivo con valores disparatados no deja el deck mudo ni manda basura a la salida") {
    for (const float wild : {3.0e38f, 1.0e20f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()}) {
        CAPTURE(wild);
        Engine e(1);
        auto broken = std::make_unique<Track>();
        broken->left.assign(48000, 0.1f);
        for (std::size_t i = 1000; i < 1100; ++i) broken->left[i] = i % 2 == 0 ? wild : -wild;
        broken->right = broken->left;
        broken->sampleRate = kRate;
        REQUIRE(e.load(0, std::move(broken)));
        e.setLimiter(true);
        e.setEq(0, EqBand::low, 3.0f);
        e.play(0);
        e.setPfl(0, true);
        const auto bad = run(e, 9600);
        for (const auto& channel : bad.data) CHECK(std::all_of(channel.begin(), channel.end(), [](float x) { return std::abs(x) <= 1.0f; }));
        e.pause(0);
        run(e, 4800);
        e.setEq(0, EqBand::low, 0.0f);
        REQUIRE(e.load(0, constant(0.5f, 96000)));
        e.play(0);
        CHECK_THAT(run(e, 48000).last(0), WithinAbs(0.5, 1e-3));
    }
}

TEST_CASE("Al devolver a cero el ecualizador la señal vuelve a pasar intacta") {
    for (const float db : {6.0f, 3.0f, -12.0f, -40.0f}) {
        CAPTURE(db);
        Engine touched(1), untouched(1);
        for (auto* e : {&touched, &untouched}) {
            REQUIRE(e->load(0, sine(110.0, 480000)));
            e->play(0);
        }
        for (const auto band : {EqBand::low, EqBand::mid, EqBand::high}) touched.setEq(0, band, db);
        run(touched, 24000);
        for (const auto band : {EqBand::low, EqBand::mid, EqBand::high}) touched.setEq(0, band, 0.0f);
        run(touched, 48000);
        run(untouched, 72000);
        CHECK(run(touched, 4800).data[0] == run(untouched, 4800).data[0]);
    }
}

TEST_CASE("Ganancia y filtro") {
    CHECK_THAT(relativeLevel(1000.0, [](Engine& e) { e.setTrim(0, -6.0f); }), WithinAbs(0.501, 0.01));
    CHECK(relativeLevel(5000.0, [](Engine& e) { e.setFilter(0, -0.8f); }) < 0.05f);
    CHECK(relativeLevel(50.0, [](Engine& e) { e.setFilter(0, -0.6f); }) > 0.9f);
    CHECK(relativeLevel(60.0, [](Engine& e) { e.setFilter(0, 0.8f); }) < 0.05f);
}

TEST_CASE("Mover ecualizador, filtro y crossfader no produce chasquidos ni valores raros") {
    Engine e(2);
    e.load(0, sine(100.0, 480000));
    e.play(0);
    run(e, 4800);
    float worst = 0.0f;
    for (int i = 0; i < 40; ++i) {
        const float x = i % 2 == 0 ? 1.0f : -1.0f;
        e.setEq(0, EqBand::low, x > 0 ? 6.0f : -40.0f);
        e.setEq(0, EqBand::high, x > 0 ? -40.0f : 6.0f);
        e.setFilter(0, x);
        e.setCrossfader(x > 0 ? 1.0f : 0.0f);
        const auto out = run(e, 2400);
        for (const float s : out.data[0]) REQUIRE(std::isfinite(s));
        worst = std::max(worst, biggestStep(out.data[0]));
    }
    CHECK(worst < 0.08f);
}

TEST_CASE("Crossfader: centro con los dos decks y extremos con uno") {
    Engine e(2);
    e.load(0, constant(0.2f, 96000));
    e.load(1, constant(0.4f, 96000));
    e.play(0);
    e.play(1);
    CHECK_THAT(run(e, 4800).last(0), WithinAbs(0.6, 1e-3));
    e.setCrossfader(0.0f);
    CHECK_THAT(run(e, 9600).last(0), WithinAbs(0.2, 1e-3));
    e.setCrossfader(1.0f);
    CHECK_THAT(run(e, 9600).last(0), WithinAbs(0.4, 1e-3));
}

TEST_CASE("El bucle repite sin deriva y saltar fuera lo quita") {
    Engine e(1);
    e.load(0, sine(100.0, 480000));
    e.play(0);
    REQUIRE(e.setLoop(0, 4800.0, 9600.0));
    const auto out = run(e, 4800 + 4800 * 10 + 1000);
    auto s = e.readDeck(0);
    CHECK(s.looping);
    CHECK_THAT(s.position, WithinAbs(5800.0, 0.01));
    CHECK(biggestStep(out.data[0]) < 0.02f);
    // Acortarlo con el cabezal más allá lo devuelve dentro.
    e.setLoop(0, 4800.0, 5400.0);
    run(e, 128);
    CHECK(e.readDeck(0).position < 5400.0);
    e.seek(0, 100000.0);
    run(e, 128);
    CHECK_FALSE(e.readDeck(0).looping);
    e.setLoop(0, 100.0, 110.0); // demasiado corto
    run(e, 128);
    CHECK_FALSE(e.readDeck(0).looping);
    CHECK_FALSE(e.setLoop(0, 500.0, 400.0));
}

TEST_CASE("Alinear golpes con tempos y rejillas distintos") {
    Engine e(2);
    e.load(0, constant(0.1f, 4800000));
    e.load(1, constant(0.1f, 4800000, 44100.0));
    run(e, 128);
    e.setGrid(0, 1000.0, 48000.0 * 60.0 / 120.0);
    const double mine = 44100.0 * 60.0 / 125.0;
    e.setGrid(1, 333.0, mine);
    e.setTempo(1, 120.0 / 125.0);
    e.seek(0, 200000.0);
    e.seek(1, 90000.0);
    e.play(0);
    e.play(1);
    run(e, 9600);
    const double before = e.readDeck(1).position;
    REQUIRE(e.alignBeats(1, 0));
    const auto gap = [&] {
        const double a = (e.readDeck(0).position - 1000.0) / 24000.0, b = (e.readDeck(1).position - 333.0) / mine;
        return a - b - std::round(a - b);
    };
    run(e, 128);
    CHECK(std::abs(e.readDeck(1).position - before) <= 0.5 * mine + 200.0);
    CHECK_THAT(gap(), WithinAbs(0.0, 1e-6));
    run(e, 480000);
    CHECK_THAT(gap(), WithinAbs(0.0, 1e-4));
    CHECK_FALSE(e.alignBeats(1, 1));
    CHECK_FALSE(e.setGrid(0, 0.0, 0.0));
}

TEST_CASE("Alinear junto al principio o al final no se sale de la cancion") {
    Engine e(2);
    e.load(0, constant(0.1f, 480000));
    e.load(1, constant(0.1f, 480000));
    run(e, 128);
    e.setGrid(0, 0.0, 24000.0);
    e.setGrid(1, 2000.0, 24000.0);
    const auto gap = [&] {
        const double beats = (e.readDeck(0).position - e.readDeck(1).position + 2000.0) / 24000.0;
        return beats - std::round(beats);
    };
    for (const double reference : {90000.0, 89000.0, 100000.0, 114000.0})
        for (const double mine : {0.0, 500.0, 479000.0, 479999.0}) {
            CAPTURE(reference, mine);
            e.seek(0, reference);
            e.seek(1, mine);
            REQUIRE(e.alignBeats(1, 0));
            run(e, 128);
            CHECK_THAT(gap(), WithinAbs(0.0, 1e-6));
            CHECK(std::abs(e.readDeck(1).position - mine) <= 24000.0);
        }
}

TEST_CASE("La onda separa graves, medios y agudos") {
    const auto bands = [](double hz) {
        const auto w = analyseWaveform(*sine(hz, 48000), 256);
        return std::array{w.lowPeak, w.midPeak, w.highPeak};
    };
    const auto low = bands(60.0), mid = bands(800.0), high = bands(9000.0);
    CHECK_THAT(low[0], WithinAbs(0.5, 0.03));
    CHECK(low[1] < 0.02f);
    CHECK(low[2] < 0.02f);
    CHECK_THAT(mid[1], WithinAbs(0.5, 0.03));
    CHECK(mid[0] < 0.02f);
    CHECK(mid[2] < 0.02f);
    CHECK_THAT(high[2], WithinAbs(0.5, 0.03));
    CHECK(high[0] < 0.02f);
    CHECK(high[1] < 0.02f);
}

TEST_CASE("Los niveles por banda que se dibujan son los que suenan") {
    const auto agree = [](auto setup) {
        Engine e(1);
        setup(e);
        const auto shown = e.bandLevels(0);
        const std::array hz{80.0, 900.0, 8000.0};
        for (std::size_t i = 0; i < 3; ++i)
            CHECK_THAT(relativeLevel(hz[i], setup), WithinAbs(shown[i], 0.02 + 0.03 * shown[i]));
    };
    agree([](Engine&) {});
    agree([](Engine& e) { e.setEq(0, EqBand::low, -40.0f); });
    agree([](Engine& e) { e.setEq(0, EqBand::mid, -20.0f); });
    agree([](Engine& e) { e.setEq(0, EqBand::high, -40.0f); e.setTrim(0, -3.0f); });
    agree([](Engine& e) { e.setFilter(0, -0.5f); });
    agree([](Engine& e) { e.setFilter(0, 0.6f); });
    Engine e(1);
    CHECK(e.bandLevels(0) == std::array{1.0f, 1.0f, 1.0f});
    e.setEq(0, EqBand::low, -40.0f);
    CHECK(e.bandLevels(0)[0] < 0.05f);
    CHECK(e.bandLevels(0)[2] > 0.95f);
}
