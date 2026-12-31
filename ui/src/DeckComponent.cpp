#include "DeckComponent.h"
#include <cmath>
#include <numbers>
#include "SourcesComponent.h"
#include "vynl/Grid.h"

namespace {
constexpr std::array<double, 11> kLoopBeats{1.0 / 32.0, 1.0 / 16.0, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0};
constexpr std::array<const char*, 11> kLoopTexts{"1/32", "1/16", "1/8", "1/4", "1/2", "1", "2", "4", "8", "16", "32"};
constexpr int kLoopCell = 28, kLoopArrow = 22;
constexpr double kTempoRange = 10.0; // en %, el inicial

juce::String formatTime(double seconds) {
    const int whole = static_cast<int>(std::max(0.0, seconds));
    return juce::String(whole / 60) + ":" + juce::String(whole % 60).paddedLeft('0', 2);
}
}

DeckComponent::DeckComponent(vynl::Engine& engine, TrackLoader& loader, CueStore& cues, GridStore& grids, StemService& stems, int deck)
    : engine_(engine), loader_(loader), cues_(cues), grids_(grids), stems_(stems), deck_(deck), mirrored_(deck % 2 == 1),
      detail_(WaveformView::Mode::detail, deck), overview_(WaveformView::Mode::overview, deck),
      cue_("CUE", [] { return theme::cue; }), sync_("SYNC"), keyLock_("KEY"),
      tempo_("Tempo " + juce::String(deck == 0 ? "A" : "B"), true,
             [index = static_cast<size_t>(deck) % 2] { return theme::decks[index].main; }, -kTempoRange, 0.0, kTempoRange) {
    setOpaque(true);
    const auto letter = juce::String(deck == 0 ? " A" : " B");
    play_.setTitle("Play" + letter);
    cue_.setTitle("Cue" + letter);
    sync_.setTitle("Sync" + letter);
    keyLock_.setTitle(tr("Bloquear tono") + letter);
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
        loops_[i].setButtonText(kLoopTexts[i]);
        loops_[i].setTitle(tr("Bucle de ") + juce::String(kLoopTexts[i]) + letter);
        loops_[i].setFillWhenOn([] { return theme::play; });
        loops_[i].onClick = [this, i] { loop(kLoopBeats[i]); };
        addChildComponent(loops_[i]);
    }
    shorter_.setButtonText("<");
    shorter_.setTitle(tr("Bucles más cortos") + letter);
    shorter_.onClick = [this] { --firstLoop_; layoutLoops(); };
    longer_.setButtonText(">");
    longer_.setTitle(tr("Bucles más largos") + letter);
    longer_.onClick = [this] { ++firstLoop_; layoutLoops(); };
    zoomOut_.setTitle(tr("Ver más canción") + letter);
    zoomOut_.onClick = [this] { zoom(2.0); };
    zoomIn_.setTitle(tr("Ver más de cerca") + letter);
    zoomIn_.onClick = [this] { zoom(0.5); };
    detail_.onZoom = [this](double level) {
        updateZoom();
        if (onZoom) onZoom(level);
    };
    keyTap_.setTitle(tr("Cambiar el tono") + letter);
    keyTap_.onClick = [this] { setPadMode(padMode_ == PadMode::key ? PadMode::cues : PadMode::key); };
    gridTap_.setTitle(tr("Corregir la rejilla") + letter);
    gridTap_.onClick = [this] { setPadMode(padMode_ == PadMode::grid ? PadMode::cues : PadMode::grid); };
    for (auto* c : std::initializer_list<juce::Component*>{&shorter_, &longer_, &keyTap_, &gridTap_}) addAndMakeVisible(c);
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
        modes_[i].setButtonText(tr(modeNames[i]));
        modes_[i].setTitle("Pads " + tr(modeNames[i]) + letter);
        modes_[i].onClick = [this, i] { setPadMode(static_cast<PadMode>(i)); };
        modes_[i].setTab();
        modes_[i].setFillWhenOn([index = static_cast<size_t>(deck_) % 2] { return theme::decks[index].main; });
        addAndMakeVisible(modes_[i]);
    }
    slip_.setTitle("Slip" + letter);
    slip_.setFillWhenOn([] { return theme::play; });
    slip_.onClick = [this] { toggleSlip(); };
    quantize_.setTitle(tr("Cuantizar") + letter);
    quantize_.setFillWhenOn([index = static_cast<size_t>(deck_) % 2] { return theme::decks[index].main; });
    quantize_.onClick = [this] { toggleQuantize(); };
    reverse_.setTitle(tr("Marcha atrás") + letter);
    reverse_.setFillWhenOn([] { return theme::cue; });
    reverse_.onClick = [this] { toggleReverse(); };
    for (auto* c : {&slip_, &quantize_, &reverse_}) {
        c->setTab();
        addAndMakeVisible(c);
    }
    const char* names[] = {"BATERÍA", "BAJO", "MELODÍA", "VOZ"};
    for (size_t s = 0; s < stemCells_.size(); ++s) {
        stemCells_[s] = std::make_unique<StemCell>(tr(names[s]), tr(names[s]) + letter, [index = static_cast<size_t>(deck_) % 2] { return theme::decks[index].main; });
        stemCells_[s]->onValueChange = [this, s] { 
            engine_.setStemLevel(deck_, static_cast<vynl::Stem>(s), static_cast<float>(stemCells_[s]->getValue()));
            vynl::StemLevels levels{};
            for (size_t k = 0; k < levels.size(); ++k) levels[k] = stemCells_[k] != nullptr ? static_cast<float>(stemCells_[k]->getValue()) : 1.0f;
            detail_.setStemLevels(levels);
        };
        addChildComponent(*stemCells_[s]);
        swaps_[s].setTitle(tr("Pasar al otro deck: ") + tr(names[s]) + letter);
        swaps_[s].setFillWhenOn([] { return theme::cue; });
        swaps_[s].onClick = [this, s] { swapStem(s); };
        addChildComponent(swaps_[s]);
    }
    stemButton_.setTitle("Stems" + letter);
    stemButton_.onClick = [this] { stemButton(); };
    addChildComponent(stemButton_);
    showStems(tr("Separar stems"));
    tempo_.setInverted(); // hacia abajo, más rápido, como en platos y controladoras
    tempo_.onValueChange = [this] {
        applyTempo();
        repaint(tempoText_);
        repaint(header_);
    };
    overview_.onSeek = [this](double frame) { engine_.seek(deck_, frame); };
    detail_.onTouch = [this](bool down) { engine_.touch(deck_, down && audioRunning_); };
    detail_.onScratch = [this](double frames) { scratch(frames / track_->sampleRate); };
    for (auto* c : std::initializer_list<juce::Component*>{&overview_, &play_, &cue_, &sync_, &keyLock_, &tempo_, &wavePane_})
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
    heldBend_ = bendAmount_ * direction;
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

