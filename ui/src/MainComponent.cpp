#include "MainComponent.h"
#include "OutputRouting.h"
#include "Theme.h"

namespace {
constexpr int kDecks = 2;
constexpr int kTopBar = 58, kFxBar = 56;
constexpr juce::int64 kMinFreeSpace = 500'000'000; // al grabar
constexpr auto kDeviceKey = "audioDevice";
constexpr auto kProfileKey = "colourProfile";
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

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
juce::File musicFolder(const juce::PropertiesFile& settings) {
    const auto chosen = settings.getValue("musicFolder");
    return juce::File::isAbsolutePath(chosen) ? juce::File(chosen)
        : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("DJ");
}
}

MainComponent::MainComponent(juce::PropertiesFile& settings, theme::Look& look)
    : settings_(settings), look_(look), engine_(kDecks),
      cues_(settings.getFile().getSiblingFile("hotcues.json")),
      stems_(stemsFolder(settings), stemsCache(settings)), fx_(engine_, settings), mixer_(engine_),
      master_("MAIN", utf8("Máster"), [] { return theme::text; }, 0.0, 0.8, 1.0),
      cueGain_("PHONES", "Volumen de auriculares", [] { return theme::text; }, 0.0, 0.5, 1.0),
      cueMix_("CUE/MIX", utf8("Mezcla de auriculares: de cue a máster"), [] { return theme::text; }, 0.0, 0.0, 1.0),
      split_("DIVIDIR"), audio_("Audio"), record_("REC", [] { return theme::error; }),
      sources_({makeSpotify(settings.getFile().getParentDirectory()), makeSoundCloud(settings.getFile().getParentDirectory())},
               traktor::findCollection(), musicFolder(settings)) {
    const auto active = theme::apply(settings_.getValue(kProfileKey), look_);
    for (int i = 0; i < static_cast<int>(theme::profiles().size()); ++i) {
        const auto& profile = theme::profiles()[static_cast<size_t>(i)];
        profile_.addItem(profile.name, i + 1);
        if (profile.id == active) profile_.setSelectedId(i + 1, juce::dontSendNotification);
    }
    profile_.setTitle("Perfil de color");
    profile_.setWantsKeyboardFocus(false);
    profile_.onChange = [this] { chooseProfile(profile_.getSelectedItemIndex()); };

    for (int i = 0; i < kDecks; ++i) {
        auto* deck = decks_.add(new DeckComponent(engine_, loader_, cues_, stems_, i));
        deck->onFileDropped = [this, i](const juce::File& file) { loadFile(i, file); };
        deck->onTrackChanged = [this] { sources_.setLoaded(decks_[0]->track(), decks_[1]->track()); };
        const auto key = "keyLock" + juce::String(i);
        deck->setKeyLock(settings_.getBoolValue(key));
        deck->onKeyLock = [this, key](bool on) { settings_.setValue(key, on); };
        addAndMakeVisible(deck);
    }
    decks_[0]->setOther(*decks_[1]);
    decks_[1]->setOther(*decks_[0]);
    sources_.onLoad = [this](int deck, const LocalTrack& track) { decks_[deck]->load(track); };
    sources_.reference = [this]() -> SourcesComponent::Reference {
        // El que suena; si no suena ninguno, el que tenga algo cargado.
        for (const bool mustPlay : {true, false})
            for (auto* deck : decks_)
                if (deck->track() != nullptr && (deck->state().playing || !mustPlay)) return {deck->bpmNow(), deck->track()->key};
        return {};
    };

    master_.onValueChange = [this] { engine_.setMasterGain(static_cast<float>(master_.getValue())); };
    cueGain_.onValueChange = [this] { engine_.setCueGain(static_cast<float>(cueGain_.getValue())); };
    cueMix_.onValueChange = [this] { engine_.setCueMix(static_cast<float>(cueMix_.getValue())); };
    master_.onValueChange();
    cueGain_.onValueChange();
    cueMix_.onValueChange();
    split_.setClickingTogglesState(true);
    split_.setTitle(utf8("Dividir: máster a la izquierda y cue a la derecha"));
    split_.onClick = [this] { updateRouting(); };
    audio_.onClick = [this] { showAudioSettings(); };
    record_.setTitle("Grabar");
    record_.setFillWhenOn([] { return theme::error; });
    record_.onClick = [this] { toggleRecording(); };
    for (auto* c : std::initializer_list<juce::Component*>{&fx_, &mixer_, &record_, &master_, &cueGain_, &cueMix_, &split_, &audio_, &profile_, &sources_})
        addAndMakeVisible(c);

    connectController();

    logo_ = juce::Drawable::parseSVGPath(
        "M0 0h9l6.5 13L22 0h9L20.500 20h-10zM32 0h9.500l6 7 6-7H63L51.700 12.600V20h-8.400v-7.400z"
        "M66 20V0h8.500l11 11.500V0H94v20h-8.500l-11-11.500V20zM98 0h8.400v13.500H118V20H98z");
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setSize(1280, 800);
    if (settings_.getBoolValue("gpu", true)) gpu_.attachTo(*this);

    vblank_ = juce::VBlankAttachment(this, [this] { refresh(); });
    if (!settings_.getBoolValue("openAudio", true)) return; // para las pruebas
    showDevice("Abriendo la salida de audio...", false);
    updateRouting();
    // Abrir la salida puede tardar segundos (JUCE sondea los formatos): primero se ve la ventana.
    juce::Timer::callAfterDelay(100, [safe = SafePointer(this)] {
        if (safe == nullptr) return;
        safe->openAudio();
        safe->hercules_.start();
    });
}

