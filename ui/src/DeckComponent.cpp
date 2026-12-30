#include "DeckComponent.h"
#include <cmath>
#include <numbers>
#include "SourcesComponent.h"
#include "vynl/Key.h"

namespace {
constexpr std::array<int, 5> kLoopBeats{1, 2, 4, 8, 16};
constexpr double kTempoRange = 10.0; // en %, el inicial

juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

juce::String formatTime(double seconds) {
    const int whole = static_cast<int>(std::max(0.0, seconds));
    return juce::String(whole / 60) + ":" + juce::String(whole % 60).paddedLeft('0', 2);
}
}

DeckComponent::DeckComponent(vynl::Engine& engine, TrackLoader& loader, CueStore& cues, StemService& stems, int deck)
    : engine_(engine), loader_(loader), cues_(cues), stems_(stems), deck_(deck), mirrored_(deck % 2 == 1),
      detail_(WaveformView::Mode::detail, deck), overview_(WaveformView::Mode::overview, deck),
      cue_("CUE", [] { return theme::cue; }), sync_("SYNC"), keyLock_("KEY"),
      tempo_("Tempo " + juce::String(deck == 0 ? "A" : "B"), true,
             [index = static_cast<size_t>(deck) % 2] { return theme::decks[index].main; }, -kTempoRange, 0.0, kTempoRange) {
    setOpaque(true);
    const auto letter = juce::String(deck == 0 ? " A" : " B");
    play_.setTitle("Play" + letter);
    cue_.setTitle("Cue" + letter);
    sync_.setTitle("Sync" + letter);
    keyLock_.setTitle("Bloquear tono" + letter);
    keyLock_.setClickingTogglesState(true);
    keyLock_.onClick = [this] {
        engine_.setKeyLock(deck_, keyLock_.getToggleState());
        if (onKeyLock) onKeyLock(keyLock_.getToggleState());
    };
    play_.setIcon(Cell::Icon::play);
    play_.setFillWhenOn([] { return theme::play; });
    play_.onClick = [this] { togglePlay(); };
    cue_.onHold = [this](bool down) { cue(down); };
    sync_.onClick = [this] { sync(); };
    for (size_t i = 0; i < loops_.size(); ++i) {
        loops_[i].setButtonText(juce::String(kLoopBeats[i]));
        loops_[i].setTitle("Bucle de " + juce::String(kLoopBeats[i]) + letter);
        loops_[i].setFillWhenOn([] { return theme::play; });
        loops_[i].onClick = [this, i] { loop(kLoopBeats[i]); };
        addAndMakeVisible(loops_[i]);
    }
    for (size_t i = 0; i < hotCues_.size(); ++i) {
        hotCues_[i].setTitle("Hot cue " + juce::String(i + 1) + letter);
        hotCues_[i].onHold = [this, i](bool down) { hotCue(i, down); };
        hotCues_[i].onSecondary = [this, i] { clearHotCue(i); };
        addAndMakeVisible(hotCues_[i]);
        pads_[i].onHold = [this, i](bool down) { pad(i, down); };
        pads_[i].setFillWhenOn([] { return theme::play; });
        addChildComponent(pads_[i]);
    }
    const char* modeNames[] = {"CUES", "LOOP", "ROLL", "SALTO", "STEMS"};
    for (size_t i = 0; i < modes_.size(); ++i) {
        modes_[i].setButtonText(modeNames[i]);
        modes_[i].setTitle("Pads " + juce::String(modeNames[i]) + letter);
        modes_[i].onClick = [this, i] { setPadMode(static_cast<PadMode>(i)); };
        addAndMakeVisible(modes_[i]);
    }
    slip_.setTitle("Slip" + letter);
    slip_.setFillWhenOn([] { return theme::play; });
    slip_.onClick = [this] { toggleSlip(); };
    quantize_.setTitle("Cuantizar" + letter);
    quantize_.setFillWhenOn([index = static_cast<size_t>(deck_) % 2] { return theme::decks[index].main; });
    quantize_.onClick = [this] { toggleQuantize(); };
    reverse_.setTitle(utf8("Marcha atrás") + letter);
    reverse_.setFillWhenOn([] { return theme::cue; });
    reverse_.onClick = [this] { toggleReverse(); };
    for (auto* c : {&slip_, &quantize_, &reverse_}) addAndMakeVisible(c);
    const char* names[] = {"BATERÍA", "BAJO", "MELODÍA", "VOZ"};
    for (size_t s = 0; s < stemCells_.size(); ++s) {
        stemCells_[s] = std::make_unique<StemCell>(utf8(names[s]), utf8(names[s]) + letter, [index = static_cast<size_t>(deck_) % 2] { return theme::decks[index].main; });
        stemCells_[s]->onValueChange = [this, s] { engine_.setStemLevel(deck_, static_cast<vynl::Stem>(s), static_cast<float>(stemCells_[s]->getValue())); };
        addChildComponent(*stemCells_[s]);
    }
    stemButton_.setTitle("Stems" + letter);
    stemButton_.onClick = [this] { stemButton(); };
    addChildComponent(stemButton_);
    showStems("Separar stems");
    tempo_.setInverted(); // hacia abajo, más rápido, como en platos y controladoras
    tempo_.onValueChange = [this] {
        applyTempo();
        repaint(tempoText_);
        repaint(header_);
    };
    overview_.onSeek = [this](double frame) { engine_.seek(deck_, frame); };
    detail_.onTouch = [this](bool down) { engine_.touch(deck_, down && audioRunning_); };
    detail_.onScratch = [this](double frames) { scratch(frames / track_->sampleRate); };
    for (auto* c : std::initializer_list<juce::Component*>{&detail_, &overview_, &play_, &cue_, &sync_, &keyLock_, &tempo_})
        addAndMakeVisible(c);
    updateCells();
    setPadMode(PadMode::cues);
}