void DeckComponent::swapStem(size_t index) {
    if (other_ == nullptr || !stemsReady_ || !other_->stemsReady_)
        return showStatus(tr("Para pasar un stem hacen falta los stems de los dos decks"), true);
    if (pendingSwap_ == static_cast<int>(index)) { // tocar otra vez lo anula
        pendingSwap_ = -1;
        return;
    }
    if (!quantized() || !state_.playing || marks_.framesPerBeat <= 0.0) return doSwap(index);
    pendingSwap_ = static_cast<int>(index);
    swapBeat_ = std::floor(beatAt(state_.position)) + 1.0;
}

void DeckComponent::doSwap(size_t index) {
    pendingSwap_ = -1;
    if (!stemsReady_ || !other_->stemsReady_) return;
    const bool give = stemOn(index);
    stemCells_[index]->setValue(give ? 0.0 : 1.0, juce::sendNotificationSync);
    other_->stemCells_[index]->setValue(give ? 1.0 : 0.0, juce::sendNotificationSync);
}

void DeckComponent::setKeyLock(bool on) {
    keyLock_.setToggleState(on, juce::dontSendNotification);
    engine_.setKeyLock(deck_, on);
}

double DeckComponent::bpmNow() const {
    return track_ != nullptr ? meta_.bpm * (1.0 + tempo_.getValue() / 100.0) : 0.0;
}

void DeckComponent::showStatus(const juce::String& text, bool isError) {
    status_ = text;
    statusIsError_ = isError;
    statusUntil_ = isError ? juce::Time::getMillisecondCounter() + 6000 : 0;
    repaint(header_);
}

void DeckComponent::load(const LocalTrack& track) {
    if (loading_ || pendingTrack_ != nullptr) return;
    if (state_.playing) return showStatus(tr("Está sonando: páralo antes de cargar otro track"), true);
    loading_ = true;
    showStatus(tr("Cargando ") + (track.title.isNotEmpty() ? track.title : track.file.getFileName()) + "...", false);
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
        return showStatus(tr("El motor de audio no responde. Revisa la salida en Ajustes"), true);
    pendingTrack_ = std::move(result.info);
}

