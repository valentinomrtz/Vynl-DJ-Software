// Mide cuánto tarda el motor en producir cada bloque. No abre ningún dispositivo.
#include "vynl/Engine.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
// Lo peor que puede pedir la aplicación: tono bloqueado y cambiado, EQ, stems y los seis efectos.
void everything(vynl::Engine& engine, int deck, const vynl::Track* track) {
    auto stems = std::make_unique<vynl::Stems>();
    for (auto& s : stems->data) s.assign(2 * track->left.size(), 3000);
    engine.attachStems(track, std::move(stems));
    engine.setStemLevel(deck, vynl::Stem::vocals, 0.5f);
    engine.setKeyLock(deck, true);
    engine.setKeyShift(deck, 2);
    engine.setGrid(deck, 0.0, 44100.0 * 60.0 / 128.0);
    for (const auto band : {vynl::EqBand::low, vynl::EqBand::mid, vynl::EqBand::high}) engine.setEq(deck, band, -6.0f);
    engine.setFilter(deck, 0.3f);
    engine.setLimiter(true);
    constexpr vynl::FxType types[] = {vynl::FxType::delay, vynl::FxType::reverb, vynl::FxType::transposeStretch};
    for (int unit = 0; unit < vynl::kFxUnits; ++unit) {
        engine.setFxAssign(unit, deck, true);
        for (int slot = 0; slot < vynl::kFxSlots; ++slot) {
            engine.setFxType(unit, slot, types[slot]);
            engine.setFxOn(unit, slot, true);
        }
    }
}
}

int main() {
    using Clock = std::chrono::steady_clock;
    constexpr double rate = 48000.0;
    constexpr int seconds = 60;
    std::printf("decks bloque  presupuesto_us  p50_us  p99_us  max_us  carga_media_%%\n");

    for (const bool full : {false, true}) {
    if (full) std::printf("con todo encendido:\n");
    for (int decks : {1, 2, 4}) {
        for (int block : {64, 128, 256}) {
            vynl::Engine engine(decks);
            for (int d = 0; d < decks; ++d) {
                auto track = std::make_unique<vynl::Track>();
                track->sampleRate = 44100.0;
                track->left.resize(static_cast<std::size_t>(44100 * (seconds * 11 / 10 + 5)));
                for (std::size_t i = 0; i < track->left.size(); ++i)
                    track->left[i] = 0.2f * std::sin(0.05f * static_cast<float>(i % 100000));
                track->right = track->left;
                const auto* loaded = track.get();
                engine.load(d, std::move(track));
                if (full) everything(engine, d, loaded);
                engine.setTempo(d, 1.05);
                engine.setPfl(d, true);
                engine.play(d);
            }
            std::array<std::vector<float>, 4> buffers;
            std::array<float*, 4> out{};
            for (std::size_t c = 0; c < 4; ++c) {
                buffers[c].resize(static_cast<std::size_t>(block));
                out[c] = buffers[c].data();
            }
            std::vector<double> times;
            const int blocks = static_cast<int>(rate * seconds / block);
            times.reserve(static_cast<std::size_t>(blocks));
            double sum = 0.0;
            for (int i = 0; i < blocks; ++i) {
                const auto t0 = Clock::now();
                engine.process(out.data(), 4, block);
                times.push_back(std::chrono::duration<double, std::micro>(Clock::now() - t0).count());
                sum += times.back();
            }
            std::sort(times.begin(), times.end());
            const double budget = 1.0e6 * block / rate;
            std::printf("%5d %6d %15.0f %7.2f %7.2f %7.1f %14.3f\n", decks, block, budget,
                        times[times.size() / 2], times[times.size() * 99 / 100], times.back(),
                        100.0 * sum / (budget * blocks));
        }
    }
    }
}