void DeckComponent::applyTempo() {
    engine_.setTempo(deck_, (1.0 + tempo_.getValue() / 100.0) * (1.0 + heldBend_ + jogBend_));
}

void DeckComponent::setTempoRange(double percent) {
    tempo_.setRange(-percent, percent);
    tempo_.onValueChange(); // si ya no cabía, se queda en el extremo
}

void DeckComponent::bend(int direction) {
    heldBend_ = 0.04 * direction;
    applyTempo();
}

void DeckComponent::jog(double seconds) {
    if (!state_.playing) return scratch(seconds); // en pausa se oye por dónde se va
    jogDebt_ = juce::jlimit(-0.06, 0.06, jogDebt_ + seconds);
}

// Reparte el empujón en unas centésimas: se oye como empujar un plato, sin saltos.
void DeckComponent::advanceJog() {
    const auto now = juce::Time::getMillisecondCounter();
    const double elapsed = juce::jlimit(0.0, 0.1, (now - jogTime_) / 1000.0);
    jogTime_ = now;
    if (jogDebt_ == 0.0 && jogBend_ == 0.0) return;
    jogDebt_ -= jogBend_ * elapsed;
    if (!state_.playing || std::abs(jogDebt_) < 0.0005) jogDebt_ = 0.0;
    jogBend_ = juce::jlimit(-0.3, 0.3, jogDebt_ / 0.1);
    applyTempo();
}

void DeckComponent::skip(double seconds) {
    if (track_ == nullptr) return;
    const auto now = juce::Time::getMillisecondCounter();
    const double from = now - seekTime_ < 80 ? seekTarget_ : state_.position;
    seekTime_ = now;
    seekTarget_ = juce::jlimit(0.0, static_cast<double>(track_->frames - 1), from + seconds * track_->sampleRate);
    engine_.seek(deck_, seekTarget_);
}

void DeckComponent::scratch(double seconds) {
    if (track_ == nullptr) return;
    if (!audioRunning_) return skip(seconds); // sin audio el plato no gira
    engine_.scratch(deck_, seconds * track_->sampleRate);
}