void DeckComponent::confirmLoad() {
    if (pendingTrack_ == nullptr) return;
    if (state_.rejectedLoads != rejectedSeen_) {
        // El track anterior arrancó durante la carga.
        pendingTrack_.reset();
        return showStatus(tr("Está sonando: páralo antes de cargar otro track"), true);
    }
    if (state_.track != pendingId_) return;
    track_ = std::move(pendingTrack_);
    loopOpen_ = false;

    meta_ = track_->meta;
    const auto own = cues_.find(meta_.file);
    const auto grid = grids_.find(meta_.file);
    if (grid) {
        meta_.bpm = grid->bpm;
        meta_.firstBeatMs = grid->firstMs;
    }
    const auto& meta = meta_;
    taps_.clear();
    gridDirty_ = false;
    repeatPad_ = -1;
    setKeyShift(0);
    setAutoGain(autoGain_);
    const auto toFrame = [this](double ms) { return ms * track_->sampleRate / 1000.0; };
    marks_ = {};
    if (meta.hasGrid()) {
        marks_.framesPerBeat = track_->sampleRate * 60.0 / meta.bpm;
        marks_.firstBeat = toFrame(meta.firstBeatMs + (grid ? 0.0 : track_->traktorOffsetMs));
        engine_.setGrid(deck_, marks_.firstBeat, marks_.framesPerBeat);
    }
    for (size_t i = 0; i < 8; ++i) {
        const double ms = own ? (*own)[i] : meta.hotCuesMs[i] < 0.0 ? -1.0 : meta.hotCuesMs[i] + track_->traktorOffsetMs;
        marks_.hotCues[i] = ms < 0.0 ? -1.0 : std::min(toFrame(ms), static_cast<double>(track_->frames));
    }
    if (stemRequest_ != nullptr) stemRequest_->onProgress = [](int, int) {}; // la anterior sigue, pero ya no es de este track
    stemRequest_.reset();
    stemsReady_ = false;
    pendingSwap_ = -1;
    for (auto& cell : stemCells_) cell->setValue(1.0, juce::sendNotificationSync);
    showStems(tr("Separar stems"));
    if (stems_.cached(meta.file) || (autoStems_ && stems_.available())) requestStems();
    detail_.setTrack(track_);
    overview_.setTrack(track_);
    const double start = startAt_ == StartAt::firstCue && marks_.hotCues[0] >= 0.0 ? marks_.hotCues[0]
        : startAt_ != StartAt::beginning && marks_.framesPerBeat > 0.0 ? std::max(0.0, marks_.firstBeat) : 0.0;
    if (start > 0.0) engine_.seek(deck_, start);
    showStatus({}, false);
    updateCells();
    if (onTrackChanged) onTrackChanged();
}

void DeckComponent::showStems(const juce::String& text) {
    const bool usable = stems_.available() || stemsReady_ || stemRequest_ != nullptr;
    stemButton_.setButtonText(usable ? text : tr("Stems no disponibles: falta la carpeta «stems»"));
    stemButton_.setEnabled(usable && track_ != nullptr);
    stemButton_.setVisible(!stemsReady_ && padMode_ == PadMode::stems);
    for (auto& cell : stemCells_) cell->setVisible(stemsReady_ && padMode_ == PadMode::stems);
    for (auto& cell : swaps_) cell.setVisible(stemsReady_ && padMode_ == PadMode::stems);
}

void DeckComponent::stemButton() {
    if (track_ == nullptr) return;
    if (stemRequest_ == nullptr) return requestStems();
    stemRequest_->cancelled = true;
    stemRequest_.reset();
    showStems(tr("Separar stems"));
}

void DeckComponent::stemsPrepared(const juce::File& song) {
    if (track_ != nullptr && meta_.file == song && !stemsReady_ && stemRequest_ == nullptr) requestStems();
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
        auto text = tr("Separando ") + juce::String(100 * done / std::max(1, total)) + " %";
        if (done > 0) text << tr(", faltan ") << juce::jmax(1, juce::roundToInt((now - stemsStarted_) / 60000.0 / done * (total - done))) << " min";
        showStems(text + tr(". Toca para cancelar"));
    };
    stemRequest_->onDone = [this, current, id = state_.track](StemService::Result result, const juce::String& error) {
        if (!current()) return;
        stemRequest_.reset();
        stemsReady_ = result.stems != nullptr && engine_.attachStems(id, std::move(result.stems));
        if (stemsReady_) {
            detail_.setStems(result.waves);
            if (onStems) onStems();
        }
        showStems(tr("Separar stems"));
        if (error.isNotEmpty()) showStatus(error, true);
    };
    showStems(stems_.cached(meta_.file) ? tr("Leyendo stems...") : tr("Esperando para separar. Toca para cancelar"));
    stems_.request(meta_.file, track_->frames, stemRequest_);
}

bool DeckComponent::requireAudio() {
    if (!audioRunning_) showStatus(tr("Sin salida de audio: elige una en Ajustes"), true);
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
    if (meta_.bpm <= 0.0 || target <= 0.0)
        return showStatus(tr("Sync necesita el BPM de los dos tracks"), true);
    double ratio = target / meta_.bpm;
    while (ratio > std::numbers::sqrt2) ratio *= 0.5; // 70 y 140 BPM van a la par
    while (ratio < 1.0 / std::numbers::sqrt2) ratio *= 2.0;
    const double percent = (ratio - 1.0) * 100.0;
    if (std::abs(percent) > tempo_.getMaximum())
        return showStatus(tr("Demasiado lejos: haría falta un tempo de ") + juce::String(percent, 1) + " %", true);
    tempo_.setValue(percent, juce::sendNotificationSync);
    if (other_->state().playing) engine_.alignBeats(deck_, other_->deck_);
}

