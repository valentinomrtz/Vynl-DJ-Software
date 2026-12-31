#include "vynl/Engine.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>

// Lo que se toca en directo: scratch, slip, marcha atrás, cuantización, bucles y plato.
using namespace vynl;
using Catch::Matchers::WithinAbs;

namespace {
constexpr double kRate = 48000.0;
constexpr double kBeat = 24000.0; // 120 BPM

std::vector<float> render(Engine& e, int frames, int block = 128) {
    std::vector<float> left(static_cast<std::size_t>(frames)), right(left);
    for (int done = 0; done < frames; done += block) {
        float* channels[] = {left.data() + done, right.data() + done};
        e.process(channels, 2, std::min(block, frames - done));
    }
    return left;
}

// Un deck con un tono y rejilla de 120 BPM, listo para sonar.
struct Rig {
    Engine e{1};
    explicit Rig(double hz = 220.0, double level = 0.5, int seconds = 30) {
        auto t = std::make_unique<Track>();
        t->sampleRate = kRate;
        for (int i = 0; i < seconds * 48000; ++i) t->left.push_back(static_cast<float>(level * std::sin(2.0 * std::numbers::pi * hz * i / kRate)));
        t->right = t->left;
        e.load(0, std::move(t));
        e.setGrid(0, 0.0, kBeat);
        render(e, 128);
    }
    double position() { return e.readDeck(0).position; }
};

double steepest(const std::vector<float>& x) {
    double worst = 0.0;
    for (std::size_t i = 1; i < x.size(); ++i) worst = std::max(worst, static_cast<double>(std::abs(x[i] - x[i - 1])));
    return worst;
}
float loudest(const std::vector<float>& x, std::size_t from = 0) {
    float peak = 0.0f;
    for (std::size_t i = from; i < x.size(); ++i) peak = std::max(peak, std::abs(x[i]));
    return peak;
}
double phase(double position) { return position / kBeat - std::round(position / kBeat); }
}

TEST_CASE("Scratch: el sonido sigue a la mano y despues la cancion continua") {
    Rig r;
    r.e.play(0);
    render(r.e, 48000);
    const double before = r.position();
    // Mano puesta y quieta: se para y calla, sin dejar un valor fijo en la salida.
    r.e.touch(0, true);
    const auto held = render(r.e, 24000);
    CHECK(loudest(held, 12000) < 1.0e-4f);
    CHECK(std::abs(r.position() - before) < 1500.0);
    CHECK(r.e.readDeck(0).scratching);
    // Atrás media vuelta en pasos sueltos, como los manda un jog.
    const double from = r.position();
    float peak = 0.0f;
    for (int i = 0; i < 64; ++i) {
        r.e.scratch(0, -675.0);
        peak = std::max(peak, loudest(render(r.e, 384)));
    }
    render(r.e, 9600);
    CHECK(peak > 0.3f);
    CHECK_THAT(r.position(), WithinAbs(from - 64 * 675.0, 700.0));
    r.e.touch(0, false);
    render(r.e, 4800);
    CHECK_FALSE(r.e.readDeck(0).scratching);
    CHECK(r.e.readDeck(0).playing);
    const double resumed = r.position();
    render(r.e, 4800);
    CHECK_THAT(r.position() - resumed, WithinAbs(4800.0, 1.0));
}

TEST_CASE("Scratch sin sensor: se suelta solo, y en pausa se queda donde se deja") {
    Rig r;
    r.e.seek(0, 100000.0);
    r.e.scratch(0, 9000.0);
    CHECK(loudest(render(r.e, 2400)) > 0.2f);
    render(r.e, 9600);
    CHECK_FALSE(r.e.readDeck(0).scratching);
    CHECK_FALSE(r.e.readDeck(0).playing);
    const double rest = r.position();
    CHECK_THAT(rest, WithinAbs(109000.0, 5.0));
    CHECK(loudest(render(r.e, 4800), 480) == 0.0f);
    CHECK(r.position() == rest);
    r.e.scratch(0, -1.0e9); // no se sale por el principio
    render(r.e, 480000);
    CHECK(r.position() >= 0.0);
}

