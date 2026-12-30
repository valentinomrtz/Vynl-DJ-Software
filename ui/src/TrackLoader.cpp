#include "TrackLoader.h"
#include <cmath>
#include <new>

namespace {
constexpr int kDetailFrames = 128;
constexpr int kOverviewPoints = 2000;
// El track se guarda entero en memoria: una hora a 44,1 kHz ocupa ya unos 1,3 GB.
constexpr double kMaxSeconds = 60.0 * 60.0;
constexpr int kReadBlock = 1152; // una trama de MP3
}

TrackLoader::TrackLoader() : pool_(juce::ThreadPoolOptions{}.withThreadName("Carga de tracks")
                                                            .withNumberOfThreads(1)) {
    formats_.registerBasicFormats();
}

TrackLoader::~TrackLoader() { pool_.removeAllJobs(true, -1); }

void TrackLoader::load(const juce::File& file, Callback callback) {
    pool_.addJob([this, file, callback = std::move(callback)] {
        auto result = std::make_shared<LoadResult>();
        try {
            *result = decode(file);
        } catch (const std::bad_alloc&) {
            *result = {};
            result->error = juce::String::fromUTF8("No hay memoria suficiente para cargar ") + file.getFileName();
        }
        juce::MessageManager::callAsync([result, callback] { callback(std::move(*result)); });
    });
}

LoadResult TrackLoader::decode(const juce::File& file) {
    const auto fail = [&file](const char* reason) {
        LoadResult r;
        r.error = file.getFileName() + ": " + juce::String::fromUTF8(reason);
        return r;
    };

    if (!file.existsAsFile()) return fail("el archivo no existe");
    const std::unique_ptr<juce::AudioFormatReader> reader(formats_.createReaderFor(file));
    if (reader == nullptr) return fail("formato no reconocido o archivo dañado");
    if (reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0 || reader->numChannels < 1)
        return fail("no contiene audio");
    if (static_cast<double>(reader->lengthInSamples) / reader->sampleRate > kMaxSeconds)
        return fail("dura más de una hora y todavía no se admite");

    auto track = std::make_unique<vynl::Track>();
    track->sampleRate = reader->sampleRate;
    const auto total = static_cast<std::size_t>(reader->lengthInSamples);
    track->left.resize(total);
    track->right.resize(total);

    const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
    for (std::int64_t start = 0; start < reader->lengthInSamples; start += kReadBlock) {
        if (job != nullptr && job->shouldExit()) return fail("carga cancelada");
        const auto count = static_cast<int>(
            std::min<std::int64_t>(kReadBlock, reader->lengthInSamples - start));
        float* channels[] = {track->left.data() + start, track->right.data() + start};
        juce::AudioBuffer<float> view(channels, 2, count);
        // Un archivo mono se copia a los dos canales.
        if (!reader->read(&view, 0, count, start, true, true)) {
            // Sin cabecera de duración, JUCE estima la de un MP3 y puede pasarse:
            // el audio termina en la última trama leída.
            if (start == 0 || !file.hasFileExtension("mp3")) return fail("error al leer el audio");
            track->left.resize(static_cast<std::size_t>(start));
            track->right.resize(static_cast<std::size_t>(start));
            break;
        }
        // Un WAV en coma flotante puede traer NaN o infinitos.
        for (auto* channel : channels)
            for (int i = 0; i < count; ++i)
                if (!std::isfinite(channel[i])) channel[i] = 0.0f;
    }

    auto info = std::make_shared<LoadedTrack>();
    info->title = file.getFileNameWithoutExtension();
    info->sampleRate = track->sampleRate;
    info->frames = track->frames();
    info->detail = vynl::analyseWaveform(*track, kDetailFrames);
    info->overview = vynl::analyseWaveform(
        *track, std::max(1, static_cast<int>(track->frames() / kOverviewPoints)));

    LoadResult result;
    result.audio = std::move(track);
    result.info = std::move(info);
    return result;
}