void DeckComponent::loop(double beats) {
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
constexpr std::array<const char*, 8> kLoopNames{"IN", "OUT", "÷ 2", "× 2", "Mover -", "Mover +", "1/4", "1/2"};
constexpr std::array<const char*, 4> kKeyNames{"Tono -", "Tono +", "Original", "Igualar"};
constexpr std::array<const char*, 8> kGridNames{"Mover -", "Mover +", "1 aquí", "TAP", "BPM -", "BPM +", "× 2", "Original"};
}

void DeckComponent::pad(size_t i, bool down) {
    if (padMode_ == PadMode::roll) return roll(kRolls[i], down);
    if (!down) {
        repeatPad_ = -1;
        if (gridDirty_) saveGrid();
        return;
    }
    if (padMode_ == PadMode::key) {
        if (i < 2) return shiftKey(i == 0 ? -1 : 1);
        return i == 2 ? setKeyShift(0) : matchKey();
    }
    if (padMode_ == PadMode::grid) {
        if (i < 2 || i == 4 || i == 5) {
            repeatPad_ = static_cast<int>(i);
            repeatAt_ = juce::Time::getMillisecondCounter() + 400;
        }
        return gridPad(i);
    }
    if (padMode_ == PadMode::jump) return jumpBeats(kJumps[i]);
    switch (i) {
        case 0: case 1: return loopEdge(i == 1);
        case 2: return scaleLoop(0.5);
        case 3: return scaleLoop(2.0);
        case 4: case 5: return moveLoop(i == 4 ? -1 : 1);
        default:
            loop(i == 6 ? 0.25 : 0.5);
    }
}

void DeckComponent::setPadMode(PadMode mode) {
    if (padMode_ == PadMode::roll && mode != padMode_ && state_.looping) engine_.clearLoop(deck_); // no se queda enganchado
    if (gridDirty_) saveGrid();
    repeatPad_ = -1;
    padMode_ = mode;
    keyTap_.setToggleState(mode == PadMode::key, juce::dontSendNotification);
    gridTap_.setToggleState(mode == PadMode::grid, juce::dontSendNotification);
    for (size_t i = 0; i < modes_.size(); ++i) modes_[i].setToggleState(i == static_cast<size_t>(mode), juce::dontSendNotification);
    const char letter = mirrored_ ? 'B' : 'A';
    for (size_t i = 0; i < pads_.size(); ++i) {
        hotCues_[i].setVisible(mode == PadMode::cues);
        pads_[i].setVisible(mode != PadMode::cues && mode != PadMode::stems && (mode != PadMode::key || i < kKeyNames.size()));
        const auto text = mode == PadMode::roll ? juce::String(kRollNames[i]) : mode == PadMode::jump ? juce::String(kJumps[i] > 0 ? "+" : "") + juce::String(kJumps[i]) : tr(mode == PadMode::grid ? kGridNames[i] : mode == PadMode::key ? kKeyNames[i % kKeyNames.size()] : kLoopNames[i]);
        pads_[i].setButtonText(text);
        pads_[i].setTitle(tr(mode == PadMode::roll ? "Roll " : mode == PadMode::jump ? "Salto " : mode == PadMode::grid ? "Rejilla " : mode == PadMode::key ? "Clave " : "Loop ") + text + " " + letter);
    }
    layoutPads();
    showStems(stemButton_.getButtonText());
    updatePads();
}

void DeckComponent::updatePads() {
    const bool grid = track_ != nullptr && marks_.framesPerBeat > 0.0;
    for (size_t i = 0; i < pads_.size(); ++i) {
        bool on = false, usable = grid;
        if (padMode_ == PadMode::roll) on = pads_[i].isDown();
        if (padMode_ == PadMode::loop) {
            on = i == 0 ? loopOpen_ : i == 6 ? loops(0.25) : i == 7 ? loops(0.5) : false;
            if (i < 2) usable = track_ != nullptr;
            else if (i < 6) usable = grid && state_.looping;
        }
        if (padMode_ == PadMode::key) {
            on = i == 2 && keyShift_ == 0;
            usable = track_ != nullptr && (i != 0 || keyShift_ > -6) && (i != 1 || keyShift_ < 6);
        }
        if (padMode_ == PadMode::grid) {
            usable = i == 3 ? track_ != nullptr : i == 2 ? track_ != nullptr && meta_.bpm > 0.0 : i == 7 ? track_ != nullptr && grids_.find(meta_.file).has_value() : grid;
            if (i == 6) pads_[i].setButtonText(tr(meta_.bpm > 110.0 ? "÷ 2" : "× 2"));
        }
        pads_[i].setToggleState(on, juce::dontSendNotification);
        pads_[i].setEnabled(usable);
    }
    for (size_t s = 0; s < swaps_.size(); ++s) { // la flecha dice hacia dónde irá
        swaps_[s].setIcon(stemOn(s) != mirrored_ ? Cell::Icon::right : Cell::Icon::left);
        swaps_[s].setToggleState(pendingSwap_ == static_cast<int>(s), juce::dontSendNotification);
        swaps_[s].setEnabled(other_ != nullptr && other_->stemsReady_);
    }
    slip_.setToggleState(state_.slip, juce::dontSendNotification);
    reverse_.setToggleState(state_.reverse, juce::dontSendNotification);
    reverse_.setEnabled(track_ != nullptr);
}

