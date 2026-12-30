#pragma once
#include <juce_audio_formats/juce_audio_formats.h>

// Graba el máster en WAV de 24 bits. Escribe en disco desde su propio hilo.
class Recorder {
public:
    Recorder() { disk_.startThread(); }
    ~Recorder() { stop(); }

    // Devuelve el error, o un texto vacío si ha empezado.
    juce::String start(const juce::File& folder, double sampleRate);
    void stop(); // termina de escribir y cierra el archivo

    bool active() const { return active_; }
    double seconds() const { return static_cast<double>(frames_) / rate_; }
    double sampleRate() const { return rate_; }
    bool lostAudio() const { return lost_; } // el disco no dio abasto
    const juce::File& file() const { return file_; }

    void write(const float* const* channels, int frames) noexcept; // hilo de audio

private:
    juce::TimeSliceThread disk_{"Grabacion"};
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer_;
    juce::SpinLock lock_; // el audio solo lo intenta; se toma al empezar y al parar
    std::atomic<bool> active_{false}, lost_{false};
    std::atomic<juce::int64> frames_{0};
    double rate_ = 48000.0;
    juce::File file_;
};
