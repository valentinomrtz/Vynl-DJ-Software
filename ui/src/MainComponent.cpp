#include "MainComponent.h"
#include "OutputRouting.h"
#include "Theme.h"

namespace {
constexpr int kDecks = 2;
constexpr int kTopBar = 52;
constexpr std::array<const char*, 4> kViews{"Clásica", "Ondas paralelas", "Con controladora", "Buscar música"};
constexpr juce::int64 kMinFreeSpace = 500'000'000; // al grabar
constexpr auto kDeviceKey = "audioDevice";

juce::File folderSetting(const juce::PropertiesFile& settings, const char* key, const juce::File& usual) {
    const auto chosen = settings.getValue(key);
    return juce::File::isAbsolutePath(chosen) ? juce::File(chosen) : usual;
}
juce::File stemsFolder(const juce::PropertiesFile& settings) {
    return folderSetting(settings, "stemsFolder", juce::File::getSpecialLocation(juce::File::currentExecutableFile).getSiblingFile("stems"));
}
juce::File stemsCache(const juce::PropertiesFile& settings) {
    // Ocupan mucho y se pueden rehacer: fuera de la carpeta que se sincroniza entre equipos.
    return folderSetting(settings, "stemsCache", juce::File::getSpecialLocation(juce::File::windowsLocalAppData).getChildFile("VYNL").getChildFile("stems"));
}
}