void DeckComponent::setKeyShift(int semitones) {
    keyShift_ = juce::jlimit(-6, 6, semitones);
    engine_.setKeyShift(deck_, keyShift_);
    repaint(header_);
}

void DeckComponent::shiftKey(int semitones) { if (track_ != nullptr) setKeyShift(keyShift_ + semitones); }

void DeckComponent::matchKey() {
    if (track_ == nullptr || other_ == nullptr) return;
    if (other_->track_ == nullptr || other_->keyNow() < 0 || meta_.key < 0) return showStatus(tr("Para igualar hace falta saber el tono de los dos tracks"), true);
    setKeyShift(vynl::matchingShift(meta_.key, other_->keyNow()));
}

void DeckComponent::setAutoGain(bool on) {
    autoGain_ = on;
    engine_.setAutoGain(deck_, on && track_ != nullptr ? track_->autoGain : 0.0f);
}

void DeckComponent::gridPad(size_t i) {
    if (track_ == nullptr) return;
    const double millisecond = track_->sampleRate / 1000.0;
    switch (i) {
        case 0: return setGridTo(marks_.firstBeat - millisecond, meta_.bpm);
        case 1: return setGridTo(marks_.firstBeat + millisecond, meta_.bpm);
        case 2: return setGridTo(state_.position, meta_.bpm);
        case 3: return tap();
        // El primer golpe no se mueve: se corrige al final de la canción, donde más se nota.
        case 4: return setGridTo(marks_.firstBeat, meta_.bpm - 0.01);
        case 5: return setGridTo(marks_.firstBeat, meta_.bpm + 0.01);
        case 6: return setGridTo(marks_.firstBeat, meta_.bpm * (meta_.bpm > 110.0 ? 0.5 : 2.0));
        default: break;
    }
    // La de Traktor, si la había.
    gridDirty_ = false;
    if (!grids_.remove(meta_.file)) showStatus(tr("No se ha podido guardar la rejilla"), true);
    const auto& original = track_->meta;
    marks_.framesPerBeat = original.hasGrid() ? track_->sampleRate * 60.0 / original.bpm : 0.0;
    marks_.firstBeat = original.hasGrid() ? (original.firstBeatMs + track_->traktorOffsetMs) * millisecond : 0.0;
    meta_.bpm = original.bpm;
    engine_.setGrid(deck_, marks_.firstBeat, marks_.framesPerBeat);
    updateCells();
    repaint(header_);
    if (onGridChanged) onGridChanged(meta_.file, meta_.bpm);
}

void DeckComponent::setGridTo(double firstBeat, double bpm) {
    if (track_ == nullptr || !(bpm >= 40.0 && bpm <= 250.0)) return;
    marks_.framesPerBeat = track_->sampleRate * 60.0 / bpm;
    const double bar = 4.0 * marks_.framesPerBeat;
    marks_.firstBeat = firstBeat - std::floor(firstBeat / bar) * bar; // el primer compás de la canción
    meta_.bpm = bpm;
    engine_.setGrid(deck_, marks_.firstBeat, marks_.framesPerBeat);
    gridDirty_ = true;
    updateCells();
    repaint(header_);
}

void DeckComponent::saveGrid() {
    gridDirty_ = false;
    if (!grids_.save(meta_.file, {marks_.firstBeat * 1000.0 / track_->sampleRate, meta_.bpm})) showStatus(tr("No se ha podido guardar la rejilla"), true);
    if (onGridChanged) onGridChanged(meta_.file, meta_.bpm);
}

