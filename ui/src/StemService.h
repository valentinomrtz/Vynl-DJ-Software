#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <functional>
#include <memory>
#include "vynl/Stems.h"

// Pide los stems al separador (proceso aparte, docs/stems.md) y los guarda para la próxima vez.
class StemService {
public:
    struct Request {
        std::atomic<bool> cancelled{false};
        // En el hilo de mensajes.
        std::function<void(int done, int total)> onProgress;
        std::function<void(std::unique_ptr<vynl::Stems>, juce::String error)> onDone; // sin error ni stems: cancelado
    };

    StemService(const juce::File& tools, const juce::File& cache) : tools_(tools), cache_(cache) {}
    ~StemService();

    bool available() const { return separator().existsAsFile() && model().existsAsFile(); }
    bool cached(const juce::File& song) const { return cacheFor(song).existsAsFile(); }
    // frames: los del track cargado; si no coinciden, no sirven.
    void request(const juce::File& song, std::int64_t frames, std::shared_ptr<Request> request);
    juce::File cacheFor(const juce::File& song) const;

private:
    juce::File separator() const { return tools_.getChildFile("vynl_stems" + juce::String(JUCE_WINDOWS ? ".exe" : "")); }
    juce::File model() const { return tools_.getChildFile("htdemucs.onnx"); }
    juce::String separate(const juce::File& song, const juce::File& destination, const std::shared_ptr<Request>& request);
    static std::unique_ptr<vynl::Stems> read(const juce::File& file, std::int64_t frames);

    juce::File tools_, cache_;
    std::atomic<bool> closing_{false};
    // Leer lo guardado no espera a la separación en curso.
    juce::ThreadPool readPool_{juce::ThreadPoolOptions{}.withThreadName("Leer stems").withNumberOfThreads(1)};
    juce::ThreadPool workPool_{juce::ThreadPoolOptions{}.withThreadName("Separar stems").withNumberOfThreads(1)};
};