TEST_CASE("Marcha atras y censura") {
    Rig r;
    r.e.seek(0, 200000.0);
    r.e.play(0);
    render(r.e, 4800);
    const double start = r.position();
    r.e.setReverse(0, true);
    render(r.e, 9600);
    CHECK_THAT(r.position(), WithinAbs(start - 9600.0, 2.0));
    r.e.setReverse(0, false);
    render(r.e, 9600);
    CHECK_THAT(r.position(), WithinAbs(start, 2.0));
    // La censura vuelve a donde iría la canción.
    r.e.censor(0, true);
    render(r.e, 9600);
    CHECK(r.position() < start);
    CHECK_THAT(r.e.readDeck(0).slipPosition, WithinAbs(start + 9600.0, 2.0));
    r.e.censor(0, false);
    render(r.e, 9600);
    CHECK_THAT(r.position(), WithinAbs(start + 19200.0, 2.0));
    // Al llegar al principio, para.
    r.e.seek(0, 4800.0);
    r.e.setReverse(0, true);
    render(r.e, 9600);
    CHECK_FALSE(r.e.readDeck(0).playing);
    CHECK(r.position() == 0.0);
}

TEST_CASE("Slip: bucle, scratch y hot cue vuelven a su sitio") {
    Rig r;
    r.e.setSlip(0, true);
    r.e.play(0);
    render(r.e, 48000);
    r.e.loopBeats(0, 0.5, true);
    render(r.e, 48000);
    CHECK(r.position() < 48000.0 + 12000.0);
    r.e.clearLoop(0);
    render(r.e, 4800);
    CHECK_THAT(r.position(), WithinAbs(100800.0, 2.0));
    r.e.touch(0, true);
    r.e.scratch(0, -20000.0);
    render(r.e, 9600);
    r.e.touch(0, false);
    render(r.e, 4800);
    CHECK_THAT(r.position(), WithinAbs(115200.0, 2.0));
    r.e.jumpTo(0, 500000.0, false);
    render(r.e, 9600);
    CHECK(r.position() > 500000.0);
    r.e.release(0);
    render(r.e, 9600);
    CHECK_THAT(r.position(), WithinAbs(134400.0, 2.0));
    // Un salto a propósito se respeta aunque haya un bucle con slip.
    r.e.loopBeats(0, 1.0, true);
    render(r.e, 4800);
    r.e.seek(0, 700000.0);
    render(r.e, 4800);
    CHECK_THAT(r.position(), WithinAbs(704800.0, 2.0));
}

TEST_CASE("Loop roll: repite y sigue como si nada, tambien sin el slip puesto") {
    Rig r;
    r.e.play(0);
    render(r.e, 30000);
    r.e.loopBeats(0, 0.25, true, true);
    render(r.e, 30000);
    CHECK(r.position() >= 30000.0 - 6000.0);
    CHECK(r.position() < 36000.0);
    r.e.clearLoop(0);
    render(r.e, 12000);
    CHECK_THAT(r.position(), WithinAbs(72128.0 - 128.0, 130.0));
    r.e.loopBeats(0, 1.0, true); // después, un bucle normal no vuelve
    render(r.e, 48000);
    const double inside = r.position();
    r.e.clearLoop(0);
    render(r.e, 128);
    CHECK_THAT(r.position(), WithinAbs(inside + 128.0, 1.0));
}

