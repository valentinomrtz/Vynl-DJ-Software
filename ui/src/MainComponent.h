#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DeckComponent.h"

class MainComponent : public juce::Component,
                      private juce::AudioIODeviceCallback,
                      private juce::ChangeListener,
                      private juce::Timer {
public:
    explicit MainComponent(juce::PropertiesFile& settings);
    ~MainComponent() override;

    void loadFile(const juce::File& file) { decks_.getFirst()->loadFile(file); }

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs,
                                          int outputCount, int frames,
                                          const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override {}
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void openAudio();
    void showAudioSettings();
    void updateRouting();
    void limitToPhysicalOutputs();

    juce::PropertiesFile& settings_;
    vynl::Engine engine_;
    TrackLoader loader_;
    juce::AudioDeviceManager devices_;
    juce::OwnedArray<DeckComponent> decks_;

    juce::Label deviceText_, masterText_, cueMixText_, cueGainText_;
    juce::Slider master_, cueMix_, cueGain_;
    juce::ToggleButton split_;
    juce::TextButton audio_;
    juce::String deviceError_;
    juce::VBlankAttachment vblank_;
};
