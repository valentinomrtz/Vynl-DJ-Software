#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_opengl/juce_opengl.h>
#include "Controls.h"
#include "DeckComponent.h"
#include "MixerComponent.h"
#include "SourcesComponent.h"
#include "Theme.h"

class MainComponent : public juce::Component,
                      private juce::AudioIODeviceCallback,
                      private juce::ChangeListener,
                      private juce::Timer {
public:
    explicit MainComponent(juce::PropertiesFile& settings, theme::Look& look);
    ~MainComponent() override;

    void loadFile(int deck, const juce::File& file) { decks_[deck]->load(sources_.describe(file)); }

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
    void showAudioSettings();
    void updateRouting();
    void chooseOutputs();
    void refresh();
    void showDevice(const juce::String& text, bool failed);

    void chooseProfile(int index);

    juce::PropertiesFile& settings_;
    theme::Look& look_;
    vynl::Engine engine_;
    TrackLoader loader_;
    CueStore cues_;
    juce::AudioDeviceManager devices_;
    juce::OwnedArray<DeckComponent> decks_;

    MixerComponent mixer_;
    Knob master_, cueGain_, cueMix_;
    Cell split_, audio_;
    juce::String deviceText_, clock_;
    bool deviceFailed_ = false;
    juce::ComboBox profile_;
    SourcesComponent sources_;
    juce::String deviceError_;
    juce::String deviceId_; // tipo y nombre del último dispositivo abierto
    juce::Component::SafePointer<juce::DialogWindow> audioDialog_;
    std::atomic<bool> audioRunning_{false};
    juce::SpinLock engineLock_; // solo intentos: el audio nunca espera
    juce::Path logo_;
    juce::Rectangle<int> deviceArea_, clockArea_;
    juce::OpenGLContext gpu_; // dibuja la ventana con la tarjeta gráfica
    juce::VBlankAttachment vblank_;
};