void MainComponent::chooseProfile(int index) {
    if (index < 0) return;
    settings_.setValue(kProfileKey, theme::apply(theme::profiles()[static_cast<size_t>(index)].id, look_));
    if (auto* window = getTopLevelComponent()) {
        window->sendLookAndFeelChange();
        window->repaint();
    }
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
    using Global = HerculesMp3e2::Global;
    using Pot = HerculesMp3e2::Pot;
    hercules_.onConnection = [this](bool connected, const juce::String& error) {
        shift_ = jogSearch_ = false;
        for (auto* deck : decks_) { // nada se queda pulsado si se tira del cable
            deck->bend(0);
            if (!connected) deck->cue(false);
        }
        notice(error.isNotEmpty() ? error : connected ? "Hercules MP3 e2 conectada" : "Hercules MP3 e2 desconectada", error.isNotEmpty());
    };
    hercules_.onButton = [this](int deck, HerculesMp3e2::Button button, bool down) { controllerButton(deck, button, down); };
    hercules_.onGlobal = [this](Global button, bool down) {
        if (button == Global::shift) shift_ = down;
        if (!down) return;
        if (button == Global::nextTrack) sources_.moveSelection(shift_ ? -1 : 1);
        if (button == Global::previousTrack) sources_.moveSelection(-1);
        if (button == Global::folder) sources_.moveFolder(1);
        if (button == Global::files) sources_.moveFolder(-1);
        if (button == Global::search) jogSearch_ = !jogSearch_;
    };
    hercules_.onPot = [this](int deck, Pot pot, float position) {
        if (pot == Pot::volume) return mixer_.setVolume(deck, position);
        mixer_.setEq(deck, pot == Pot::high ? vynl::EqBand::high : pot == Pot::mid ? vynl::EqBand::mid : vynl::EqBand::low, position);
    };
    hercules_.onCrossfader = [this](float position) { mixer_.setCrossfader(position); };
    hercules_.onPitch = [this](int deck, int steps) { decks_[deck]->nudgeTempo((shift_ ? 0.5 : 0.05) * steps); };
    // El jog envía hasta unos 380 pasos por segundo al girarlo rápido (medido).
    hercules_.onJog = [this](int deck, int steps) {
        if (shift_) { // recorre la lista
            jogRows_ += steps;
            if (const int rows = jogRows_ / 12; rows != 0) {
                sources_.moveSelection(rows);
                jogRows_ -= rows * 12;
            }
        } else if (jogSearch_) {
            decks_[deck]->skip(0.05 * steps);
        } else {
            decks_[deck]->jog((decks_[deck]->state().playing ? 0.001 : 0.005) * steps);
        }
    };
}

void MainComponent::controllerButton(int index, HerculesMp3e2::Button button, bool down) {
    using Button = HerculesMp3e2::Button;
    auto& deck = *decks_[index];
    // Los que también hacen algo al soltar.
    if (button == Button::cue) return deck.cue(down);
    if (button == Button::bendDown || button == Button::bendUp) return deck.bend(!down ? 0 : button == Button::bendUp ? 1 : -1);
    if (!down) return;
    if (button >= Button::pad1) {
        const auto pad = static_cast<size_t>(button) - static_cast<size_t>(Button::pad1);
        if (pad >= 4) return deck.hotCue(shift_ ? pad : pad - 4);
        if (shift_) return deck.toggleStem(pad);
        return deck.loop(1 << pad);
    }
    switch (button) {
        case Button::play: return deck.togglePlay();
        case Button::sync: return deck.sync();
        case Button::keyLock: return deck.toggleKeyLock();
        case Button::headphones: return mixer_.toggleHeadphones(index);
        case Button::load: return sources_.loadSelected(index);
        case Button::back: return deck.jumpBeats(-4);
        case Button::forward: return deck.jumpBeats(4);
        default: return;
    }
}