MainComponent::MainComponent(juce::PropertiesFile& settings, theme::Look& look)
    : settings_(settings), look_(look), engine_(kDecks),
      cues_(settings.getFile().getSiblingFile("hotcues.json")), grids_(settings.getFile().getSiblingFile("rejillas.json")),
      history_(settings.getFile().getSiblingFile("historial")),
      stems_(stemsFolder(settings), stemsCache(settings)), fx_(engine_, settings), mixer_(engine_),
      master_("MAIN", tr("Máster"), [] { return theme::text; }, 0.0, 0.8, 1.0),
      cueGain_("PHONES", tr("Volumen de auriculares"), [] { return theme::text; }, 0.0, 0.5, 1.0),
      cueMix_("CUE/MIX", tr("Mezcla de auriculares: de cue a máster"), [] { return theme::text; }, 0.0, 0.0, 1.0),
      split_(tr("DIVIDIR")), adjust_(tr("Ajustes")), record_("REC", [] { return theme::error; }), openFx_("FX"),
      sources_(traktor::findCollection(), SettingsComponent::musicFolder(settings)),
      map_(settings), panel_(settings, devices_, map_) {
    for (int i = 0; i < static_cast<int>(views_.size()); ++i) {
        auto& button = views_[static_cast<size_t>(i)];
        button.setTitle(tr("Vista: ") + tr(kViews[static_cast<size_t>(i)]));
        button.setTooltip(tr(kViews[static_cast<size_t>(i)]));
        button.onClick = [this, i] {
            settings_.setValue("view", i);
            panel_.refresh();
            setView(i);
        };
        addAndMakeVisible(button);
    }
    for (int i = 0; i < kDecks; ++i) {
        auto* deck = decks_.add(new DeckComponent(engine_, loader_, cues_, grids_, stems_, i));
        deck->onFileDropped = [this, i](const juce::File& file) { loadFile(i, file); };
        deck->onTrackChanged = [this] { sources_.setLoaded(decks_[0]->track(), decks_[1]->track()); };
        deck->onStems = [this] { sources_.stemsChanged(); };
        deck->onGridChanged = [this](const juce::File& file, double bpm) { sources_.setBpm(file, bpm); };
        const auto key = "keyLock" + juce::String(i);
        deck->setKeyLock(settings_.getBoolValue(key));
        const auto quantize = "quantize" + juce::String(i);
        deck->setQuantize(settings_.getBoolValue(quantize, true));
        deck->onQuantize = [this, quantize](bool on) { settings_.setValue(quantize, on); };
        deck->onKeyLock = [this, key](bool on) { settings_.setValue(key, on); };
        addAndMakeVisible(deck);
    }
    // Las dos ondas, siempre a la misma escala: así se comparan de un vistazo.
    for (auto* deck : decks_) {
        deck->setZoom(settings_.getDoubleValue("waveZoom", WaveformView::kUsualZoom));
        deck->onZoom = [this](double level) {
            settings_.setValue("waveZoom", level);
            for (auto* other : decks_) other->setZoom(level);
        };
    }
    decks_[0]->setOther(*decks_[1]);
    decks_[1]->setOther(*decks_[0]);
    for (const auto& [path, grid] : grids_.all()) sources_.setBpm(juce::File(path), grid.bpm);
    sources_.setHistory(history_);
    if (stems_.available()) sources_.onPrepareStems = [this](std::vector<juce::File> songs) { prepareStems(std::move(songs)); };
    sources_.hasStems = [this](const juce::File& song) { return stems_.cached(song); };
    sources_.onLoad = [this](int deck, const LocalTrack& track) { decks_[deck]->load(track); };
    sources_.reference = [this]() -> SourcesComponent::Reference {
        // El que suena; si no suena ninguno, el que tenga algo cargado.
        for (const bool mustPlay : {true, false})
            for (auto* deck : decks_)
                if (deck->track() != nullptr && (deck->state().playing || !mustPlay)) return {deck->bpmNow(), deck->keyNow()};
        return {};
    };

    master_.onValueChange = [this] { engine_.setMasterGain(static_cast<float>(master_.getValue())); };
    cueGain_.onValueChange = [this] { engine_.setCueGain(static_cast<float>(cueGain_.getValue())); };
    cueMix_.onValueChange = [this] { engine_.setCueMix(static_cast<float>(cueMix_.getValue())); };
    master_.onValueChange();
    cueGain_.onValueChange();
    cueMix_.onValueChange();
    split_.setClickingTogglesState(true);
    split_.setTitle(tr("Dividir: máster a la izquierda y cue a la derecha"));
    split_.onClick = [this] { updateRouting(); };
    adjust_.setTitle(tr("Abrir ajustes"));
    adjust_.onClick = [this] { showSettings(!panel_.isVisible()); };
    panel_.onClose = [this] { showSettings(false); };
    panel_.onTestLights = [this] { lightsUntil_ = juce::Time::getMillisecondCounter() + 2000; };
    panel_.onMusicFolder = [this](const juce::File& folder) { sources_.setMusic(folder); };
    panel_.onChange = [this](const juce::String& key) { apply(key); };
    openFx_.setTitle(tr("Abrir los efectos"));
    openFx_.setClickingTogglesState(true);
    openFx_.onClick = [this] {
        if (panel_.isVisible()) { // los ajustes los taparían
            openFx_.setToggleState(true, juce::dontSendNotification);
            showSettings(false);
        }
        resized();
        repaint();
    };
    record_.setTitle(tr("Grabar"));
    record_.setFillWhenOn([] { return theme::error; });
    record_.onClick = [this] { toggleRecording(); };
    for (auto* c : std::initializer_list<juce::Component*>{&fx_, &mixer_, &record_, &openFx_, &master_, &cueGain_, &cueMix_, &split_, &adjust_, &sources_})
        addAndMakeVisible(c);
    addChildComponent(panel_);

    connectController();
    for (const auto& key : panel_.keys())
        if (key != "language") apply(key);

    logo_ = juce::Drawable::parseSVGPath( // ui/images/logo.svg
        "M482 372.5A11.5 11.5 0 0 1 505 372.5V381.5A11.5 11.5 0 0 1 482 381.5ZM536 363.5A13.5 13.5 0 0 1 563 363.5V390.5A13.5 13.5 0 0 1 53"
        "6 390.5ZM595 352.0A16.0 16.0 0 0 1 627 352.0V397.0A16.0 16.0 0 0 1 595 397.0ZM659 336.0A17.0 17.0 0 0 1 693 336.0V411.0A17.0 17.0 "
        "0 0 1 659 411.0ZM726 309.5A17.5 17.5 0 0 1 761 309.5V426.5A17.5 17.5 0 0 1 726 426.5ZM795 279.5A18.5 18.5 0 0 1 832 279.5V447.5A18"
        ".5 18.5 0 0 1 795 447.5ZM869 243.5A18.5 18.5 0 0 1 906 243.5V473.5A18.5 18.5 0 0 1 869 473.5ZM942 279.5A18.5 18.5 0 0 1 979 279.5V"
        "447.5A18.5 18.5 0 0 1 942 447.5ZM1013 310.0A18.0 18.0 0 0 1 1049 310.0V426.0A18.0 18.0 0 0 1 1013 426.0ZM1082 336.0A17.0 17.0 0 0 "
        "1 1116 336.0V411.0A17.0 17.0 0 0 1 1082 411.0ZM1148 352.0A16.0 16.0 0 0 1 1180 352.0V397.0A16.0 16.0 0 0 1 1148 397.0ZM1212 363.5A"
        "13.5 13.5 0 0 1 1239 363.5V390.5A13.5 13.5 0 0 1 1212 390.5ZM1270 372.5A11.5 11.5 0 0 1 1293 372.5V381.5A11.5 11.5 0 0 1 1270 381."
        "5ZM300 535H352L462.5 632.7L573 535H624L494 650Q481.5 661 462.5 661Q443.5 661 430 650ZM635 535H687.5L774.5 590L861.5 535H914L793.5 "
        "616.5V661H756V616.5ZM933 661V567Q933 535 965 535Q981 535 994 541L1152 630.5V535H1190V629Q1190 661 1156 661Q1141 661 1129 655L971 5"
        "65.5V661ZM1226 535H1264V612Q1264 629 1281 629H1469V661H1270Q1226 661 1226 621Z");
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setSize(1280, 800);
    if (settings_.getBoolValue("gpu", true)) gpu_.attachTo(*this);

    vblank_ = juce::VBlankAttachment(this, [this] {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (maxFps_ > 0 && now - lastFrame_ < 1000.0 / maxFps_ - 4.0) return;
        lastFrame_ = now;
        refresh();
    });
    if (!settings_.getBoolValue("openAudio", true)) return; // para las pruebas
    showDevice(tr("Abriendo la salida de audio..."), false);
    updateRouting();
    // Abrir la salida puede tardar segundos (JUCE sondea los formatos): primero se ve la ventana.
    juce::Timer::callAfterDelay(100, [safe = SafePointer(this)] {
        if (safe == nullptr) return;
        safe->openAudio();
        safe->hercules_.start();
    });
}

