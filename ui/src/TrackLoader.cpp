#include "TrackLoader.h"
#include "Language.h"
#include <array>
#include <cmath>
#include <new>
#include <string_view>
#include "vynl/Attacks.h"
#include "vynl/Loudness.h"

namespace {
constexpr int kOverviewPoints = 2000;
// El track se guarda entero en memoria: una hora a 44,1 kHz ocupa ya unos 1,3 GB.
constexpr double kMaxSeconds = 60.0 * 60.0;
constexpr int kReadBlock = 1152; // una trama de MP3

// La primera trama de muchos MP3 no es audio, sino una cabecera "Xing" o "Info". Traktor la
// cuenta como silencio y JUCE la salta: sus tiempos se llevan una trama (docs/rejilla.md).
bool startsWithInfoFrame(const juce::File& file) {
    juce::FileInputStream in(file);
    juce::uint8 id3[10]{};
    if (!in.openedOk() || in.read(id3, 10) != 10) return false;
    const bool tagged = id3[0] == 'I' && id3[1] == 'D' && id3[2] == '3';
    in.setPosition(tagged ? 10 + ((id3[6] & 127) << 21 | (id3[7] & 127) << 14 | (id3[8] & 127) << 7 | (id3[9] & 127)) : 0);
    std::array<char, 3000> data{};
    const int size = in.read(data.data(), static_cast<int>(data.size()));
    const std::string_view text(data.data(), static_cast<size_t>(std::max(0, size)));
    return text.find("Xing") != std::string_view::npos || text.find("Info") != std::string_view::npos;
}
}

TrackLoader::TrackLoader() : pool_(juce::ThreadPoolOptions{}.withThreadName("Carga de tracks")
                                                            .withNumberOfThreads(1)) {
    formats_.registerBasicFormats();
}

TrackLoader::~TrackLoader() { pool_.removeAllJobs(true, -1); }

void TrackLoader::load(const LocalTrack& meta, Callback callback) {
    pool_.addJob([this, meta, callback = std::move(callback)] {
        auto result = std::make_shared<LoadResult>();
        try {
            *result = decode(meta.file);
            if (result->info != nullptr) {
                auto info = std::make_shared<LoadedTrack>(*result->info);
                info->meta = meta;
                if (meta.title.isEmpty()) info->meta.title = meta.file.getFileNameWithoutExtension();
                result->info = std::move(info);
            }
        } catch (const std::bad_alloc&) {
            *result = {};
            result->error = tr("No hay memoria suficiente para cargar ") + meta.file.getFileName();
        }
        juce::MessageManager::callAsync([result, callback] { callback(std::move(*result)); });
    });
}

LoadResult TrackLoader::decode(const juce::File& file) {
    const auto fail = [&file](const char* reason) {
        LoadResult r;
        r.error = file.getFileName() + ": " + tr(reason);
        return r;
    };

    if (!file.existsAsFile()) return fail("el archivo no existe");
    const std::unique_ptr<juce::AudioFormatReader> reader(formats_.createReaderFor(file));
    if (reader == nullptr) return fail("formato no reconocido o archivo dañado");
    if (reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0 || reader->numChannels < 1)
        return fail("no contiene audio");
    // WAV y AIFF no comprimen: si la cabecera promete más de lo que ocupa el archivo, está cortado.
    std::int64_t length = reader->lengthInSamples;
    if (file.hasFileExtension("wav;aif;aiff") && reader->bitsPerSample > 0)
        length = std::min<std::int64_t>(length, file.getSize() * 8 / (static_cast<std::int64_t>(reader->bitsPerSample) * reader->numChannels));
    if (length <= 0) return fail("no contiene audio");
    if (static_cast<double>(length) / reader->sampleRate > kMaxSeconds)
        return fail("dura más de una hora y todavía no se admite");

    auto track = std::make_unique<vynl::Track>();
    track->sampleRate = reader->sampleRate;
    const auto total = static_cast<std::size_t>(length);
    track->left.resize(total);
    track->right.resize(total);

    const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
    for (std::int64_t start = 0; start < length; start += kReadBlock) {
        if (job != nullptr && job->shouldExit()) return fail("carga cancelada");
        const auto count = static_cast<int>(
            std::min<std::int64_t>(kReadBlock, length - start));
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
        // Un WAV en coma flotante dañado puede traer NaN, infinitos o valores disparatados.
        for (auto* channel : channels)
            for (int i = 0; i < count; ++i)
                if (!(std::abs(channel[i]) < 64.0f)) channel[i] = 0.0f;
    }

    auto info = std::make_shared<LoadedTrack>();
    info->sampleRate = track->sampleRate;
    info->frames = track->frames();
    if (file.hasFileExtension("mp3") && startsWithInfoFrame(file))
        info->traktorOffsetMs = -1000.0 * kReadBlock / track->sampleRate;
    info->detail = vynl::analyseWaveform(*track, kDetailFramesPerPoint);
    info->overview = vynl::analyseWaveform(
        *track, std::max(1, static_cast<int>(track->frames() / kOverviewPoints)));

    track->attacks = vynl::findAttacks(*track);
    info->attacks = track->attacks;
    info->autoGain = vynl::autoGain(vynl::measureLoudness(*track));

    LoadResult result;
    result.audio = std::move(track);
    result.info = std::move(info);
    return result;
}
