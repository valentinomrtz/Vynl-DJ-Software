#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <functional>
#include <memory>
#include "services/TraktorCollection.h"
#include "vynl/Track.h"
#include "vynl/Waveform.h"

constexpr int kDetailFramesPerPoint = 128;

struct LoadedTrack {
    LocalTrack meta;
    double sampleRate = 0.0;
    std::int64_t frames = 0;
    double traktorOffsetMs = 0.0; // lo que hay que sumar a los tiempos de Traktor
    float autoGain = 0.0f;                 // dB, para igualar el volumen con las demás
    std::vector<std::int64_t> attacks;     // para afinar la rejilla
    vynl::Waveform detail;
    vynl::Waveform overview;
};

struct LoadResult {
    std::unique_ptr<const vynl::Track> audio;
    std::shared_ptr<const LoadedTrack> info;
    juce::String error; // vacío si todo ha ido bien
};

// Decodifica y analiza archivos fuera del hilo de audio y de la interfaz.
class TrackLoader {
public:
    using Callback = std::function<void(LoadResult)>;

    TrackLoader();
    ~TrackLoader();

    // El callback llega en el hilo de mensajes.
    void load(const LocalTrack& track, Callback callback);
    LoadResult decode(const juce::File& file); // en el hilo que llama
    juce::String wildcard() const { return formats_.getWildcardForAllFormats(); }

private:
    juce::AudioFormatManager formats_;
    juce::ThreadPool pool_;
};