void MainComponent::apply(const juce::String& key) {
    const auto value = panel_.value(key);
    const auto eachDeck = [this](auto&& act) { for (auto* deck : decks_) act(*deck); };
    const auto redraw = [this] { // las ondas y las listas guardan dibujos hechos
        auto* top = getTopLevelComponent();
        top->sendLookAndFeelChange();
        top->repaint();
    };
    if (key == "language") {
        const bool wasEnglish = lang::english;
        lang::use(value.toString() == "en");
        if (lang::english == wasEnglish) return;
        retranslate(*this, wasEnglish);
        eachDeck([](auto& d) { d.languageChanged(); });
        fx_.rename();
        sources_.languageChanged();
        panel_.refresh();
        for (size_t i = 0; i < views_.size(); ++i) views_[i].setTooltip(tr(kViews[i]));
        timerCallback();
    } else if (key == "colourProfile") {
        theme::apply(value.toString(), look_);
        redraw();
    } else if (key == "waveColours") {
        theme::waveStyle = static_cast<theme::WaveStyle>(static_cast<int>(value));
        redraw();
    } else if (key == "density") {
        theme::density = static_cast<theme::Density>(static_cast<int>(value));
        eachDeck([](auto& d) { d.resized(); d.wavePane().resized(); });
        mixer_.resized();
        sources_.densityChanged();
        panel_.resized();
        resized();
        repaint();
    } else if (key == "view" || key == "showFx" || key == "showMixer") {
        setView(static_cast<int>(panel_.value("view")));
    } else if (key == "maxFps") {
        maxFps_ = static_cast<int>(value);
    } else if (key == "tempoRange") {
        eachDeck([&](auto& d) { d.setTempoRange(static_cast<double>(value)); });
    } else if (key == "bend") {
        eachDeck([&](auto& d) { d.setBendAmount(static_cast<double>(value)); });
    } else if (key == "platterBrake") {
        for (int i = 0; i < kDecks; ++i) engine_.setPlatter(i, 0.0, static_cast<double>(value));
    } else if (key == "fastCrossfader") {
        mixer_.setFastCrossfader(static_cast<int>(value) != 0);
    } else if (key == "autoGain") {
        eachDeck([&](auto& d) { d.setAutoGain(static_cast<int>(value) != 0); });
    } else if (key == "limiter") {
        engine_.setLimiter(static_cast<int>(value) != 0);
    } else if (key == "softTakeover") {
        softTakeover_ = static_cast<int>(value) != 0;
    } else if (key == "startAt") {
        eachDeck([&](auto& d) { d.setStartAt(static_cast<DeckComponent::StartAt>(static_cast<int>(value))); });
    } else if (key == "timeLeft") {
        eachDeck([&](auto& d) { d.setTimeLeft(static_cast<int>(value) != 0); });
    } else if (key == "autoStems") {
        eachDeck([&](auto& d) { d.setAutoStems(static_cast<int>(value) != 0); });
    } else if (key == "dimPlayed") {
        sources_.setDimPlayed(static_cast<int>(value) != 0);
    }
}

void MainComponent::setView(int view) {
    using Wave = DeckView::Wave;
    view_ = juce::jlimit(0, static_cast<int>(kViews.size()) - 1, view);
    for (int i = 0; i < static_cast<int>(views_.size()); ++i) views_[static_cast<size_t>(i)].setToggleState(i == view_, juce::dontSendNotification);
    const bool own = view_ < 2; // las otras dos dejan los controles para la controladora o la lista
    fxWanted_ = own && static_cast<int>(panel_.value("showFx")) != 0; // resized() los coloca
    mixer_.setVisible(own && static_cast<int>(panel_.value("showMixer")) != 0);
    for (auto* deck : decks_) {
        const auto wave = view_ == 0 ? Wave::inside : view_ == 3 ? Wave::none : Wave::outside;
        if (wave == Wave::outside) addAndMakeVisible(deck->wavePane(), 0);
        deck->setView({wave, view_ != 2, view_ != 3, own});
    }
    resized();
    repaint();
}

void MainComponent::openAudio() {
    const auto saved = settings_.getXmlValue(kDeviceKey);
    deviceError_ = devices_.initialise(0, routing::kWantedOutputs, saved.get(), true);
    updateRouting(); // antes de que empiece a sonar
    devices_.addChangeListener(this);
    devices_.addAudioCallback(this);
    startTimer(500);
    timerCallback();
}