void DeckComponent::tap() {
    if (!state_.playing) return showStatus(tr("Dale a play y toca TAP al ritmo, empezando en el 1"), true);
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastTap_ > 2000 || (!taps_.empty() && state_.position <= taps_.back())) taps_.clear();
    lastTap_ = now;
    taps_.push_back(state_.position);
    const auto n = static_cast<double>(taps_.size());
    if (taps_.size() < 4) {
        showStatus("TAP " + juce::String(taps_.size()) + tr(" de 4"), false);
        statusUntil_ = now + 2000;
        return;
    }
    // Recta que mejor pasa por todos los toques: compensa los que se adelantan o se retrasan.
    double meanX = 0.5 * (n - 1.0), meanY = 0.0, xy = 0.0, xx = 0.0;
    for (const double t : taps_) meanY += t / n;
    for (size_t k = 0; k < taps_.size(); ++k) {
        const double x = static_cast<double>(k) - meanX;
        xy += x * (taps_[k] - meanY);
        xx += x * x;
    }
    const double beat = xy / xx;
    vynl::Grid guess{meanY - meanX * beat, 60.0 * track_->sampleRate / beat};
    const auto exact = vynl::fitGrid(track_->attacks, track_->sampleRate, guess, 0.04);
    if (exact) guess = *exact;
    setGridTo(guess.firstBeat, guess.bpm);
    showStatus(exact ? tr("Rejilla ajustada a los golpes de la canción") : tr("Rejilla marcada a mano: afina con Mover y BPM"), false);
    statusUntil_ = now + 4000;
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
    if (!cues_.save(meta_.file, list)) showStatus(tr("No se han podido guardar los hot cues"), true);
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
    if (pendingSwap_ >= 0) {
        const double beat = beatAt(state_.position);
        if (!state_.playing || beat >= swapBeat_ || beat < swapBeat_ - 1.5) doSwap(static_cast<size_t>(pendingSwap_));
    }
    confirmLoad();
    // Si se pierde la salida, el track no debe arrancar solo cuando vuelva.
    if (!audioRunning_ && state_.playing) engine_.pause(deck_);
    if (statusUntil_ != 0 && juce::Time::getMillisecondCounter() > statusUntil_) showStatus({}, false);

    play_.setToggleState(state_.playing, juce::dontSendNotification);
    play_.setIcon(state_.playing ? Cell::Icon::pause : Cell::Icon::play);
    for (size_t i = 0; i < loops_.size(); ++i)
        loops_[i].setToggleState(loops(kLoopBeats[i]), juce::dontSendNotification);
    if (const double now = loopBeats(); std::abs(now - lastLoop_) > 1.0e-6) { // que se vea el que está puesto
        lastLoop_ = now;
        for (int i = 0; i < static_cast<int>(loops_.size()); ++i)
            if (loops(kLoopBeats[static_cast<size_t>(i)]) && (i < firstLoop_ || i >= firstLoop_ + shownLoops_)) {
                firstLoop_ = i < firstLoop_ ? i : i - shownLoops_ + 1;
                layoutLoops();
            }
    }
    if (const auto now = juce::Time::getMillisecondCounter(); repeatPad_ >= 0 && now >= repeatAt_) {
        repeatAt_ = now + 45;
        gridPad(static_cast<size_t>(repeatPad_));
    }
    updatePads();
    if (wasPlaying != state_.playing) repaint(header_);
    if (track_ == nullptr) return;

    detail_.setState(state_);
    detail_.setBandLevels(engine_.bandLevels(deck_)); // la vista general se queda entera, como mapa
    overview_.setState(state_);
    const auto time = timeLeft_ ? "-" + formatTime((static_cast<double>(track_->frames) - state_.position) / track_->sampleRate) : formatTime(state_.position / track_->sampleRate);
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
        const auto key = juce::String(vynl::camelot(keyNow()));
        column(46, keyShift_ == 0 ? key : key + (keyShift_ > 0 ? " +" : " ") + juce::String(keyShift_), theme::strong(keyShift_ == 0 ? 16.0f : 13.0f), tr("Tono"));
        column(52, shownTime_, theme::strong(16.0f), timeLeft_ ? tr("Restante") : tr("Sonado"));
    }
    g.setColour(theme::text);
    g.setFont(theme::strong(16.0f));
    g.drawText(track_ != nullptr ? meta_.title : juce::String(mirrored_ ? "Deck B" : "Deck A"), area.removeFromTop(24), outer);
    g.setFont(theme::body(13.0f));
    const auto second = status_.isNotEmpty() ? status_
        : track_ != nullptr ? meta_.artist : tr("Arrastra un archivo o pulsa ") + (mirrored_ ? "B" : "A") + tr(" en la lista");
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
    const auto box = getLocalBounds().withSizeKeepingCentre(std::min(300, getWidth() - 20), 36);
    g.fillRect(box);
    g.setColour(juce::Colours::black);
    g.setFont(theme::strong(16.0f));
    g.drawText(busy ? tr("Está sonando: páralo antes") : tr("Soltar en ") + (mirrored_ ? "B" : "A"), box, juce::Justification::centred);
}

