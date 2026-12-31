#pragma once
#include "Controls.h"
#include "CueStore.h"
#include "GridStore.h"
#include "StemService.h"
#include "TrackLoader.h"
#include "WaveformViews.h"
#include "vynl/Engine.h"
#include "vynl/Key.h"

// Zona pulsable sobre un dato de la cabecera: solo dibuja la marca de que se abre.
class HeaderTap : public juce::Button {
public:
    HeaderTap() : juce::Button({}) { setWantsKeyboardFocus(false); }
    void paintButton(juce::Graphics& g, bool over, bool) override {
        const auto area = getLocalBounds().toFloat();
        g.setColour(getToggleState() ? theme::text : over ? theme::dimText : theme::faintText);
        g.fillRect(area.withTop(area.getBottom() - 2.0f));
    }
};

// Qué partes del deck se ven y dónde va su onda, según la distribución de la pantalla.
struct DeckView {
    enum class Wave { inside, outside, none };
    Wave wave = Wave::inside;
    bool transport = true, pads = true, tempo = true;
};

class DeckComponent;

// La onda ampliada con sus botones. Puede ir dentro del deck o suelta, a todo el ancho.
class WavePane : public juce::Component, public juce::FileDragAndDropTarget, public juce::DragAndDropTarget {
public:
    WavePane(DeckComponent& deck, WaveformView& wave, Cell& out, Cell& in);
    void setAlone(bool alone) { alone_ = alone; resized(); }
    void resized() override;
    void paint(juce::Graphics& g) override;
    // Soltar una canción aquí es soltarla en el deck.
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDropped(const SourceDetails& details) override;
    void itemDragEnter(const SourceDetails& details) override;
    void itemDragExit(const SourceDetails& details) override;

private:
    DeckComponent& deck_;
    WaveformView& wave_;
    Cell &out_, &in_;
    bool alone_ = false;
};

