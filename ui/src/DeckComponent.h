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

    // Para la pantalla y las controladoras.
    void cue(bool down);
    void sync();
    void loop(int beats);
    void hotCue(size_t index);
    void clearHotCue(size_t index);
    bool hasHotCue(size_t index) const { return track_ != nullptr && marks_.hotCues[index] >= 0.0; }
    int loopBeats() const { return state_.looping ? loopBeats_ : 0; }
    bool stemOn(size_t index) const { return stemsReady_ && stemCells_[index]->getValue() > 0.0; }
    void setTempoRange(double percent);
    void nudgeTempo(double percent) { tempo_.setValue(tempo_.getValue() + percent, juce::sendNotificationSync); }
    void bend(int direction); // mientras se mantiene: -1 frena, 1 acelera, 0 suelta
    void jog(double seconds); // sonando adelanta o atrasa la mezcla; en pausa mueve la canción
    void skip(double seconds); // se mueve por la canción aunque suene
    void jumpBeats(int beats);
    void toggleKeyLock();
    bool keyLocked() const { return keyLock_.getToggleState(); }
    void toggleStem(size_t index);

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
    void applyTempo();
    void advanceJog();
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
    // Empujón del jog: segundos de canción que faltan por ganar o perder.
    double jogDebt_ = 0.0, jogBend_ = 0.0, heldBend_ = 0.0;
    juce::uint32 jogTime_ = 0;
    double seekTarget_ = 0.0; // los pasos seguidos se suman aunque el audio aún no haya saltado
    juce::uint32 seekTime_ = 0;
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