int DeckComponent::neededHeight() const {
    int height = 56 + 1 + 14 + theme::size(30, 32, 34) + 1;
    if (view_.transport) height += theme::size(30, 36, 46) + 1;
    if (view_.pads) height += theme::size(20, 26, 36) + 1 + theme::size(30, 36, 44) + 1;
    return height;
}

void DeckComponent::setView(const DeckView& view) {
    view_ = view;
    const bool inside = view.wave == DeckView::Wave::inside;
    if (inside) addAndMakeVisible(wavePane_, 0);
    else if (auto* parent = wavePane_.getParentComponent(); parent != nullptr && view.wave == DeckView::Wave::none) parent->removeChildComponent(&wavePane_);
    wavePane_.setAlone(!inside);
    resized();
    repaint();
}

void DeckComponent::languageChanged() {
    setPadMode(padMode_);
    repaint();
}

void DeckComponent::resized() {
    auto area = getLocalBounds();
    header_ = area.removeFromTop(56);
    area.removeFromTop(1);
    tempoText_ = {};
    if (view_.tempo) {
        auto tempo = mirrored_ ? area.removeFromLeft(48) : area.removeFromRight(48);
        mirrored_ ? area.removeFromLeft(1) : area.removeFromRight(1);
        keyLock_.setBounds(tempo.removeFromBottom(theme::size(30, 36, 44)));
        tempo.removeFromBottom(1);
        tempoText_ = tempo.removeFromBottom(theme::size(20, 22, 24));
        tempo_.setBounds(tempo);
    } else {
        tempo_.setBounds({});
        keyLock_.setBounds({});
    }
    phase_ = area.removeFromTop(14);
    // Encima de lo que dibuja paintHeader.
    auto data = header_.reduced(12, 5);
    const auto side = [&](int width) { return mirrored_ ? data.removeFromLeft(width) : data.removeFromRight(width); };
    side(38);
    gridTap_.setBounds(view_.pads ? side(72) : juce::Rectangle<int>());
    side(12);
    keyTap_.setBounds(view_.pads ? side(46) : juce::Rectangle<int>());

    const auto row = [](juce::Rectangle<int> r, auto& cells, int count) {
        for (int i = 0; i < count; ++i) {
            const int width = (r.getWidth() - (count - 1 - i)) / (count - i);
            auto& cell = cells[static_cast<size_t>(i)];
            if constexpr (requires { cell->setBounds(r); }) cell->setBounds(r.removeFromLeft(width));
            else cell.setBounds(r.removeFromLeft(width));
            r.removeFromLeft(1);
        }
    };
    std::array<Cell*, 5> modes{&modes_[0], &modes_[1], &modes_[2], &modes_[3], &modes_[4]};
    std::array<Cell*, 3> tools{&slip_, &quantize_, &reverse_};
    if (view_.pads) {
        stemRow_ = area.removeFromBottom(theme::size(30, 36, 44));
        area.removeFromBottom(1);
        auto tabs = area.removeFromBottom(theme::size(20, 26, 36));
        area.removeFromBottom(1);
        row(tabs.removeFromRight(tabs.getWidth() * 3 / 8 - 6), tools, 3);
        tabs.removeFromRight(6);
        row(tabs, modes, 5);
    } else {
        stemRow_ = {};
        for (auto* cell : modes) cell->setBounds({});
        for (auto* cell : tools) cell->setBounds({});
    }
    if (view_.pads) row(stemRow_, hotCues_, 8);
    else for (auto& cell : hotCues_) cell.setBounds({});
    layoutPads();
    stemButton_.setBounds(stemRow_);
    for (size_t s = 0; s < stemCells_.size(); ++s) {
        const int left = stemRow_.getX() + static_cast<int>(s) * (stemRow_.getWidth() + 1) / vynl::kStems;
        const int right = stemRow_.getX() + static_cast<int>(s + 1) * (stemRow_.getWidth() + 1) / vynl::kStems - 1;
        auto box = view_.pads ? stemRow_.withX(left).withRight(right) : juce::Rectangle<int>();
        auto swap = mirrored_ ? box.removeFromLeft(std::min(28, box.getWidth())) : box.removeFromRight(std::min(28, box.getWidth()));
        swaps_[s].setBounds(swap);
        stemCells_[s]->setBounds(mirrored_ ? box.withTrimmedLeft(1) : box.withTrimmedRight(1));
    }
    loopRow_ = {};
    if (view_.transport) {
        auto transport = area.removeFromBottom(theme::size(30, 36, 46));
        area.removeFromBottom(1);
        const int width = theme::size(50, 56, 62);
        for (auto* cell : {&play_, &cue_, &sync_}) {
            cell->setBounds(transport.removeFromLeft(width));
            transport.removeFromLeft(1);
        }
        loopRow_ = transport;
    } else {
        for (auto* cell : {&play_, &cue_, &sync_}) cell->setBounds({});
    }
    shownLoops_ = 0;
    layoutLoops();
    if (view_.wave != DeckView::Wave::inside) { // el mapa de la canción ocupa lo que sobra
        overview_.setBounds(area);
        return;
    }
    overview_.setBounds(area.removeFromBottom(theme::size(30, 32, 34)));
    area.removeFromBottom(1);
    wavePane_.setBounds(area);
}

