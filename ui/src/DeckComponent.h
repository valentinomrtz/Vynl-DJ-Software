#pragma once
#include "Controls.h"
#include "CueStore.h"
#include "StemService.h"
#include "TrackLoader.h"
#include "WaveformViews.h"
#include "vynl/Engine.h"

class DeckComponent : public juce::Component, public juce::FileDragAndDropTarget,
                      public juce::DragAndDropTarget {
public:
    DeckComponent(vynl::Engine& engine, TrackLoader& loader, CueStore& cues, StemService& stems, int deck);
    ~DeckComponent() override { if (stemRequest_ != nullptr) stemRequest_->cancelled = true; }
    void setOther(const DeckComponent& other) { other_ = &other; }

    void load(const LocalTrack& track);
    void togglePlay();
    void refresh(bool audioRunning); // una vez por fotograma

    void refreshPhase();

    const vynl::DeckState& state() const { return state_; }
    const LocalTrack* track() const { return track_ != nullptr ? &track_->meta : nullptr; }
    double bpmNow() const; // con el tempo aplicado; 0 = desconocido

    std::function<void(const juce::File&)> onFileDropped;
    std::function<void()> onTrackChanged;
    std::function<void(bool)> onKeyLock;
    void setKeyLock(bool on);

    void resized() override;
    void paint(juce::Graphics& g) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override { return files.size() == 1; }
    void filesDropped(const juce::StringArray& files, int, int) override { highlight(false); onFileDropped(juce::File(files[0])); }
    void fileDragEnter(const juce::StringArray&, int, int) override { highlight(true); }
    void fileDragExit(const juce::StringArray&) override { highlight(false); }
    // Canciones arrastradas desde la lista.
    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDropped(const SourceDetails& details) override;
    void itemDragEnter(const SourceDetails&) override { highlight(true); }
    void itemDragExit(const SourceDetails&) override { highlight(false); }
    void paintOverChildren(juce::Graphics& g) override;

private:
    void highlight(bool on) { dropHere_ = on; repaint(); }
    void finishLoad(LoadResult result);
    void confirmLoad();
    void cue(bool down);
    void sync();
    void loop(int beats);
    void hotCue(size_t index);
    void clearHotCue(size_t index);
    void saveHotCues();
    void updateCells();
    void requestStems();
    void stemButton();
    void showStems(const juce::String& text);
    bool requireAudio();
    void showStatus(const juce::String& text, bool isError);
    double beatAt(double frame) const { return (frame - marks_.firstBeat) / marks_.framesPerBeat; }
    void paintHeader(juce::Graphics& g);
    void paintPhase(juce::Graphics& g);

    vynl::Engine& engine_;
    TrackLoader& loader_;
    CueStore& cues_;
    StemService& stems_;
    std::shared_ptr<StemService::Request> stemRequest_; // en curso para el track puesto
    bool stemsReady_ = false;
    juce::uint32 stemsStarted_ = 0;
    const int deck_;
    const bool mirrored_; // el deck B, con el tempo pegado al mezclador
    const DeckComponent* other_ = nullptr;

    std::shared_ptr<const LoadedTrack> track_;
    // Enviado al motor y pendiente de que lo confirme.
    std::shared_ptr<const LoadedTrack> pendingTrack_;
    const void* pendingId_ = nullptr;
    unsigned rejectedSeen_ = 0;
    vynl::DeckState state_;
    WaveMarks marks_;
    int loopBeats_ = 0;
    bool audioRunning_ = false, releasePending_ = false, loading_ = false;
    juce::String status_, shownTime_;
    bool statusIsError_ = false, dropHere_ = false;
    juce::uint32 statusUntil_ = 0; // 0 = no caduca
    int shownBeat_ = -1;
    float shownPhase_ = 0.0f;

    WaveformView detail_, overview_;
    Cell play_, cue_, sync_, keyLock_;
    std::array<Cell, 5> loops_;
    std::array<Cell, 8> hotCues_;
    Fader tempo_;
    Cell stemButton_;
    std::array<std::unique_ptr<StemCell>, vynl::kStems> stemCells_;
    juce::Rectangle<int> stemRow_, header_, phase_, tempoText_;
};
