// Separa una canción en batería, bajo y voz con Demucs (docs/stems.md).
//   vynl_stems --separar modelo.onnx cancion salida.flac
//   vynl_stems --preparar modelo.onnx modelo-optimizado.onnx
// Va en un proceso aparte: usa mucha memoria y, si falla, VYNL sigue sonando.
// Escribe en la salida estándar "progreso hechos total", "listo" o "error motivo".
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <onnxruntime_cxx_api.h>
#include <cmath>
#include <iostream>
#include <numbers>
#include <thread>
#include "../ui/src/TrackLoader.h"
#include "vynl/Stems.h"
#if JUCE_WINDOWS
 #include <windows.h>
 #include <shellapi.h>
#endif

namespace {
constexpr int kSegment = 343980; // 7,8 s a 44,1 kHz: el tamaño que admite el modelo
constexpr int kOverlap = kSegment / 10;
constexpr double kModelRate = 44100.0;
using Channels = std::array<std::vector<float>, 2>;

// Cambio de frecuencia con sinc enventanada, sin desplazar nada: los stems se restan del original.
std::vector<float> resample(const std::vector<float>& in, double step, std::size_t wanted) {
    constexpr int half = 24, phases = 512;
    const double cut = std::min(1.0, 1.0 / step) * 0.97;
    std::vector<float> table(static_cast<std::size_t>((2 * half + 1) * (phases + 1)));
    for (int p = 0; p <= phases; ++p) {
        double sum = 0.0;
        for (int k = -half; k <= half; ++k) {
            const double x = k - static_cast<double>(p) / phases;
            const double a = std::numbers::pi * x * cut;
            const double window = std::abs(x) < half + 1 ? 0.5 + 0.5 * std::cos(std::numbers::pi * x / (half + 1)) : 0.0;
            const double v = (std::abs(a) < 1e-9 ? 1.0 : std::sin(a) / a) * window;
            table[static_cast<std::size_t>(p * (2 * half + 1) + k + half)] = static_cast<float>(v);
            sum += v;
        }
        for (int k = 0; k <= 2 * half; ++k) table[static_cast<std::size_t>(p * (2 * half + 1) + k)] /= static_cast<float>(sum);
    }
    std::vector<float> out(wanted);
    const auto size = static_cast<std::int64_t>(in.size());
    for (std::size_t i = 0; i < wanted; ++i) {
        const double at = static_cast<double>(i) * step;
        const auto whole = static_cast<std::int64_t>(at);
        const auto* row = &table[static_cast<std::size_t>(static_cast<int>(std::lround((at - static_cast<double>(whole)) * phases)) * (2 * half + 1))];
        float sum = 0.0f;
        for (int k = -half; k <= half; ++k)
            if (const auto n = whole + k; n >= 0 && n < size) sum += in[static_cast<std::size_t>(n)] * row[k + half];
        out[i] = sum;
    }
    return out;
}

void say(const juce::String& text) { std::cout << text.toStdString() << std::endl; }

Ort::SessionOptions options() {
    Ort::SessionOptions o;
    // Un hilo por núcleo físico, más o menos.
    o.SetIntraOpNumThreads(std::max(1, static_cast<int>(std::thread::hardware_concurrency()) / 2));
    o.DisableMemPattern(); // con esto y sin la reserva, la mitad de memoria
    o.DisableCpuMemArena();
    return o;
}

auto pathOf(const juce::File& file) {
#if JUCE_WINDOWS
    return std::wstring(file.getFullPathName().toWideCharPointer());
#else
    return file.getFullPathName().toStdString();
#endif
}

void prepare(const juce::File& model, const juce::File& destination) {
    const Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "vynl");
    auto o = options();
    o.SetGraphOptimizationLevel(ORT_ENABLE_EXTENDED);
    const auto temporary = destination.getSiblingFile(destination.getFileName() + ".parcial");
    o.SetOptimizedModelFilePath(pathOf(temporary).c_str());
    const Ort::Session session(env, pathOf(model).c_str(), o);
    if (!temporary.moveFileTo(destination)) throw std::runtime_error("No se ha podido guardar el modelo");
}

// Sin memoria de sobra, Windows empieza a usar el disco y se corta la música.
void requireMemory() {
#if JUCE_WINDOWS
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    constexpr DWORDLONG needed = 3500ull << 20;
    if (GlobalMemoryStatusEx(&status) && status.ullAvailPhys < needed)
        throw std::runtime_error("Hacen falta 3,5 GB de memoria libre y hay " + juce::String(static_cast<double>(status.ullAvailPhys >> 20) / 1024.0, 1).replace(".", ",").toStdString()
                                 + ". Cierra algún programa");
#endif
}

