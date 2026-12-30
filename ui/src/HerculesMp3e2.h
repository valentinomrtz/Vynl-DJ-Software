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
    enum class Button { play, cue, sync, keyLock, headphones, load, bendDown, bendUp, back, forward,
                        pad1, pad2, pad3, pad4, pad5, pad6, pad7, pad8 };
    enum class Pot { volume, high, mid, low };
    enum class Global { nextTrack, previousTrack, folder, files, search, shift };

    std::function<void(int deck, Button, bool down)> onButton;
    std::function<void(Global, bool down)> onGlobal;
    std::function<void(int deck, Pot, float position)> onPot; // 0 a 1; el centro es exactamente 0.5
    std::function<void(float position)> onCrossfader;
    std::function<void(int deck, int steps)> onJog, onPitch;
    std::function<void(bool connected, const juce::String& error)> onConnection;

    ~HerculesMp3e2() override;
    void start(); // busca el aparato ahora y cada vez que se conecte o desconecte algo
    bool connected() const { return input_ != nullptr; }
    void handle(const juce::MidiMessage& message); // hilo de mensajes

    // Solo envía lo que cambia.
    void light(int deck, Button button, bool on) { light(noteFor(deck, button), on); }
    void light(Global button, bool on);

private:
    static int noteFor(int deck, Button button);
    void light(int note, bool on);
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