void MainComponent::connectController() {
    hercules_.onConnection = [this](bool connected, const juce::String& error) {
        for (const auto& [note, binding] : std::exchange(pressed_, {})) run(binding, false); // nada se queda pulsado si se tira del cable
        layer_ = false;
        jogMode_ = JogMode::mix;
        holds_.clear();
        panel_.setConnected(connected);
        notice(error.isNotEmpty() ? error : connected ? tr("Hercules MP3 e2 conectada") : tr("Hercules MP3 e2 desconectada"), error.isNotEmpty());
    };
    hercules_.onButton = [this](int note, bool down) {
        if (panel_.isVisible()) panel_.diagram().button(note, down);
        if (down) {
            pressed_[note] = map_.resolve(note, layer_);
            run(pressed_[note], true);
        } else if (const auto it = pressed_.find(note); it != pressed_.end()) {
            const auto binding = it->second;
            pressed_.erase(it);
            run(binding, false);
        }
    };
    hercules_.onKnob = [this](int number, float position) {
        panel_.diagram().knob(number, position);
        turn(number, map_.at(number, 0), position);
    };
    hercules_.onPitch = [this](int deck, int steps) {
        if (panel_.isVisible()) panel_.diagram().turned(0x32 + deck);
        decks_[deck]->nudgeTempo((layer_ ? 0.5 : 0.05) * map_.feel(Feel::pitch) * steps);
    };
    // El jog envía hasta unos 380 pasos por segundo al girarlo rápido (medido).
    hercules_.onJog = [this](int index, int steps) {
        if (panel_.isVisible()) panel_.diagram().turned(0x30 + index);
        auto& deck = *decks_[index];
        if (layer_) { // recorre la lista
            jogRows_ += steps * map_.feel(Feel::jogList) / 12.0;
            if (const int rows = static_cast<int>(jogRows_); rows != 0) {
                sources_.moveSelection(rows);
                jogRows_ -= rows;
            }
        } else if (jogMode_ == JogMode::scratch) { // 128 pasos por vuelta: como un vinilo a 33
            deck.scratch(0.014 * map_.feel(Feel::jogScratch) * steps);
        } else if (jogMode_ == JogMode::search) {
            deck.skip(0.05 * map_.feel(Feel::jogSearch) * steps);
        } else if (deck.state().playing) {
            deck.jog(0.001 * map_.feel(Feel::jogMix) * steps);
        } else {
            deck.jog(0.005 * map_.feel(Feel::jogPaused) * steps);
        }
    };
}

namespace {
size_t from(Command command, Command first) { return static_cast<size_t>(command) - static_cast<size_t>(first); }
}

void MainComponent::run(const Binding& b, bool down) {
    using C = Command;
    auto& deck = *decks_[b.deck];
    // Los que también hacen algo al soltar.
    if (b.command == C::cue) return deck.cue(down);
    if (b.command == C::bendDown || b.command == C::bendUp) return deck.bend(!down ? 0 : b.command == C::bendUp ? 1 : -1);
    if (b.command == C::censor) return deck.censor(down);
    if (b.command >= C::hotCue1 && b.command <= C::hotCue8) return deck.hotCue(from(b.command, C::hotCue1), down);
    if (b.command >= C::roll8 && b.command <= C::roll1) return deck.roll(0.125 * (1 << from(b.command, C::roll8)), down);
    if (b.command == C::layer) {
        layer_ = down;
        return;
    }
    if (!down) return;
    if (b.command >= C::loop8th && b.command <= C::loop16) return deck.loop(0.125 * (1 << from(b.command, C::loop8th)));
    if (b.command >= C::stemDrums && b.command <= C::stemVocals) return deck.toggleStem(from(b.command, C::stemDrums));
    if (b.command >= C::swapDrums && b.command <= C::swapVocals) return deck.swapStem(from(b.command, C::swapDrums));
    if (b.command >= C::fx11 && b.command <= C::fx23) {
        const int place = static_cast<int>(from(b.command, C::fx11));
        return fx_.toggle(place / vynl::kFxSlots, place % vynl::kFxSlots);
    }
    switch (b.command) {
        case C::play: return deck.togglePlay();
        case C::sync: return deck.sync();
        case C::keyLock: return deck.toggleKeyLock();
        case C::headphones: return mixer_.toggleHeadphones(b.deck);
        case C::load: return sources_.loadSelected(b.deck);
        case C::beatsBack: return deck.jumpBeats(-4);
        case C::beatsForward: return deck.jumpBeats(4);
        case C::fxAssign1: return fx_.toggleAssign(0, b.deck);
        case C::fxAssign2: return fx_.toggleAssign(1, b.deck);
        case C::listUp: return sources_.moveSelection(-1);
        case C::listDown: return sources_.moveSelection(1);
        case C::folderOut: return sources_.folderOut();
        case C::folderIn: return sources_.folderIn();
        case C::beatsBack16: return deck.jumpBeats(-16);
        case C::beatsForward16: return deck.jumpBeats(16);
        case C::keyDown: return deck.shiftKey(-1);
        case C::keyUp: return deck.shiftKey(1);
        case C::keyMatch: return deck.matchKey();
        case C::slip: return deck.toggleSlip();
        case C::quantize: return deck.toggleQuantize();
        case C::reverse: return deck.toggleReverse();
        case C::loopIn: return deck.loopEdge(false);
        case C::loopOut: return deck.loopEdge(true);
        case C::loopHalf: return deck.scaleLoop(0.5);
        case C::loopDouble: return deck.scaleLoop(2.0);
        case C::loopBack: return deck.moveLoop(-1);
        case C::loopForward: return deck.moveLoop(1);
        case C::jogScratch: jogMode_ = jogMode_ == JogMode::scratch ? JogMode::mix : JogMode::scratch; return;
        case C::jogSearch: jogMode_ = jogMode_ == JogMode::search ? JogMode::mix : JogMode::search; return;
        case C::zoomIn: return decks_[0]->zoom(0.5);
        case C::zoomOut: return decks_[0]->zoom(2.0);
        case C::nextView: return views_[static_cast<size_t>(view_ + 1) % views_.size()].onClick();
        case C::record: return toggleRecording();
        default: return;
    }
}