void separate(const juce::File& model, const juce::File& song, const juce::File& destination) {
    requireMemory();
    TrackLoader loader;
    auto loaded = loader.decode(song); // el mismo que usa la app: los frames coinciden
    if (loaded.error.isNotEmpty()) throw std::runtime_error(loaded.error.toStdString());
    const auto& track = *loaded.audio;
    const bool convert = std::abs(track.sampleRate - kModelRate) > 0.5;
    const auto frames = static_cast<std::size_t>(track.frames());
    const auto total = convert ? static_cast<std::size_t>(std::ceil(static_cast<double>(frames) * kModelRate / track.sampleRate)) : frames;
    Channels mix{track.left, track.right};
    if (convert)
        for (auto& c : mix) c = resample(c, track.sampleRate / kModelRate, total);

    const Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "vynl");
    auto o = options();
    o.SetGraphOptimizationLevel(ORT_DISABLE_ALL); // ya viene optimizado
    Ort::Session session(env, pathOf(model).c_str(), o);

    // Trozos que se solapan y se funden entre sí.
    constexpr int stride = kSegment - kOverlap;
    const auto pieces = static_cast<int>(1 + (total > kSegment ? (total - kSegment + stride - 1) / stride : 0));
    std::array<Channels, 3> stems;
    for (auto& s : stems)
        for (auto& c : s) c.assign(total, 0.0f);
    std::vector<float> weight(total, 0.0f), input(2 * kSegment);
    const auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    const std::array<std::int64_t, 3> shape{1, 2, kSegment};
    constexpr std::array<int, 3> wanted{0, 1, 3}; // salida: batería, bajo, resto y voz
    say("progreso 0 " + juce::String(pieces));
    for (int p = 0; p < pieces; ++p) {
        const auto start = static_cast<std::size_t>(p) * stride;
        const auto count = std::min<std::size_t>(kSegment, total - start);
        std::fill(input.begin(), input.end(), 0.0f);
        for (std::size_t c = 0; c < 2; ++c)
            std::copy_n(mix[c].begin() + static_cast<std::ptrdiff_t>(start), count, input.begin() + static_cast<std::ptrdiff_t>(c * kSegment));
        const auto value = Ort::Value::CreateTensor<float>(memory, input.data(), input.size(), shape.data(), shape.size());
        const char* in[] = {"mix"};
        const char* out[] = {"stems"};
        const auto result = session.Run({}, in, &value, 1, out, 1);
        if (result[0].GetTensorTypeAndShapeInfo().GetElementCount() != 8u * kSegment) throw std::runtime_error("Modelo no compatible");
        const float* data = result[0].GetTensorData<float>();
        for (std::size_t i = 0; i < count; ++i) {
            float w = 1.0f;
            if (p > 0) w = std::min(w, (static_cast<float>(i) + 0.5f) / kOverlap);
            if (p + 1 < pieces) w = std::min(w, (static_cast<float>(kSegment - i) - 0.5f) / kOverlap);
            weight[start + i] += w;
            for (std::size_t s = 0; s < 3; ++s)
                for (std::size_t c = 0; c < 2; ++c)
                    stems[s][c][start + i] += w * data[(static_cast<std::size_t>(wanted[s]) * 2 + c) * kSegment + i];
        }
        say("progreso " + juce::String(p + 1) + " " + juce::String(pieces));
    }
    for (auto& s : stems)
        for (auto& c : s) {
            for (std::size_t i = 0; i < total; ++i) c[i] /= std::max(1.0e-6f, weight[i]);
            if (convert) c = resample(c, kModelRate / track.sampleRate, frames);
        }

    // Seis canales a la mitad de nivel (Stems::kScale), para que ningún pico se recorte.
    const auto temporary = destination.getSiblingFile(destination.getFileName() + ".parcial");
    temporary.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = temporary.createOutputStream();
    if (stream == nullptr) throw std::runtime_error("No se puede escribir en la carpeta de stems");
    auto writer = juce::FlacAudioFormat().createWriterFor(stream, juce::AudioFormatWriterOptions()
        .withSampleRate(track.sampleRate).withNumChannels(6).withBitsPerSample(16).withQualityOptionIndex(3));
    if (writer == nullptr) throw std::runtime_error("No se ha podido crear el archivo de stems");
    juce::AudioBuffer<float> block(6, 4096);
    for (std::size_t start = 0; start < frames; start += 4096) {
        const auto count = static_cast<int>(std::min<std::size_t>(4096, frames - start));
        for (int c = 0; c < 6; ++c)
            for (int i = 0; i < count; ++i) {
                const float v = stems[static_cast<std::size_t>(c / 2)][static_cast<std::size_t>(c % 2)][start + static_cast<std::size_t>(i)];
                block.setSample(c, i, std::isfinite(v) ? juce::jlimit(-0.999f, 0.999f, 0.5f * v) : 0.0f);
            }
        if (!writer->writeFromAudioSampleBuffer(block, 0, count)) throw std::runtime_error("No se ha podido escribir: revisa el espacio en disco");
    }
    writer.reset();
    destination.deleteFile();
    if (!temporary.moveFileTo(destination)) throw std::runtime_error("No se han podido guardar los stems");
}
} // namespace

int main(int argc, char** argv) {
#if JUCE_WINDOWS
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); // el audio va primero
    juce::ignoreUnused(argc, argv);
    juce::StringArray arguments; // en UTF-16: los nombres de las canciones llevan tildes
    int count = 0;
    if (auto* const wide = CommandLineToArgvW(GetCommandLineW(), &count)) {
        for (int i = 1; i < count; ++i) arguments.add(juce::String(wide[i]));
        LocalFree(wide);
    }
#else
    juce::StringArray arguments;
    for (int i = 1; i < argc; ++i) arguments.add(juce::String::fromUTF8(argv[i]));
#endif
    const auto file = [&](int i) { return juce::File::getCurrentWorkingDirectory().getChildFile(arguments[i]); };
    try {
        if (arguments.size() == 3 && arguments[0] == "--preparar") prepare(file(1), file(2));
        else if (arguments.size() == 4 && arguments[0] == "--separar") separate(file(1), file(2), file(3));
        else throw std::runtime_error("Uso: vynl_stems --separar modelo cancion salida | --preparar modelo destino");
        say("listo");
        return 0;
    } catch (const std::bad_alloc&) {
        say("error No hay memoria suficiente");
    } catch (const std::exception& e) {
        say("error " + juce::String::fromUTF8(e.what()));
    }
    return 1;
}