TEST_CASE("Con quantize los saltos conservan el golpe") {
    Rig r;
    r.e.play(0);
    render(r.e, 60007);
    const double expected = phase(r.position());
    r.e.jumpTo(0, 10 * kBeat, true);
    render(r.e, 128);
    CHECK_THAT(phase(r.position()), WithinAbs(phase(expected * kBeat + 128.0), 1.0e-6));
    CHECK(std::abs(r.position() - 10 * kBeat) <= 0.51 * kBeat + 128.0);
    const double here = r.position();
    r.e.jumpBeats(0, 4.0);
    render(r.e, 128);
    CHECK_THAT(r.position(), WithinAbs(here + 4 * kBeat + 128.0, 1.0e-6));
    r.e.jumpBeats(0, -1000.0); // no cabe: lo más atrás posible, en su golpe
    render(r.e, 128);
    CHECK(r.position() < kBeat + 256.0);
    CHECK_THAT(phase(r.position()), WithinAbs(phase(here + 256.0), 1.0e-6));
    r.e.pause(0);
    r.e.jumpTo(0, 123.0, true); // parado, va al punto exacto
    render(r.e, 128);
    CHECK(r.position() == 123.0);
}

TEST_CASE("Bucles manuales: entrada, salida, doblar, partir y mover") {
    Rig r;
    r.e.play(0);
    render(r.e, 25000);
    r.e.loopIn(0, true);
    render(r.e, 46000);
    r.e.loopOut(0, true);
    render(r.e, 128);
    auto s = r.e.readDeck(0);
    REQUIRE(s.looping);
    CHECK(s.loopStart == kBeat);
    CHECK(s.loopEnd == 3 * kBeat);
    r.e.scaleLoop(0, 0.5);
    render(r.e, 128);
    s = r.e.readDeck(0);
    CHECK(s.loopEnd == 2 * kBeat);
    CHECK(s.position < 2 * kBeat);
    r.e.moveLoop(0, 4.0);
    render(r.e, 128);
    const auto moved = r.e.readDeck(0);
    CHECK(moved.looping);
    CHECK(moved.loopStart == 5 * kBeat);
    CHECK_THAT(moved.position, WithinAbs(s.position + 4 * kBeat + 128.0, 1.0e-6));
    r.e.moveLoop(0, -100.0); // no cabe
    render(r.e, 128);
    CHECK(r.e.readDeck(0).loopStart == 5 * kBeat);
}

TEST_CASE("El plato frena y arranca poco a poco") {
    Rig r;
    r.e.setPlatter(0, 0.25, 1.0);
    r.e.play(0);
    render(r.e, 24000);
    CHECK_THAT(r.position(), WithinAbs(24000.0 - 6000.0, 200.0)); // el arranque pierde la mitad de 0,25 s
    const double before = r.position();
    r.e.pause(0);
    const auto stop = render(r.e, 60000);
    CHECK_FALSE(r.e.readDeck(0).playing);
    CHECK_THAT(r.position() - before, WithinAbs(24000.0, 200.0));
    CHECK(loudest(stop, 40000) > 0.01f);
    CHECK(loudest(stop, 48500) == 0.0f);
    // Cue corta el frenado.
    r.e.play(0);
    render(r.e, 24000);
    r.e.pause(0);
    render(r.e, 4800);
    r.e.cuePress(0);
    r.e.cueRelease(0);
    render(r.e, 4800);
    CHECK(r.position() == 0.0);
}

TEST_CASE("Mover un loop al principio no saca el cabezal de la cancion") {
    Rig r;
    r.e.seek(0, 3.6 * kBeat); // con quantize el loop empieza en el golpe 4, por delante
    r.e.loopIn(0, true);
    r.e.loopOut(0, true);
    render(r.e, 128);
    REQUIRE(r.e.readDeck(0).loopStart == 4 * kBeat);
    r.e.moveLoop(0, -4.0);
    render(r.e, 128);
    CHECK(r.position() >= 0.0);
    CHECK_THAT(phase(r.position()), WithinAbs(-0.4, 1.0e-6));
    r.e.play(0);
    CHECK(loudest(render(r.e, 4800)) > 0.1f);
}