juce::Slider* MainComponent::sliderFor(const Binding& b) {
    using C = Command;
    using M = MixerComponent::Control;
    switch (b.command) {
        case C::volume: return &mixer_.control(b.deck, M::volume);
        case C::high: return &mixer_.control(b.deck, M::high);
        case C::mid: return &mixer_.control(b.deck, M::mid);
        case C::low: return &mixer_.control(b.deck, M::low);
        case C::gain: return &mixer_.control(b.deck, M::gain);
        case C::filter: return &mixer_.control(b.deck, M::filter);
        case C::fxMix1: return &fx_.mix(0);
        case C::fxMix2: return &fx_.mix(1);
        case C::crossfader: return &mixer_.crossfader();
        default: return nullptr;
    }
}

// Si lo de la pantalla se ha movido por otro lado, el mando físico no pega un salto: no hace nada
// hasta que pasa por donde está el de la pantalla.
void MainComponent::turn(int control, const Binding& b, float position) {
    auto* slider = sliderFor(b);
    if (slider == nullptr) return;
    const double low = slider->getMinimum(), range = slider->getMaximum() - low, at = position;
    const double now = (slider->getValue() - low) / range;
    auto& hold = holds_[control];
    const bool held = hold.slider == slider && std::abs(hold.sent - now) < 0.005;
    const bool crossed = hold.slider == slider && hold.last >= 0.0 && (hold.last - now) * (at - now) <= 0.0;
    const bool take = !softTakeover_ || hold.last < 0.0 || held || crossed || std::abs(at - now) < 0.03;
    hold.last = at;
    hold.slider = slider;
    hold.sent = take ? at : -1.0;
    if (take) slider->setValue(low + at * range, juce::sendNotificationSync);
}

bool MainComponent::lit(const Binding& b) const {
    using C = Command;
    const auto& deck = *decks_[b.deck];
    if (b.command >= C::loop8th && b.command <= C::loop16) return deck.loops(0.125 * (1 << from(b.command, C::loop8th)));
    if (b.command >= C::hotCue1 && b.command <= C::hotCue8) return deck.hasHotCue(from(b.command, C::hotCue1));
    if (b.command >= C::stemDrums && b.command <= C::stemVocals) return deck.stemOn(from(b.command, C::stemDrums));
    if (b.command >= C::fx11 && b.command <= C::fx23) {
        const int place = static_cast<int>(from(b.command, C::fx11));
        return fx_.isOn(place / vynl::kFxSlots, place % vynl::kFxSlots);
    }
    switch (b.command) {
        case C::play: return deck.state().playing;
        case C::cue: return deck.track() != nullptr && !deck.state().playing;
        case C::keyLock: return deck.keyLocked();
        case C::headphones: return mixer_.headphones(b.deck);
        case C::fxAssign1: return fx_.assigned(0, b.deck);
        case C::fxAssign2: return fx_.assigned(1, b.deck);
        case C::slip: return deck.state().slip;
        case C::quantize: return deck.quantized();
        case C::reverse: return deck.state().reverse;
        case C::loopIn: return deck.loopOpen();
        case C::loopOut: return deck.state().looping;
        case C::jogScratch: return jogMode_ == JogMode::scratch;
        case C::jogSearch: return jogMode_ == JogMode::search;
        case C::layer: return layer_;
        case C::record: return recorder_.active();
        default: return false;
    }
}

void MainComponent::updateLights() {
    if (!hercules_.connected()) return;
    const auto now = juce::Time::getMillisecondCounter();
    if (lightsUntil_ != 0 && now > lightsUntil_) lightsUntil_ = 0;
    for (const auto& control : ControllerDiagram::controls())
        if (control.shape == ControllerDiagram::Shape::button) {
            const auto held = pressed_.find(control.id); // lo que no tiene estado se enciende mientras se pulsa
            hercules_.light(control.id, lightsUntil_ != 0 || held != pressed_.end() || lit(map_.resolve(control.id, layer_)));
        }
}

void MainComponent::refresh() {
    if (!audioRunning_) {
        // Sin callback nadie atiende las órdenes: se aplican aquí, sin avanzar el audio.
        const juce::SpinLock::ScopedTryLockType lock(engineLock_);
        if (lock.isLocked()) engine_.process(nullptr, 0, 0);
    }
    for (int i = 0; i < kDecks; ++i) {
        decks_[i]->refresh(audioRunning_);
        mixer_.refresh(i, decks_[i]->state());
    }
    for (auto* deck : decks_) deck->refreshPhase(); // con los dos decks ya leídos
    if (const int active = fx_.activeCount(); active != fxActive_) { // con la fila cerrada, que se sepa
        fxActive_ = active;
        openFx_.setBadge(active > 0 ? juce::String(active) : juce::String(), [] { return theme::cue; });
    }
    updateLights();
    updateHistory();
}