void MainComponent::updateLights() {
    using Button = HerculesMp3e2::Button;
    if (!hercules_.connected()) return;
    for (int i = 0; i < kDecks; ++i) {
        const auto& deck = *decks_[i];
        const auto& state = deck.state();
        hercules_.light(i, Button::play, state.playing);
        hercules_.light(i, Button::cue, deck.track() != nullptr && !state.playing);
        hercules_.light(i, Button::keyLock, deck.keyLocked());
        hercules_.light(i, Button::headphones, mixer_.headphones(i));
        for (int pad = 0; pad < 8; ++pad)
            hercules_.light(i, static_cast<Button>(static_cast<int>(Button::pad1) + pad),
                            pad < 4 ? deck.loopBeats() == 1 << pad : deck.hasHotCue(static_cast<size_t>(shift_ ? pad : pad - 4)));
    }
    hercules_.light(HerculesMp3e2::Global::search, jogSearch_);
    hercules_.light(HerculesMp3e2::Global::shift, shift_);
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
    updateLights();
}

MainComponent::~MainComponent() {
    gpu_.detach();
    audioDialog_.deleteAndZero(); // usa devices_: tiene que irse antes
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
    if (!audioRunning_) return notice("Sin salida de audio no hay nada que grabar", true);
    const auto chosen = settings_.getValue("recordings");
    const auto folder = juce::File::isAbsolutePath(chosen) ? juce::File(chosen)
        : juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("VYNL");
    if (const auto error = recorder_.start(folder, sampleRate_); error.isNotEmpty()) return notice(error, true);
    record_.setToggleState(true, juce::dontSendNotification);
    checkRecording();
}

void MainComponent::stopRecording(const juce::String& reason) {
    recorder_.stop();
    record_.setToggleState(false, juce::dontSendNotification);
    record_.setButtonText("REC");
    const bool lost = recorder_.lostAudio();
    notice((reason.isNotEmpty() ? reason + "\n" : lost ? utf8("Guardado, pero el disco iba lento y faltan trozos\n") : juce::String("Guardado en\n"))
               + recorder_.file().getFullPathName(), reason.isNotEmpty() || lost);
}

void MainComponent::checkRecording() {
    if (!recorder_.active()) return;
    if (audioRunning_ && recorder_.sampleRate() != sampleRate_) return stopRecording(utf8("La salida de audio ha cambiado: grabación terminada"));
    if (recorder_.file().getBytesFreeOnVolume() < kMinFreeSpace) return stopRecording(utf8("Queda poco disco: grabación terminada"));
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
        return showDevice(deviceError_.isNotEmpty() ? deviceError_ : "Sin salida de audio: elige una en Audio", true);
    const double ms = 1000.0 * device->getCurrentBufferSizeSamples() / device->getCurrentSampleRate();
    const int xruns = device->getXRunCount();
    showDevice(device->getName() + "\n" + juce::String(device->getActiveOutputChannels().countNumberOfSetBits()) + " canales, "
                   + juce::String(ms, 1) + " ms, CPU " + juce::String(juce::roundToInt(100.0 * devices_.getCpuUsage())) + " %"
                   + (xruns > 0 ? ", " + juce::String(xruns) + " cortes" : juce::String()),
               false);
}

void MainComponent::showAudioSettings() {
    if (audioDialog_ != nullptr) {
        audioDialog_->toFront(true);
        return;
    }
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
        devices_, 0, 0, 1, routing::kWantedOutputs, false, false, false, false);
    selector->setSize(520, 420);
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(selector.release());
    options.dialogTitle = "Salida de audio";
    options.dialogBackgroundColour = theme::background;
    options.componentToCentreAround = this;
    options.resizable = false;
    audioDialog_ = options.launchAsync();
}

bool MainComponent::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress('f', juce::ModifierKeys::ctrlModifier, 0)) {
        sources_.focusSearch();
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
    const juce::Rectangle<float> logo(16.0f, 0.5f * (kTopBar - 20.0f), 118.0f, 20.0f);
    g.setColour(theme::text);
    g.fillPath(logo_, juce::AffineTransform::translation(logo.getPosition()));
    g.setColour(theme::background);
    for (const float y : {5.7f, 9.5f, 13.3f}) g.fillRect(logo.getX(), logo.getY() + y, logo.getWidth(), 1.1f);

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
    cell(audio_, 72);
    cell(profile_, 140);
    cell(record_, 72);
    clockArea_ = top.removeFromRight(64);
    if (split_.isVisible()) cell(split_, 76);
    top.removeFromRight(6);
    for (auto* knob : {&cueMix_, &cueGain_, &master_}) knob->setBounds(top.removeFromRight(62).reduced(0, 3));
    top.removeFromLeft(152);
    deviceArea_ = top.reduced(4, 6);
    area.removeFromTop(1);

    fx_.setBounds(area.removeFromTop(kFxBar));
    area.removeFromTop(1);
    auto decks = area.removeFromTop(juce::jlimit(367, 507, area.getHeight() * 58 / 100));
    area.removeFromTop(1);
    sources_.setBounds(area);
    constexpr int mixer = 238;
    const int width = (decks.getWidth() - mixer) / 2;
    decks_[0]->setBounds(decks.removeFromLeft(width - 1));
    decks_[1]->setBounds(decks.removeFromRight(width - 1));
    mixer_.setBounds(decks.reduced(1, 0));
}