WavePane::WavePane(DeckComponent& deck, WaveformView& wave, Cell& out, Cell& in) : deck_(deck), wave_(wave), out_(out), in_(in) {
    setOpaque(true);
    for (auto* c : std::initializer_list<juce::Component*>{&wave_, &out_, &in_}) addAndMakeVisible(c);
}

void WavePane::resized() {
    auto area = getLocalBounds();
    if (alone_) area.removeFromLeft(27);
    wave_.setBounds(area);
    // Sobre la parte ya sonada, que es la que menos se mira.
    const int side = theme::size(20, 26, 32);
    auto corner = area.removeFromBottom(side).removeFromLeft(2 * side + 1);
    out_.setBounds(corner.removeFromLeft(side));
    in_.setBounds(corner.removeFromRight(side));
}

void WavePane::paint(juce::Graphics& g) {
    g.fillAll(theme::gap);
    if (!alone_) return;
    const auto colour = theme::decks[static_cast<size_t>(deck_.index()) % 2].main;
    auto label = getLocalBounds().removeFromLeft(26);
    g.setColour(theme::background);
    g.fillRect(label);
    g.setColour(colour);
    g.fillRect(label.removeFromLeft(3));
    g.setFont(theme::display(17.0f));
    g.drawText(deck_.index() == 0 ? "A" : "B", label, juce::Justification::centred);
}

bool WavePane::isInterestedInFileDrag(const juce::StringArray& files) { return deck_.isInterestedInFileDrag(files); }
void WavePane::filesDropped(const juce::StringArray& files, int x, int y) { deck_.filesDropped(files, x, y); }
void WavePane::fileDragEnter(const juce::StringArray& files, int x, int y) { deck_.fileDragEnter(files, x, y); }
void WavePane::fileDragExit(const juce::StringArray& files) { deck_.fileDragExit(files); }
bool WavePane::isInterestedInDragSource(const SourceDetails& details) { return deck_.isInterestedInDragSource(details); }
void WavePane::itemDropped(const SourceDetails& details) { deck_.itemDropped(details); }
void WavePane::itemDragEnter(const SourceDetails& details) { deck_.itemDragEnter(details); }
void WavePane::itemDragExit(const SourceDetails& details) { deck_.itemDragExit(details); }

void DeckComponent::updateZoom() {
    zoomOut_.setEnabled(zoomLevel() < WaveformView::kMaxZoom);
    zoomIn_.setEnabled(zoomLevel() > WaveformView::kMinZoom);
}

void DeckComponent::layoutPads() {
    // Los del tono son cuatro, más anchos.
    const int count = padMode_ == PadMode::key ? 4 : 8;
    auto r = stemRow_;
    for (int i = 0; i < count; ++i) {
        pads_[static_cast<size_t>(i)].setBounds(r.removeFromLeft((r.getWidth() - (count - 1 - i)) / (count - i)));
        r.removeFromLeft(1);
    }
}

// Caben los largos que caben; las flechas enseñan los demás.
void DeckComponent::layoutLoops() {
    const int total = static_cast<int>(loops_.size());
    auto r = loopRow_;
    if (r.isEmpty()) {
        for (auto& cell : loops_) cell.setVisible(false);
        shorter_.setBounds({});
        longer_.setBounds({});
        return;
    }
    shorter_.setBounds(r.removeFromLeft(kLoopArrow));
    r.removeFromLeft(1);
    longer_.setBounds(r.removeFromRight(kLoopArrow));
    r.removeFromRight(1);
    const bool first = shownLoops_ == 0;
    shownLoops_ = juce::jlimit(1, total, (r.getWidth() + 1) / (kLoopCell + 1));
    if (first) firstLoop_ = 8 - shownLoops_ + (shownLoops_ >= 6 ? 1 : 0); // con sitio, de 1/4 a 8
    firstLoop_ = juce::jlimit(0, total - shownLoops_, firstLoop_);
    for (int i = 0; i < total; ++i) {
        const int place = i - firstLoop_;
        const bool shown = place >= 0 && place < shownLoops_;
        loops_[static_cast<size_t>(i)].setVisible(shown);
        if (!shown) continue;
        loops_[static_cast<size_t>(i)].setBounds(r.removeFromLeft((r.getWidth() - (shownLoops_ - 1 - place)) / (shownLoops_ - place)));
        r.removeFromLeft(1);
    }
    shorter_.setEnabled(firstLoop_ > 0);
    longer_.setEnabled(firstLoop_ + shownLoops_ < total);
}