TEST_CASE("Tocar en directo no produce chasquidos") {
    Rig r(110.0, 0.5);
    r.e.setPlatter(0, 0.1, 0.3);
    r.e.play(0);
    std::vector<float> all;
    const auto add = [&](int frames) { const auto x = render(r.e, frames); all.insert(all.end(), x.begin(), x.end()); };
    add(24000);
    for (int round = 0; round < 3; ++round) {
        r.e.setReverse(0, true); add(3001);
        r.e.setReverse(0, false); add(3001);
        r.e.touch(0, true); add(2000);
        for (int i = 0; i < 30; ++i) { r.e.scratch(0, i % 10 < 5 ? 900.0 : -900.0); add(300); }
        r.e.touch(0, false); add(3001);
        r.e.loopBeats(0, 0.25, true, true); add(9001);
        r.e.clearLoop(0); add(3001);
        r.e.jumpBeats(0, 2.0); add(3001);
        r.e.pause(0); add(6001);
        r.e.play(0); add(9001);
        r.e.setSlip(0, round % 2 == 0);
        r.e.censor(0, true); add(3001);
        r.e.censor(0, false); add(3001);
        r.e.setTempo(0, 1.03); r.e.setKeyLock(0, round % 2 == 0); add(4001);
    }
    // El tono sube 0,0072 por muestra; a 4x (scratch rápido), 0,029. Un corte seco daría hasta 0,5.
    CHECK(steepest(all) < 0.06);
}

TEST_CASE("Con quantize un hot cue junto al principio conserva el golpe") {
    Rig r;
    r.e.setGrid(0, 3000.0, kBeat);
    r.e.seek(0, 100000.0);
    r.e.play(0);
    render(r.e, 128);
    for (const double cue : {0.0, 1000.0, 3000.0, 30.0 * 48000.0 - 100.0}) {
        CAPTURE(cue);
        r.e.seek(0, 3000.0 + 4.7 * kBeat);
        r.e.jumpTo(0, cue, true);
        render(r.e, 128);
        CHECK(std::abs(phase(r.position() - 3000.0 - 0.7 * kBeat - 128.0)) < 1.0e-6);
    }
}

TEST_CASE("Poner y quitar el limitador sonando no produce chasquidos") {
    Rig r(110.0, 0.5);
    r.e.play(0);
    std::vector<float> all;
    for (int i = 0; i < 8; ++i) {
        r.e.setLimiter(i % 2 == 0);
        const auto x = render(r.e, 9709);
        all.insert(all.end(), x.begin(), x.end());
    }
    CHECK(steepest(all) < 0.02); // el tono sube 0,0072 por muestra
}

TEST_CASE("El limitador contiene los picos sin recortar la onda") {
    Rig r(220.0, 0.9);
    r.e.setTrim(0, 9.0f); // 2,5 veces por encima
    r.e.setLimiter(true);
    r.e.play(0);
    render(r.e, 48000);
    const auto out = render(r.e, 48000);
    CHECK(loudest(out) <= 0.981f);
    CHECK(loudest(out) > 0.9f);
    // Recortada, una onda pasaría mucho tiempo pegada al máximo.
    const auto stuck = std::count_if(out.begin(), out.end(), [](float x) { return std::abs(x) > 0.97f; });
    CHECK(static_cast<double>(stuck) / static_cast<double>(out.size()) < 0.2);
    // Por debajo del umbral no toca nada, solo retrasa.
    Rig quiet(220.0, 0.5), plain(220.0, 0.5);
    quiet.e.setLimiter(true);
    quiet.e.play(0);
    plain.e.play(0);
    const auto a = render(quiet.e, 48000), b = render(plain.e, 48000);
    double worst = 0.0;
    for (std::size_t i = 1000; i < a.size(); ++i) worst = std::max(worst, static_cast<double>(std::abs(a[i] - b[i - 61])));
    CHECK(worst < 1.0e-5);
}
