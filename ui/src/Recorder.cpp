#include "Recorder.h"

juce::String Recorder::start(const juce::File& folder, double sampleRate) {
    stop();
    if (const auto made = folder.createDirectory(); made.failed())
        return juce::String::fromUTF8("No se puede crear la carpeta de grabaciones: ") + made.getErrorMessage();
    file_ = folder.getNonexistentChildFile("VYNL " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %H.%M"), ".wav");
    std::unique_ptr<juce::OutputStream> stream = file_.createOutputStream();
    if (stream == nullptr) return "No se puede escribir en " + folder.getFullPathName();
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(sampleRate).withNumChannels(2).withBitsPerSample(24));
    if (writer == nullptr) {
        stream.reset();
        file_.deleteFile(); // recién creado y vacío
        return juce::String::fromUTF8("No se ha podido empezar la grabación");
    }
    // Cuatro segundos de margen por si el disco se retrasa.
    auto threaded = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(writer.release(), disk_, static_cast<int>(4.0 * sampleRate));
    // Cada cinco segundos el archivo queda completo: un cuelgue no se lleva la sesión.
    threaded->setFlushInterval(static_cast<int>(5.0 * sampleRate));
    rate_ = sampleRate;
    frames_ = 0;
    lost_ = false;
    const juce::SpinLock::ScopedLockType lock(lock_);
    writer_ = std::move(threaded);
    active_ = true;
    return {};
}

void Recorder::stop() {
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> finished;
    {
        const juce::SpinLock::ScopedLockType lock(lock_);
        active_ = false;
        finished = std::move(writer_);
    }
    // Aquí, ya sin el cerrojo, se escribe lo que falte.
}

void Recorder::write(const float* const* channels, int frames) noexcept {
    const juce::SpinLock::ScopedTryLockType lock(lock_);
    if (!lock.isLocked() || writer_ == nullptr) return;
    if (writer_->write(channels, frames)) frames_ += frames;
    else lost_ = true;
}
