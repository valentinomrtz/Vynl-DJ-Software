// Mide cuánto tarda el motor en producir cada bloque. No abre ningún dispositivo.
#include "vynl/Engine.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

int main() {
    using Clock = std::chrono::steady_clock;
    constexpr double rate = 48000.0;
    constexpr int seconds = 60;
    std::printf("decks bloque  presupuesto_us  p50_us  p99_us  max_us  carga_media_%%\n");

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
                engine.load(d, std::move(track));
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