void DeckComponent::jumpBeats(int beats) { engine_.jumpBeats(deck_, beats); }

void DeckComponent::setQuantize(bool on) { quantize_.setToggleState(on, juce::dontSendNotification); }

void DeckComponent::toggleQuantize() {
    setQuantize(!quantized());
    if (onQuantize) onQuantize(quantized());
}

void DeckComponent::toggleKeyLock() {
    keyLock_.setToggleState(!keyLock_.getToggleState(), juce::dontSendNotification);
    keyLock_.onClick();
}

void DeckComponent::toggleStem(size_t index) {
    if (stemsReady_) stemCells_[index]->setValue(stemCells_[index]->getValue() > 0.0 ? 0.0 : 1.0, juce::sendNotificationSync);
}

void DeckComponent::setKeyLock(bool on) {
    keyLock_.setToggleState(on, juce::dontSendNotification);
    engine_.setKeyLock(deck_, on);
}

double DeckComponent::bpmNow() const {
    return track_ != nullptr ? track_->meta.bpm * (1.0 + tempo_.getValue() / 100.0) : 0.0;
}

void DeckComponent::showStatus(const juce::String& text, bool isError) {
    status_ = text;
    statusIsError_ = isError;
    statusUntil_ = isError ? juce::Time::getMillisecondCounter() + 6000 : 0;
    repaint(header_);
}

void DeckComponent::load(const LocalTrack& track) {
    if (loading_ || pendingTrack_ != nullptr) return;
    if (state_.playing) return showStatus(utf8("Está sonando: páralo antes de cargar otro track"), true);
    loading_ = true;
    showStatus("Cargando " + (track.title.isNotEmpty() ? track.title : track.file.getFileName()) + "...", false);
    loader_.load(track, [safe = SafePointer(this)](LoadResult result) {
        if (safe != nullptr) safe->finishLoad(std::move(result));
    });
}

void DeckComponent::finishLoad(LoadResult result) {
    loading_ = false;
    if (result.error.isNotEmpty()) return showStatus(result.error, true);
    pendingId_ = result.audio.get();
    rejectedSeen_ = state_.rejectedLoads;
    if (!engine_.load(deck_, std::move(result.audio)))
        return showStatus("El motor de audio no responde. Revisa la salida en Audio", true);
    pendingTrack_ = std::move(result.info);
}

void DeckComponent::confirmLoad() {
    if (pendingTrack_ == nullptr) return;
    if (state_.rejectedLoads != rejectedSeen_) {
        // El track anterior arrancó durante la carga.
        pendingTrack_.reset();
        return showStatus(utf8("Está sonando: páralo antes de cargar otro track"), true);
    }
    if (state_.track != pendingId_) return;
    track_ = std::move(pendingTrack_);
    loopOpen_ = false;

    const auto& meta = track_->meta;
    const auto toFrame = [this](double ms) { return ms * track_->sampleRate / 1000.0; };
    marks_ = {};
    if (meta.hasGrid()) {
        marks_.framesPerBeat = track_->sampleRate * 60.0 / meta.bpm;
        marks_.firstBeat = toFrame(meta.firstBeatMs + track_->traktorOffsetMs);
        engine_.setGrid(deck_, marks_.firstBeat, marks_.framesPerBeat);
    }
    const auto own = cues_.find(meta.file);
    for (size_t i = 0; i < 8; ++i) {
        const double ms = own ? (*own)[i] : meta.hotCuesMs[i] < 0.0 ? -1.0 : meta.hotCuesMs[i] + track_->traktorOffsetMs;
        marks_.hotCues[i] = ms < 0.0 ? -1.0 : std::min(toFrame(ms), static_cast<double>(track_->frames));
    }
    if (stemRequest_ != nullptr) stemRequest_->onProgress = [](int, int) {}; // la anterior sigue, pero ya no es de este track
    stemRequest_.reset();
    stemsReady_ = false;
    for (auto& cell : stemCells_) cell->setValue(1.0, juce::sendNotificationSync);
    showStems("Separar stems");
    if (stems_.cached(meta.file)) requestStems();
    detail_.setTrack(track_);
    overview_.setTrack(track_);
    showStatus({}, false);
    updateCells();
    if (onTrackChanged) onTrackChanged();
}

