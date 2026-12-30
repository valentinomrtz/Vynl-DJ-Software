#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>
#include <array>
#include <functional>
#include <memory>
#include <vector>

// Hercules DJ Control MP3 e2 (docs/controladoras.md). Traduce sus mensajes MIDI a órdenes;
// no sabe nada de la interfaz. Todo se entrega en el hilo de mensajes.
class HerculesMp3e2 : private juce::MidiInputCallback, private juce::AsyncUpdater {
public:
    // Botones, por número de nota; mandos con recorrido, por número de mando (docs/controladoras.md).
    std::function<void(int note, bool down)> onButton;
    std::function<void(int number, float position)> onKnob; // 0 a 1; el centro es exactamente 0.5
    std::function<void(int deck, int steps)> onJog, onPitch;
    std::function<void(bool connected, const juce::String& error)> onConnection;

    ~HerculesMp3e2() override;
    void start(); // busca el aparato ahora y cada vez que se conecte o desconecte algo
    bool connected() const { return input_ != nullptr; }
    void handle(const juce::MidiMessage& message); // hilo de mensajes

    // Solo envía lo que cambia.
    void light(int note, bool on);

private:
    void look();
    void close();
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override;
    void handleAsyncUpdate() override;

    std::unique_ptr<juce::MidiInput> input_;
    std::unique_ptr<juce::MidiOutput> output_;
    juce::uint32 connectedAt_ = 0;
    juce::String id_, failedId_;
    juce::MidiDeviceListConnection list_;
    juce::CriticalSection lock_; // entre el hilo MIDI y el de mensajes; el audio no lo toca
    std::vector<juce::MidiMessage> pending_;
    std::array<int, 128> lights_{}; // 0 = desconocido, 1 = apagada, 2 = encendida
    std::unique_ptr<juce::FileOutputStream> log_; // variable VYNL_MIDI_LOG, para aprender qué envía
};
