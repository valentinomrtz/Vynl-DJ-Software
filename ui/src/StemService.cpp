#include "StemService.h"
#include <thread>
#include "TrackLoader.h"

namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
constexpr juce::int64 kMinFreeSpace = 1'000'000'000;
}

StemService::~StemService() {
    closing_ = true;
    workPool_.removeAllJobs(true, -1);
    readPool_.removeAllJobs(true, -1);
}

juce::File StemService::cacheFor(const juce::File& song) const {
    // Si la canción cambia de sitio o de contenido, se vuelve a separar.
    const auto id = song.getFullPathName() + "|" + juce::String(song.getSize()) + "|" + juce::String(song.getLastModificationTime().toMilliseconds());
    return cache_.getChildFile(juce::String::toHexString(id.hashCode64()) + ".flac");
}

void StemService::request(const juce::File& song, std::int64_t frames, std::shared_ptr<Request> request) {
    const auto destination = cacheFor(song);
    const bool ready = destination.existsAsFile();
    (ready ? readPool_ : workPool_).addJob([this, song, frames, request, destination] {
        juce::String error;
        auto result = std::make_shared<Result>();
        if (!request->cancelled && !closing_) {
            if (!destination.existsAsFile()) error = separate(song, destination, request);
            if (error.isEmpty() && frames != kOnlyPrepare && !request->cancelled && !closing_) {
                try {
                    *result = read(destination, frames);
                } catch (const std::bad_alloc&) {
                    error = "No hay memoria suficiente para los stems";
                }
                if (result->stems == nullptr && error.isEmpty()) {
                    destination.deleteFile(); // copia propia y dañada: se rehace al pedirla
                    error = utf8("Los stems guardados no servían. Vuelve a separarlos");
                }
            }
        }
        if (closing_) return;
        juce::MessageManager::callAsync([request, result, error] {
            request->onDone(request->cancelled ? Result{} : std::move(*result), request->cancelled ? juce::String() : error);
        });
    });
}

juce::String StemService::separate(const juce::File& song, const juce::File& destination, const std::shared_ptr<Request>& request) {
    if (cache_.createDirectory().failed()) return "No se puede crear la carpeta de stems";
    if (cache_.getBytesFreeOnVolume() < kMinFreeSpace) return "Queda poco disco para guardar los stems";
    juce::ChildProcess process;
    if (!process.start(juce::StringArray{separator().getFullPathName(), "--separar", model().getFullPathName(),
                                         song.getFullPathName(), destination.getFullPathName()}, juce::ChildProcess::wantStdOut))
        return "No se ha podido abrir el separador";
    // La lectura espera a que haya datos: otro hilo vigila si hay que cancelar.
    std::atomic<bool> finished{false};
    std::thread watch([&] {
        while (!finished) {
            if (closing_ || request->cancelled) {
                process.kill();
                return;
            }
            juce::Thread::sleep(50);
        }
    });
    juce::String error;
    bool done = false;
    std::string line;
    char c = 0;
    while (process.readProcessOutput(&c, 1) == 1) {
        if (c != '\n') {
            if (c != '\r') line += c;
            continue;
        }
        const auto text = juce::String::fromUTF8(line.c_str());
        line.clear();
        if (text == "listo") done = true;
        if (text.startsWith("error ")) error = text.substring(6);
        if (text.startsWith("progreso ") && !closing_) {
            const auto parts = juce::StringArray::fromTokens(text, " ", "");
            juce::MessageManager::callAsync([request, now = parts[1].getIntValue(), total = parts[2].getIntValue()] {
                if (!request->cancelled) request->onProgress(now, total);
            });
        }
    }
    finished = true;
    watch.join();
    if (closing_ || request->cancelled) {
        destination.getSiblingFile(destination.getFileName() + ".parcial").deleteFile();
        return {};
    }
    if (error.isNotEmpty()) return error;
    return done ? juce::String() : utf8("El separador se ha cerrado antes de acabar");
}

StemService::Result StemService::read(const juce::File& file, std::int64_t frames) {
    juce::FlacAudioFormat flac;
    const std::unique_ptr<juce::AudioFormatReader> reader(flac.createReaderFor(file.createInputStream().release(), true));
    if (reader == nullptr || reader->numChannels != 6 || reader->lengthInSamples != frames) return {};
    auto stems = std::make_unique<vynl::Stems>();
    for (auto& s : stems->data) s.resize(static_cast<size_t>(2 * frames));
    constexpr int size = 8192;
    juce::AudioBuffer<float> block(6, size);
    for (std::int64_t start = 0; start < frames; start += size) {
        const int count = static_cast<int>(std::min<std::int64_t>(size, frames - start));
        if (!reader->read(block.getArrayOfWritePointers(), 6, start, count)) return {};
        for (int ch = 0; ch < 6; ++ch) {
            auto& target = stems->data[static_cast<size_t>(ch / 2)];
            const float* in = block.getReadPointer(ch);
            for (int i = 0; i < count; ++i)
                target[static_cast<size_t>(2 * (start + i) + ch % 2)] = static_cast<std::int16_t>(juce::roundToInt(juce::jlimit(-1.0f, 1.0f, in[i]) * 32767.0f));
        }
    }
    auto waves = std::make_shared<const vynl::StemWaves>(vynl::analyseStems(*stems, reader->sampleRate, kDetailFramesPerPoint));
    return {std::move(stems), std::move(waves)};
}