// Una canción cuenta como pinchada cuando se la ha oído un rato, no por cargarla o probarla en cascos.
void MainComponent::updateHistory() {
    const auto now = juce::Time::getMillisecondCounter();
    const double elapsed = juce::jlimit(0.0, 0.2, (now - heardTime_) / 1000.0);
    heardTime_ = now;
    for (int i = 0; i < kDecks; ++i) {
        const auto& state = decks_[i]->state();
        const auto* track = decks_[i]->track();
        auto& heard = heard_[static_cast<size_t>(i)];
        if (state.track != heard.track) heard = {state.track, {}, 0.0, false};
        if (track == nullptr || heard.noted || !state.playing || state.peak < 0.001f || !mixer_.audible(i)) continue;
        if (heard.seconds == 0.0) heard.since = juce::Time::getCurrentTime();
        heard.seconds += elapsed;
        if (heard.seconds < settings_.getDoubleValue("historySeconds", 20.0)) continue;
        heard.noted = true;
        if (!history_.add({heard.since, i, track->title, track->artist, track->bpm, juce::String(vynl::camelot(track->key)), track->file}))
            notice(tr("No se ha podido guardar el historial"), true);
        sources_.setHistory(history_);
    }
}

void MainComponent::prepareStems(std::vector<juce::File> songs) {
    if (preparing_ != nullptr) preparing_->cancelled = true;
    preparing_.reset();
    toPrepare_ = std::move(songs);
    prepared_ = 0;
    if (toPrepare_.empty()) {
        sources_.setPreparing(0, 0);
        return sources_.say(tr("Stems: parado. Lo que estaba hecho se guarda"), false);
    }
    prepareNext();
}

// De una en una: si un deck pide los suyos, solo espera a que acabe la que está en marcha.
void MainComponent::prepareNext() {
    const int total = static_cast<int>(toPrepare_.size());
    if (prepared_ == toPrepare_.size()) {
        preparing_.reset();
        sources_.setPreparing(0, 0);
        return sources_.say(total == 1 ? tr("Stems listos") : tr("Stems listos en ") + juce::String(total) + tr(" canciones"), false);
    }
    const auto song = toPrepare_[prepared_];
    sources_.setPreparing(static_cast<int>(prepared_), total);
    sources_.say(tr("Stems de ") + song.getFileNameWithoutExtension(), false);
    preparing_ = std::make_shared<StemService::Request>();
    const std::weak_ptr<StemService::Request> mine = preparing_;
    const auto current = [safe = SafePointer(this), mine] { return safe != nullptr && safe->preparing_ != nullptr && safe->preparing_ == mine.lock(); };
    preparing_->onProgress = [this, current, song](int done, int pieces) {
        if (current()) sources_.say(tr("Stems de ") + song.getFileNameWithoutExtension() + ", " + juce::String(100 * done / std::max(1, pieces)) + " %", false);
    };
    preparing_->onDone = [this, current, song](StemService::Result, const juce::String& error) {
        if (!current()) return;
        if (error.isNotEmpty()) { // suele ser memoria o disco: con las demás pasaría lo mismo
            preparing_.reset();
            sources_.setPreparing(0, 0);
            return sources_.say(tr("Stems de ") + song.getFileNameWithoutExtension() + ": " + error, true);
        }
        sources_.stemsChanged();
        for (auto* deck : decks_) deck->stemsPrepared(song);
        ++prepared_;
        prepareNext();
    };
    stems_.request(song, StemService::kOnlyPrepare, preparing_);
}

MainComponent::~MainComponent() {
    if (preparing_ != nullptr) preparing_->cancelled = true;
    gpu_.detach();
    panel_.close();
    devices_.removeAudioCallback(this);
    devices_.removeChangeListener(this);
    devices_.closeAudioDevice();
}

void MainComponent::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs,
                                                     int outputCount, int frames,
                                                     const juce::AudioIODeviceCallbackContext&) {
    const juce::ScopedNoDenormals noDenormals;
    const juce::SpinLock::ScopedTryLockType lock(engineLock_);
    if (lock.isLocked()) {
        const bool record = recorder_.active() && frames <= recording_.getNumSamples()
                         && recorder_.sampleRate() == sampleRate_;
        engine_.process(outputs, outputCount, frames, record ? recording_.getArrayOfWritePointers() : nullptr);
        if (record) recorder_.write(recording_.getArrayOfReadPointers(), frames);
        return;
    }
    for (int c = 0; c < outputCount; ++c)
        if (outputs[c] != nullptr) juce::FloatVectorOperations::clear(outputs[c], frames);
}

void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    const juce::SpinLock::ScopedLockType lock(engineLock_); // el audio aún no ha empezado
    sampleRate_ = device->getCurrentSampleRate();
    engine_.prepare(sampleRate_);
    recording_.setSize(2, std::max(8192, 2 * device->getCurrentBufferSizeSamples()));
    audioRunning_ = true;
}