void DeckComponent::showStems(const juce::String& text) {
    const bool usable = stems_.available() || stemsReady_ || stemRequest_ != nullptr;
    stemButton_.setButtonText(usable ? text : utf8("Stems no disponibles: falta la carpeta «stems»"));
    stemButton_.setEnabled(usable && track_ != nullptr);
    stemButton_.setVisible(!stemsReady_ && padMode_ == PadMode::stems);
    for (auto& cell : stemCells_) cell->setVisible(stemsReady_ && padMode_ == PadMode::stems);
}

void DeckComponent::stemButton() {
    if (track_ == nullptr) return;
    if (stemRequest_ == nullptr) return requestStems();
    stemRequest_->cancelled = true;
    stemRequest_.reset();
    showStems("Separar stems");
}

void DeckComponent::requestStems() {
    stemRequest_ = std::make_shared<StemService::Request>();
    stemsStarted_ = 0;
    const std::weak_ptr<StemService::Request> mine = stemRequest_;
    const auto current = [safe = SafePointer(this), mine] { return safe != nullptr && safe->stemRequest_ != nullptr && safe->stemRequest_ == mine.lock(); };
    stemRequest_->onProgress = [this, current](int done, int total) {
        if (!current()) return;
        const auto now = juce::Time::getMillisecondCounter();
        if (done == 0) stemsStarted_ = now;
        auto text = "Separando " + juce::String(100 * done / std::max(1, total)) + " %";
        if (done > 0) text << ", faltan " << juce::jmax(1, juce::roundToInt((now - stemsStarted_) / 60000.0 / done * (total - done))) << " min";
        showStems(text + utf8(". Toca para cancelar"));
    };
    stemRequest_->onDone = [this, current, id = state_.track](std::unique_ptr<vynl::Stems> stems, const juce::String& error) {
        if (!current()) return;
        stemRequest_.reset();
        stemsReady_ = stems != nullptr && engine_.attachStems(id, std::move(stems));
        showStems("Separar stems");
        if (error.isNotEmpty()) showStatus(error, true);
    };
    showStems(stems_.cached(track_->meta.file) ? "Leyendo stems..." : "Esperando para separar. Toca para cancelar");
    stems_.request(track_->meta.file, track_->frames, stemRequest_);
}

bool DeckComponent::requireAudio() {
    if (!audioRunning_) showStatus("Sin salida de audio: elige una en Ajustes", true);
    return audioRunning_;
}

void DeckComponent::togglePlay() {
    if (requireAudio()) engine_.togglePlay(deck_);
}

void DeckComponent::cue(bool down) {
    if (!down) releasePending_ = !engine_.cueRelease(deck_);
    else if (requireAudio()) engine_.cuePress(deck_);
}

void DeckComponent::sync() {
    if (track_ == nullptr || other_ == nullptr) return;
    const double target = other_->bpmNow();
    if (track_->meta.bpm <= 0.0 || target <= 0.0)
        return showStatus(utf8("Sync necesita el BPM de los dos tracks"), true);
    double ratio = target / track_->meta.bpm;
    while (ratio > std::numbers::sqrt2) ratio *= 0.5; // 70 y 140 BPM van a la par
    while (ratio < 1.0 / std::numbers::sqrt2) ratio *= 2.0;
    const double percent = (ratio - 1.0) * 100.0;
    if (std::abs(percent) > tempo_.getMaximum())
        return showStatus(utf8("Demasiado lejos: haría falta un tempo de ") + juce::String(percent, 1) + " %", true);
    tempo_.setValue(percent, juce::sendNotificationSync);
    if (other_->state().playing) engine_.alignBeats(deck_, other_->deck_);
}