class DeckComponent : public juce::Component, public juce::FileDragAndDropTarget,
                      public juce::DragAndDropTarget {
public:
    DeckComponent(vynl::Engine& engine, TrackLoader& loader, CueStore& cues, GridStore& grids, StemService& stems, int deck);
    ~DeckComponent() override { if (stemRequest_ != nullptr) stemRequest_->cancelled = true; }
    void setOther(DeckComponent& other) { other_ = &other; }
    void setView(const DeckView& view); // si la onda va fuera, la coloca quien llama
    WavePane& wavePane() { return wavePane_; }
    int index() const { return deck_; }
    int neededHeight() const; // sin contar la onda ampliada
    void languageChanged();

    void load(const LocalTrack& track);
    void togglePlay();
    void refresh(bool audioRunning); // una vez por fotograma

    void refreshPhase();

    // Para la pantalla y las controladoras.
    void cue(bool down);
    void sync();
    void loop(double beats);
    void hotCue(size_t index, bool down = true);
    enum class PadMode { cues, loop, roll, jump, stems, key, grid }; // los dos últimos se abren desde la cabecera
    void setPadMode(PadMode mode);
    void roll(double beats, bool down);
    void loopEdge(bool out);
    void scaleLoop(double factor) { engine_.scaleLoop(deck_, factor); }
    void moveLoop(int direction); // un bucle entero
    void toggleSlip() { engine_.setSlip(deck_, !state_.slip); }
    void toggleReverse() { engine_.setReverse(deck_, !state_.reverse); }
    void censor(bool down) { engine_.censor(deck_, down); }
    void toggleQuantize();
    void setQuantize(bool on);
    bool quantized() const { return quantize_.getToggleState(); }
    void scratch(double seconds);
    void clearHotCue(size_t index);
    bool hasHotCue(size_t index) const { return track_ != nullptr && marks_.hotCues[index] >= 0.0; }
    double loopBeats() const { return state_.looping && marks_.framesPerBeat > 0.0 ? (state_.loopEnd - state_.loopStart) / marks_.framesPerBeat : 0.0; }
    bool loops(double beats) const { return std::abs(loopBeats() - beats) < 0.01; }
    bool loopOpen() const { return loopOpen_; }
    bool stemOn(size_t index) const { return stemsReady_ && stemCells_[index]->getValue() > 0.0; }
    void zoom(double factor) { detail_.zoom(factor); }
    void setZoom(double level) { detail_.setZoom(level); updateZoom(); }
    double zoomLevel() const { return detail_.zoomLevel(); }
    void setTempoRange(double percent);
    void nudgeTempo(double percent) { tempo_.setValue(tempo_.getValue() + percent, juce::sendNotificationSync); }
    void bend(int direction); // mientras se mantiene: -1 frena, 1 acelera, 0 suelta
    void jog(double seconds); // sonando adelanta o atrasa la mezcla; en pausa mueve la canción
    void skip(double seconds); // se mueve por la canción aunque suene
    void jumpBeats(int beats);
    void toggleKeyLock();
    bool keyLocked() const { return keyLock_.getToggleState(); }
    void toggleStem(size_t index);
    void swapStem(size_t index); // lo pasa al otro deck, o lo recupera; con cuantizar, en el siguiente golpe
    bool stemsReady() const { return stemsReady_; }
    // Ajustes
    void setTimeLeft(bool left) { timeLeft_ = left; shownTime_.clear(); }
    enum class StartAt { beginning, firstBeat, firstCue };
    void setStartAt(StartAt at) { startAt_ = at; }
    void setAutoStems(bool on) { autoStems_ = on; }
    void setBendAmount(double percent) { bendAmount_ = percent / 100.0; }
    void stemsPrepared(const juce::File& song); // si es la puesta, los carga

    const vynl::DeckState& state() const { return state_; }
    const LocalTrack* track() const { return track_ != nullptr ? &meta_ : nullptr; }
    void shiftKey(int semitones); // respecto a como está
    void matchKey();              // el mínimo cambio para que encaje con el otro deck
    int keyShift() const { return keyShift_; }
    int keyNow() const { return vynl::transpose(meta_.key, keyShift_); }
    void setAutoGain(bool on);
    double bpmNow() const; // con el tempo aplicado; 0 = desconocido

    std::function<void(const juce::File&)> onFileDropped;
    std::function<void()> onTrackChanged;
    std::function<void(const juce::File&, double bpm)> onGridChanged;
    std::function<void()> onStems; // recién separados
    std::function<void(double)> onZoom;
    std::function<void(bool)> onKeyLock, onQuantize;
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
    void updatePads();
    void pad(size_t index, bool down);
    void updateZoom();
    void layoutPads();
    void layoutLoops();
    void gridPad(size_t index);
    void setGridTo(double firstBeat, double bpm); // se guarda al soltar
    void saveGrid();
    void tap();
    void setKeyShift(int semitones);
    void requestStems();
    void stemButton();
    void doSwap(size_t index);
    void showStems(const juce::String& text);
    bool requireAudio();
    void showStatus(const juce::String& text, bool isError);
    double beatAt(double frame) const { return (frame - marks_.firstBeat) / marks_.framesPerBeat; }
    void paintHeader(juce::Graphics& g);
    void paintPhase(juce::Graphics& g);

    vynl::Engine& engine_;
    TrackLoader& loader_;
    CueStore& cues_;
    GridStore& grids_;
    StemService& stems_;
    std::shared_ptr<StemService::Request> stemRequest_; // en curso para el track puesto
    bool stemsReady_ = false, timeLeft_ = true, autoStems_ = false;
    StartAt startAt_ = StartAt::beginning;
    double bendAmount_ = 0.04;
    int pendingSwap_ = -1;
    double swapBeat_ = 0.0; // el golpe en el que se hará
    juce::uint32 stemsStarted_ = 0;
    const int deck_;
    const bool mirrored_; // el deck B, con el tempo pegado al mezclador
    DeckComponent* other_ = nullptr;
    DeckView view_;

    std::shared_ptr<const LoadedTrack> track_;
    LocalTrack meta_; // la del track puesto, con la rejilla corregida
    // Enviado al motor y pendiente de que lo confirme.
    std::shared_ptr<const LoadedTrack> pendingTrack_;
    const void* pendingId_ = nullptr;
    unsigned rejectedSeen_ = 0;
    vynl::DeckState state_;
    WaveMarks marks_;
    bool loopOpen_ = false; // marcada la entrada, falta la salida
    PadMode padMode_ = PadMode::cues;
    int keyShift_ = 0;
    bool autoGain_ = true, gridDirty_ = false;
    int repeatPad_ = -1; // mantenido: se repite
    juce::uint32 repeatAt_ = 0;
    std::vector<double> taps_; // posiciones de los toques, en frames
    juce::uint32 lastTap_ = 0;
    int firstLoop_ = 3, shownLoops_ = 0; // qué largos de bucle se ven
    double lastLoop_ = 0.0;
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
    std::array<Cell, 11> loops_;
    Cell shorter_, longer_, zoomOut_{"-"}, zoomIn_{"+"};
    HeaderTap keyTap_, gridTap_;
    std::array<Cell, 8> hotCues_, pads_;
    std::array<Cell, 5> modes_;
    Cell slip_{"SLIP"}, quantize_{tr("CUANT")}, reverse_{"REV"};
    Fader tempo_;
    Cell stemButton_;
    std::array<std::unique_ptr<StemCell>, vynl::kStems> stemCells_;
    std::array<Cell, vynl::kStems> swaps_;
    WavePane wavePane_{*this, detail_, zoomOut_, zoomIn_};
    juce::Rectangle<int> loopRow_, stemRow_, header_, phase_, tempoText_;
};