void MainComponent::changeListenerCallback(juce::ChangeBroadcaster*) {
    if (devices_.getCurrentAudioDevice() != nullptr) deviceError_.clear();
    if (const auto xml = devices_.createStateXml()) settings_.setValue(kDeviceKey, xml.get());
    updateRouting();
    timerCallback();
}

void MainComponent::chooseOutputs() {
    auto* device = devices_.getCurrentAudioDevice();
    if (device == nullptr) return;

    const auto id = device->getTypeName() + "/" + device->getName();
    // Al arrancar se respeta lo guardado; después, cambiar de tarjeta reabre todos los canales.
    const bool newDevice = deviceId_.isNotEmpty() && deviceId_ != id;
    deviceId_ = id;

    std::optional<int> native;
    if (const auto channels = device->getDefaultOutputChannels()) native = channels->countNumberOfSetBits();
    const int physical = routing::physicalOutputs(device->getOutputChannelNames().size(), native,
                                                  device->getTypeName().containsIgnoreCase("Exclusive"));
    const auto active = device->getActiveOutputChannels();
    const int wanted = routing::outputsToOpen(active.getHighestBit() + 1, physical, newDevice);

    auto setup = devices_.getAudioDeviceSetup();
    juce::BigInteger channels;
    channels.setRange(0, wanted, true);
    if (active.getHighestBit() + 1 == wanted || setup.outputChannels == channels) return;
    setup.useDefaultOutputChannels = false;
    setup.outputChannels = channels;
    deviceError_ = devices_.setAudioDeviceSetup(setup, false);
}

void MainComponent::updateRouting() {
    chooseOutputs();
    auto* device = devices_.getCurrentAudioDevice();
    const int outputs = device != nullptr ? device->getActiveOutputChannels().countNumberOfSetBits() : 0;
    if (split_.isVisible() != (outputs == 2)) {
        split_.setVisible(outputs == 2);
        resized();
        repaint();
    }
    engine_.setTwoChannelMode(split_.getToggleState() ? vynl::TwoChannelMode::splitCue
                                                      : vynl::TwoChannelMode::masterStereo);
}

void MainComponent::notice(const juce::String& text, bool failed) {
    noticeUntil_ = 0;
    showDevice(text, failed);
    noticeUntil_ = juce::Time::getMillisecondCounter() + 8000;
}

void MainComponent::toggleRecording() {
    if (recorder_.active()) return stopRecording();
    if (!audioRunning_) return notice(tr("Sin salida de audio no hay nada que grabar"), true);
    const auto folder = SettingsComponent::recordingsFolder(settings_);
    if (const auto error = recorder_.start(folder, sampleRate_); error.isNotEmpty()) return notice(error, true);
    record_.setToggleState(true, juce::dontSendNotification);
    checkRecording();
}

void MainComponent::stopRecording(const juce::String& reason) {
    recorder_.stop();
    record_.setToggleState(false, juce::dontSendNotification);
    record_.setButtonText("REC");
    const bool lost = recorder_.lostAudio();
    notice((reason.isNotEmpty() ? reason + "\n" : lost ? tr("Guardado, pero el disco iba lento y faltan trozos") + "\n" : tr("Guardado en") + "\n")
               + recorder_.file().getFullPathName(), reason.isNotEmpty() || lost);
}

void MainComponent::checkRecording() {
    if (!recorder_.active()) return;
    if (audioRunning_ && recorder_.sampleRate() != sampleRate_) return stopRecording(tr("La salida de audio ha cambiado: grabación terminada"));
    if (recorder_.file().getBytesFreeOnVolume() < kMinFreeSpace) return stopRecording(tr("Queda poco disco: grabación terminada"));
    const int s = static_cast<int>(recorder_.seconds());
    record_.setButtonText((s >= 3600 ? juce::String(s / 3600) + ":" + juce::String(s / 60 % 60).paddedLeft('0', 2) : juce::String(s / 60))
                          + ":" + juce::String(s % 60).paddedLeft('0', 2));
}

void MainComponent::showDevice(const juce::String& text, bool failed) {
    if (noticeUntil_ != 0) { // un aviso se deja leer
        if (juce::Time::getMillisecondCounter() < noticeUntil_) return;
        noticeUntil_ = 0;
    }
    if (text == deviceText_ && failed == deviceFailed_) return;
    deviceText_ = text;
    deviceFailed_ = failed;
    repaint(deviceArea_);
}

void MainComponent::timerCallback() {
    engine_.collect();
    checkRecording();
    if (const auto now = juce::Time::getCurrentTime().toString(false, true, false, true); now != clock_) {
        clock_ = now;
        repaint(clockArea_);
    }
    auto* device = devices_.getCurrentAudioDevice();
    if (device == nullptr)
        return showDevice(deviceError_.isNotEmpty() ? deviceError_ : tr("Sin salida de audio: elige una en Ajustes"), true);
    const double ms = 1000.0 * device->getCurrentBufferSizeSamples() / device->getCurrentSampleRate();
    const int xruns = device->getXRunCount();
    showDevice(device->getName() + "\n" + juce::String(device->getActiveOutputChannels().countNumberOfSetBits()) + tr(" canales, ")
                   + juce::String(ms, 1) + " ms, CPU " + juce::String(juce::roundToInt(100.0 * devices_.getCpuUsage())) + " %"
                   + (xruns > 0 ? ", " + juce::String(xruns) + tr(" cortes") : juce::String()),
               false);
}