void DeckComponent::loop(int beats) {
    if (track_ == nullptr || marks_.framesPerBeat <= 0.0) return;
    if (loops(beats)) engine_.clearLoop(deck_);
    else engine_.loopBeats(deck_, beats, quantized());
}

void DeckComponent::roll(double beats, bool down) {
    if (track_ == nullptr || marks_.framesPerBeat <= 0.0) return;
    if (!down) engine_.clearLoop(deck_);
    else engine_.loopBeats(deck_, beats, quantized(), true);
}

void DeckComponent::loopEdge(bool out) {
    if (track_ == nullptr) return;
    if (!out) engine_.loopIn(deck_, quantized());
    else if (!loopOpen_ && state_.looping) engine_.clearLoop(deck_); // OUT con el bucle puesto lo quita
    else if (loopOpen_) engine_.loopOut(deck_, quantized());
    loopOpen_ = !out;
}

void DeckComponent::moveLoop(int direction) { engine_.moveLoop(deck_, direction * loopBeats()); }

void DeckComponent::hotCue(size_t index, bool down) {
    if (track_ == nullptr) return;
    if (!down) {
        engine_.release(deck_); // con slip, se vuelve a donde iría la canción
        return;
    }
    if (marks_.hotCues[index] >= 0.0) {
        engine_.jumpTo(deck_, marks_.hotCues[index], quantized());
        return;
    }
    double at = state_.position;
    if (quantized() && state_.playing && marks_.framesPerBeat > 0.0) at = std::max(0.0, marks_.firstBeat + std::round(beatAt(at)) * marks_.framesPerBeat);
    marks_.hotCues[index] = at;
    saveHotCues();
}

namespace {
constexpr std::array<double, 8> kRolls{1.0 / 32.0, 1.0 / 16.0, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0};
constexpr std::array<int, 8> kJumps{-16, -8, -4, -1, 1, 4, 8, 16};
constexpr std::array<const char*, 8> kRollNames{"1/32", "1/16", "1/8", "1/4", "1/2", "1", "2", "4"};
constexpr std::array<const char*, 8> kLoopNames{"IN", "OUT", "÷ 2", "× 2", "Mover -", "Mover +", "1/2", "32"};
}

void DeckComponent::pad(size_t i, bool down) {
    if (padMode_ == PadMode::roll) return roll(kRolls[i], down);
    if (!down) return;
    if (padMode_ == PadMode::jump) return jumpBeats(kJumps[i]);
    switch (i) {
        case 0: case 1: return loopEdge(i == 1);
        case 2: return scaleLoop(0.5);
        case 3: return scaleLoop(2.0);
        case 4: case 5: return moveLoop(i == 4 ? -1 : 1);
        default:
            if (loops(i == 6 ? 0.5 : 32.0)) engine_.clearLoop(deck_);
            else engine_.loopBeats(deck_, i == 6 ? 0.5 : 32.0, quantized());
    }
}

void DeckComponent::setPadMode(PadMode mode) {
    if (padMode_ == PadMode::roll && mode != padMode_ && state_.looping) engine_.clearLoop(deck_); // no se queda enganchado
    padMode_ = mode;
    for (size_t i = 0; i < modes_.size(); ++i) modes_[i].setToggleState(i == static_cast<size_t>(mode), juce::dontSendNotification);
    const char letter = mirrored_ ? 'B' : 'A';
    for (size_t i = 0; i < pads_.size(); ++i) {
        hotCues_[i].setVisible(mode == PadMode::cues);
        pads_[i].setVisible(mode == PadMode::loop || mode == PadMode::roll || mode == PadMode::jump);
        const auto text = mode == PadMode::roll ? juce::String(kRollNames[i]) : mode == PadMode::jump ? juce::String(kJumps[i] > 0 ? "+" : "") + juce::String(kJumps[i]) : utf8(kLoopNames[i]);
        pads_[i].setButtonText(text);
        pads_[i].setTitle(juce::String(mode == PadMode::roll ? "Roll " : mode == PadMode::jump ? "Salto " : "Loop ") + text + " " + letter);
    }
    showStems(stemButton_.getButtonText());
    updatePads();
}

