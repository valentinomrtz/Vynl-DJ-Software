#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_opengl/juce_opengl.h>
#include "Controls.h"
#include "DeckComponent.h"
#include "FxComponent.h"
#include "HerculesMp3e2.h"
#include "History.h"
#include "MixerComponent.h"
#include "Recorder.h"
#include "SettingsComponent.h"
#include "SourcesComponent.h"
#include "Theme.h"

class MainComponent : public juce::Component,
                      public juce::DragAndDropContainer,
                      private juce::AudioIODeviceCallback,
                      private juce::ChangeListener,
                      private juce::Timer {
public:
    explicit MainComponent(juce::PropertiesFile& settings, theme::Look& look);
    ~MainComponent() override;

    void refresh(); // una vez por fotograma
    void loadFile(int deck, const juce::File& file) { decks_[deck]->load(sources_.describe(file)); }

    HerculesMp3e2& controller() { return hercules_; }
    SettingsComponent& settingsPanel() { return panel_; }

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs,
                                          int outputCount, int frames,
                                          const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override { audioRunning_ = false; }
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void openAudio();
    void connectController();
    void run(const Binding& binding, bool down);
    void turn(int control, const Binding& binding, float position);
    juce::Slider* sliderFor(const Binding& binding);
    bool lit(const Binding& binding) const;
    void updateLights();
    void updateHistory();
    void prepareStems(std::vector<juce::File> songs);
    void prepareNext();
    void showSettings(bool on);
    void updateRouting();
    void chooseOutputs();
    void showDevice(const juce::String& text, bool failed);

    void apply(const juce::String& key); // un ajuste recién cambiado
    void setView(int view);
    bool lowScreen() const { return getHeight() < 720; } // los efectos se abren con un botón
    void placeFx(juce::Rectangle<int>& area); // entre los decks y la lista
    void layoutDecks(juce::Rectangle<int> area, int mixer);
    void toggleRecording();
    void stopRecording(const juce::String& reason = {});
    void checkRecording();
    void notice(const juce::String& text, bool failed);

    juce::PropertiesFile& settings_;
    theme::Look& look_;
    vynl::Engine engine_;
    TrackLoader loader_;
    CueStore cues_;
    GridStore grids_;
    History history_;
    struct Heard { // lo que lleva sonando cada canción puesta
        const void* track = nullptr;
        juce::Time since;
        double seconds = 0.0;
        bool noted = false;
    };
    std::array<Heard, 2> heard_;
    juce::uint32 heardTime_ = 0;
    juce::AudioDeviceManager devices_;
    StemService stems_;
    juce::OwnedArray<DeckComponent> decks_;

    FxComponent fx_;
    MixerComponent mixer_;
    Knob master_, cueGain_, cueMix_;
    Cell split_, adjust_, record_, openFx_;
    bool fxWanted_ = true;  // la distribución y los ajustes los enseñan
    int fxActive_ = 0;      // los que marca el botón
    juce::uint32 noticeUntil_ = 0;
    juce::String deviceText_, clock_;
    bool deviceFailed_ = false;
    std::array<ViewButton, 4> views_{ViewButton(0), ViewButton(1), ViewButton(2), ViewButton(3)};
    int view_ = 0;
    struct Hold { double last = -1.0, sent = -1.0; const juce::Slider* slider = nullptr; };
    std::map<int, Hold> holds_; // dónde está cada mando físico
    bool softTakeover_ = true;
    int maxFps_ = 0;
    double lastFrame_ = 0.0;
    SourcesComponent sources_;
    std::vector<juce::File> toPrepare_;
    size_t prepared_ = 0;
    std::shared_ptr<StemService::Request> preparing_;
    juce::String deviceError_;
    juce::String deviceId_; // tipo y nombre del último dispositivo abierto
    std::atomic<bool> audioRunning_{false};
    std::atomic<double> sampleRate_{48000.0};
    Recorder recorder_;
    juce::AudioBuffer<float> recording_{2, 8192}; // copia del máster de cada bloque
    juce::SpinLock engineLock_; // solo intentos: el audio nunca espera
    juce::Path logo_;
    juce::Rectangle<int> deviceArea_, clockArea_;
    HerculesMp3e2 hercules_;
    ControllerMap map_;
    SettingsComponent panel_;
    std::map<int, Binding> pressed_; // al soltar se deshace lo que se pulsó, aunque haya cambiado el reparto
    enum class JogMode { mix, scratch, search } jogMode_ = JogMode::mix;
    bool layer_ = false;
    double jogRows_ = 0.0; // giro acumulado al recorrer la lista
    juce::uint32 lightsUntil_ = 0; // probando las luces
    juce::OpenGLContext gpu_; // dibuja la ventana con la tarjeta gráfica
    juce::VBlankAttachment vblank_;
};