void MainComponent::showSettings(bool on) {
    adjust_.setToggleState(on, juce::dontSendNotification);
    on ? panel_.open() : panel_.close();
}

bool MainComponent::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress('f', juce::ModifierKeys::ctrlModifier, 0)) {
        sources_.focusSearch();
        return true;
    }
    if (const auto c = key.getTextCharacter(); c == '+' || c == '-') {
        decks_[0]->zoom(c == '+' ? 0.5 : 2.0);
        return true;
    }
    if (key != juce::KeyPress::spaceKey) return false;
    decks_.getFirst()->togglePlay();
    return true;
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::gap);
    g.setColour(theme::background);
    g.fillRect(getLocalBounds().removeFromTop(kTopBar));
    g.setColour(theme::text);
    g.fillPath(logo_, logo_.getTransformToScaleToFit(14.0f, 7.0f, 106.0f, kTopBar - 14.0f, true));

    g.setFont(theme::body(12.0f));
    g.setColour(deviceFailed_ ? theme::error : theme::dimText);
    g.drawFittedText(deviceText_, deviceArea_, juce::Justification::centredLeft, 2);
    g.setColour(theme::text);
    g.setFont(theme::strong(15.0f));
    g.drawText(clock_, clockArea_, juce::Justification::centred);
}

void MainComponent::resized() {
    auto area = getLocalBounds();
    auto top = area.removeFromTop(kTopBar);
    const auto cell = [&top](juce::Component& c, int width) {
        c.setBounds(top.removeFromRight(width));
        top.removeFromRight(1);
    };
    cell(adjust_, 76);
    for (size_t i = views_.size(); i-- > 0;) cell(views_[i], 34);
    openFx_.setVisible(fxWanted_ && lowScreen());
    if (openFx_.isVisible()) cell(openFx_, 64);
    top.removeFromRight(6);
    cell(record_, 64);
    clockArea_ = top.removeFromRight(64);
    if (split_.isVisible()) cell(split_, 76);
    top.removeFromRight(6);
    for (auto* knob : {&cueMix_, &cueGain_, &master_}) knob->setBounds(top.removeFromRight(62).reduced(0, 3));
    top.removeFromLeft(136);
    deviceArea_ = top.reduced(4, 6);
    area.removeFromTop(1);
    panel_.setBounds(area);

    fx_.setVisible(fxWanted_ && (!lowScreen() || openFx_.getToggleState()));
    fx_.setTwoLines(lowScreen() && theme::density == theme::Density::touch);
    if (fx_.isVisible() && !lowScreen()) {
        fx_.setBounds(area.removeFromTop(fx_.height(false)));
        area.removeFromTop(1);
    }
    const int needed = decks_[0]->neededHeight();
    if (view_ == 1 || view_ == 2) { // las dos ondas, una sobre otra y a la misma escala
        const int decksHeight = view_ == 1 ? std::max(needed, mixer_.isVisible() ? 214 : 0) : needed;
        const int share = view_ == 1 ? 34 : 56; // en %, de lo que queda
        const int wave = juce::jlimit(56, 220, (area.getHeight() - decksHeight) * share / 200);
        for (auto* deck : decks_) {
            deck->wavePane().setBounds(area.removeFromTop(wave));
            area.removeFromTop(1);
        }
        auto decks = area.removeFromTop(decksHeight);
        area.removeFromTop(1);
        placeFx(area);
        sources_.setBounds(area);
        layoutDecks(decks, 290);
        return;
    }
    const int height = view_ == 3 ? needed : juce::jlimit(needed + 100, needed + 300, area.getHeight() * 55 / 100);
    const auto decks = area.removeFromTop(std::max(height, mixer_.isVisible() ? 310 : 0));
    area.removeFromTop(1);
    placeFx(area);
    sources_.setBounds(area);
    layoutDecks(decks, 230);
}

// Bajo los decks: al abrir los efectos solo encoge la lista, y nada de lo que se toca se mueve.
void MainComponent::placeFx(juce::Rectangle<int>& area) {
    if (!fx_.isVisible() || !lowScreen()) return;
    fx_.setBounds(area.removeFromTop(fx_.height(theme::density == theme::Density::touch)));
    area.removeFromTop(1);
}

void MainComponent::layoutDecks(juce::Rectangle<int> area, int mixer) {
    if (mixer_.isVisible()) {
        const int width = (area.getWidth() - mixer) / 2;
        decks_[0]->setBounds(area.removeFromLeft(width - 1));
        decks_[1]->setBounds(area.removeFromRight(width - 1));
        mixer_.setBounds(area.reduced(1, 0));
        return;
    }
    decks_[0]->setBounds(area.removeFromLeft(area.getWidth() / 2));
    decks_[1]->setBounds(area.withTrimmedLeft(1));
}