void DeckComponent::updatePads() {
    const bool grid = track_ != nullptr && marks_.framesPerBeat > 0.0;
    for (size_t i = 0; i < pads_.size(); ++i) {
        bool on = false, usable = grid;
        if (padMode_ == PadMode::roll) on = pads_[i].isDown();
        if (padMode_ == PadMode::loop) {
            on = i == 0 ? loopOpen_ : i == 6 ? loops(0.5) : i == 7 ? loops(32.0) : false;
            if (i < 2) usable = track_ != nullptr;
            else if (i < 6) usable = grid && state_.looping;
        }
        pads_[i].setToggleState(on, juce::dontSendNotification);
        pads_[i].setEnabled(usable);
    }
    slip_.setToggleState(state_.slip, juce::dontSendNotification);
    reverse_.setToggleState(state_.reverse, juce::dontSendNotification);
    reverse_.setEnabled(track_ != nullptr);
}

void DeckComponent::clearHotCue(size_t index) {
    if (track_ == nullptr || marks_.hotCues[index] < 0.0) return;
    marks_.hotCues[index] = -1.0;
    saveHotCues();
}

void DeckComponent::saveHotCues() {
    CueStore::Cues list;
    for (size_t i = 0; i < 8; ++i)
        list[i] = marks_.hotCues[i] < 0.0 ? -1.0 : marks_.hotCues[i] * 1000.0 / track_->sampleRate;
    if (!cues_.save(track_->meta.file, list)) showStatus("No se han podido guardar los hot cues", true);
    updateCells();
}

void DeckComponent::updateCells() {
    detail_.setMarks(marks_);
    overview_.setMarks(marks_);
    const bool loaded = track_ != nullptr;
    for (auto* cell : {&play_, &cue_, &sync_}) cell->setEnabled(loaded);
    for (auto& cell : loops_) cell.setEnabled(loaded && marks_.framesPerBeat > 0.0);
    for (size_t i = 0; i < 8; ++i) {
        const bool set = marks_.hotCues[i] >= 0.0;
        hotCues_[i].setEnabled(loaded);
        hotCues_[i].setBadge(juce::String(i + 1), set ? ColourSource([i] { return theme::hotCues[i]; }) : ColourSource());
        hotCues_[i].setButtonText(set ? formatTime(marks_.hotCues[i] / track_->sampleRate) : juce::String());
    }
}

void DeckComponent::refresh(bool audioRunning) {
    audioRunning_ = audioRunning;
    // Una orden de soltar perdida dejaría el cue enganchado.
    if (releasePending_) releasePending_ = !engine_.cueRelease(deck_);
    const bool wasPlaying = state_.playing;
    state_ = engine_.readDeck(deck_);
    advanceJog();
    confirmLoad();
    // Si se pierde la salida, el track no debe arrancar solo cuando vuelva.
    if (!audioRunning_ && state_.playing) engine_.pause(deck_);
    if (statusUntil_ != 0 && juce::Time::getMillisecondCounter() > statusUntil_) showStatus({}, false);

    play_.setToggleState(state_.playing, juce::dontSendNotification);
    play_.setIcon(state_.playing ? Cell::Icon::pause : Cell::Icon::play);
    for (size_t i = 0; i < loops_.size(); ++i)
        loops_[i].setToggleState(loops(kLoopBeats[i]), juce::dontSendNotification);
    updatePads();
    if (wasPlaying != state_.playing) repaint(header_);
    if (track_ == nullptr) return;

    detail_.setState(state_);
    detail_.setBandLevels(engine_.bandLevels(deck_)); // la vista general se queda entera, como mapa
    overview_.setState(state_);
    const auto time = "-" + formatTime((static_cast<double>(track_->frames) - state_.position) / track_->sampleRate);
    if (time != shownTime_) {
        shownTime_ = time;
        repaint(header_);
    }
}

