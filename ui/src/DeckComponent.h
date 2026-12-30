#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "TrackLoader.h"
#include "WaveformViews.h"
#include "vynl/Engine.h"

// Botón que avisa al pulsar y al soltar: el cue necesita las dos cosas.
class HoldButton : public juce::TextButton {
public:
    using juce::TextButton::TextButton;
    std::function<void(bool down)> onHold;

private:
    void buttonStateChanged() override;
    bool held_ = false;
};

class DeckComponent : public juce::Component, public juce::FileDragAndDropTarget {
public:
    DeckComponent(vynl::Engine& engine, TrackLoader& loader, int deck);

    void loadFile(const juce::File& file);
    void togglePlay();
    void refresh(bool audioRunning); // una vez por fotograma

    void resized() override;
    void paint(juce::Graphics& g) override;
    void lookAndFeelChanged() override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override { return files.size() == 1; }
    void filesDropped(const juce::StringArray& files, int, int) override { loadFile(files[0]); }

private:
    void chooseFile();
    void finishLoad(LoadResult result);
    void confirmLoad();
    void cue(bool down);
    bool requireAudio();
    void showStatus(const juce::String& text, bool isError);

    vynl::Engine& engine_;
    TrackLoader& loader_;
    const int deck_;
    std::shared_ptr<const LoadedTrack> track_;
    // Enviado al motor y pendiente de que lo confirme.
    std::shared_ptr<const LoadedTrack> pendingTrack_;
    const void* pendingId_ = nullptr;
    unsigned rejectedSeen_ = 0;
    vynl::DeckState state_;
    bool audioRunning_ = false;
    bool releasePending_ = false;
    float meter_ = 0.0f;
    bool loading_ = false;
    bool statusIsError_ = false;

    juce::Label title_, time_, status_, tempoText_, volumeText_;
    WaveformView detail_{WaveformView::Mode::detail};
    WaveformView overview_{WaveformView::Mode::overview};
    juce::TextButton load_, play_, pfl_;
    HoldButton cue_;
    juce::Slider tempo_, volume_;
    juce::Rectangle<int> meterArea_;
    std::unique_ptr<juce::FileChooser> chooser_;
};