void DeckComponent::refreshPhase() {
    if (track_ == nullptr || marks_.framesPerBeat <= 0.0) return;
    const double beat = beatAt(state_.position);
    const int inBar = static_cast<int>(((static_cast<std::int64_t>(std::floor(beat)) % 4) + 4) % 4);
    float phase = 0.0f;
    if (other_ != nullptr && other_->track_ != nullptr && other_->marks_.framesPerBeat > 0.0) {
        const double difference = beat - other_->beatAt(other_->state_.position);
        phase = static_cast<float>(difference - std::round(difference));
    }
    if (inBar != shownBeat_ || std::abs(phase - shownPhase_) > 0.004f) {
        shownBeat_ = inBar;
        shownPhase_ = phase;
        repaint(phase_);
    }
}

void DeckComponent::paintHeader(juce::Graphics& g) {
    g.setColour(theme::background);
    g.fillRect(header_);
    auto area = header_.reduced(12, 7);
    const auto side = [&](int width) { return mirrored_ ? area.removeFromLeft(width) : area.removeFromRight(width); };
    const auto outer = mirrored_ ? juce::Justification::centredRight : juce::Justification::centredLeft;
    const auto inner = mirrored_ ? juce::Justification::centredLeft : juce::Justification::centredRight;

    g.setFont(theme::display(32.0f));
    g.setColour(state_.playing ? theme::decks[static_cast<size_t>(mirrored_)].main : theme::faintText);
    g.drawText(mirrored_ ? "B" : "A", side(38), inner);

    const auto column = [&](int width, const juce::String& value, juce::Font font, const juce::String& caption) {
        auto box = side(width);
        side(12);
        g.setColour(theme::text);
        g.setFont(font);
        g.drawText(value, box.removeFromTop(24), inner);
        g.setColour(theme::dimText);
        g.setFont(theme::label(11.0f));
        g.drawText(caption, box, inner);
    };
    if (track_ != nullptr) {
        const double bpm = bpmNow();
        column(72, bpm > 0.0 ? juce::String(bpm, 2) : juce::String("--"), theme::strong(21.0f), "BPM");
        column(34, juce::String(vynl::camelot(track_->meta.key)), theme::strong(16.0f), "Tono");
        column(52, shownTime_, theme::strong(16.0f), "Restante");
    }
    g.setColour(theme::text);
    g.setFont(theme::strong(16.0f));
    g.drawText(track_ != nullptr ? track_->meta.title : juce::String(mirrored_ ? "Deck B" : "Deck A"), area.removeFromTop(24), outer);
    g.setFont(theme::body(13.0f));
    const auto second = status_.isNotEmpty() ? status_
        : track_ != nullptr ? track_->meta.artist : utf8("Arrastra un archivo o pulsa ") + (mirrored_ ? "B" : "A") + " en la lista";
    g.setColour(status_.isNotEmpty() && statusIsError_ ? theme::error : theme::dimText);
    g.drawText(second, area, outer);
}

void DeckComponent::paintPhase(juce::Graphics& g) {
    g.setColour(theme::background);
    g.fillRect(phase_);
    if (track_ == nullptr || marks_.framesPerBeat <= 0.0) return;
    const auto area = phase_.toFloat();
    for (int i = 0; i < 4; ++i) {
        g.setColour(i == shownBeat_ ? theme::decks[static_cast<size_t>(mirrored_)].main : theme::high);
        const float offset = 8.0f + static_cast<float>(i) * 16.0f;
        g.fillRect(mirrored_ ? area.getRight() - 72.0f + static_cast<float>(i) * 16.0f : area.getX() + offset, area.getCentreY() - 2.5f, 13.0f, 5.0f);
    }
    // Desfase con el otro deck: en el centro, los golpes caen juntos.
    const float half = std::min(110.0f, 0.25f * area.getWidth()), centre = area.getCentreX();
    g.setColour(theme::high);
    g.fillRect(centre - half, area.getCentreY() - 0.5f, 2.0f * half, 1.0f);
    const float x = shownPhase_ * 2.0f * half;
    g.setColour(std::abs(shownPhase_) < 0.02f ? theme::text : theme::cue);
    g.fillRect(centre + std::min(0.0f, x) - 1.0f, area.getCentreY() - 3.0f, std::abs(x) + 2.0f, 6.0f);
}

void DeckComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::gap);
    paintHeader(g);
    paintPhase(g);
    g.setColour(theme::background);
    g.fillRect(tempo_.getBounds());
    g.fillRect(tempoText_);
    g.setColour(theme::text);
    g.setFont(theme::label(12.0f));
    g.drawText(juce::String::formatted("%+.2f", tempo_.getValue()), tempoText_, juce::Justification::centred);
}

bool DeckComponent::isInterestedInDragSource(const SourceDetails& details) { return SourcesComponent::isTrackDrag(details.description); }

void DeckComponent::itemDropped(const SourceDetails& details) {
    highlight(false);
    onFileDropped(SourcesComponent::draggedFile(details.description));
}

void DeckComponent::paintOverChildren(juce::Graphics& g) {
    if (!dropHere_) return;
    const bool busy = state_.playing; // sonando no se puede cargar
    g.setColour(busy ? theme::error : theme::decks[static_cast<size_t>(mirrored_)].main);
    g.drawRect(getLocalBounds(), 4);
    const auto box = detail_.getBounds().withSizeKeepingCentre(std::min(300, detail_.getWidth()), 44);
    g.fillRect(box);
    g.setColour(juce::Colours::black);
    g.setFont(theme::strong(16.0f));
    g.drawText(busy ? utf8("Está sonando: páralo antes") : juce::String("Soltar en ") + (mirrored_ ? "B" : "A"), box, juce::Justification::centred);
}

void DeckComponent::resized() {
    auto area = getLocalBounds();
    header_ = area.removeFromTop(56);
    area.removeFromTop(1);
    auto tempo = mirrored_ ? area.removeFromLeft(48) : area.removeFromRight(48);
    mirrored_ ? area.removeFromLeft(1) : area.removeFromRight(1);
    keyLock_.setBounds(tempo.removeFromBottom(44));
    tempo.removeFromBottom(1);
    tempoText_ = tempo.removeFromBottom(24);
    tempo_.setBounds(tempo);
    phase_ = area.removeFromTop(14);

    const auto row = [](juce::Rectangle<int> r, auto& cells, int count) {
        for (int i = 0; i < count; ++i) {
            const int width = (r.getWidth() - (count - 1 - i)) / (count - i);
            auto& cell = cells[static_cast<size_t>(i)];
            if constexpr (requires { cell->setBounds(r); }) cell->setBounds(r.removeFromLeft(width));
            else cell.setBounds(r.removeFromLeft(width));
            r.removeFromLeft(1);
        }
    };
    stemRow_ = area.removeFromBottom(44);
    row(stemRow_, hotCues_, 8);
    row(stemRow_, pads_, 8);
    stemButton_.setBounds(stemRow_);
    row(stemRow_, stemCells_, vynl::kStems);
    area.removeFromBottom(1);
    std::array<Cell*, 8> tools{&modes_[0], &modes_[1], &modes_[2], &modes_[3], &modes_[4], &slip_, &quantize_, &reverse_};
    row(area.removeFromBottom(36), tools, 8);
    area.removeFromBottom(1);
    auto transport = area.removeFromBottom(46);
    for (auto* cell : {&play_, &cue_, &sync_}) {
        cell->setBounds(transport.removeFromLeft(62));
        transport.removeFromLeft(1);
    }
    row(transport, loops_, 5);
    area.removeFromBottom(1);
    overview_.setBounds(area.removeFromBottom(34));
    area.removeFromBottom(1);
    detail_.setBounds(area);
}
