#include "MainComponent.h"
#include "OutputRouting.h"
#include "Theme.h"

namespace {
constexpr int kDecks = 1; // fase 1; el motor admite más
constexpr auto kDeviceKey = "audioDevice";
constexpr auto kProfileKey = "colourProfile";
}

MainComponent::MainComponent(juce::PropertiesFile& settings, theme::Look& look)
    : settings_(settings), look_(look), engine_(kDecks), sources_({makeSpotify(settings.getFile().getParentDirectory()), makeSoundCloud(settings.getFile().getParentDirectory())},
               traktor::findCollection()) {
    for (int i = 0; i < kDecks; ++i)
        addAndMakeVisible(decks_.add(new DeckComponent(engine_, loader_, i)));

    const auto setUp = [this](juce::Slider& slider, juce::Label& label, const char* text, double value) {
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        slider.setRange(0.0, 1.0);
        slider.setValue(value, juce::dontSendNotification);
        label.setText(juce::String::fromUTF8(text), juce::dontSendNotification);
        addAndMakeVisible(slider);
        addAndMakeVisible(label);
    };
    setUp(master_, masterText_, "Máster", 0.8);
    setUp(cueGain_, cueGainText_, "Auriculares", 0.5);
    setUp(cueMix_, cueMixText_, "Mezcla cue / máster", 0.0);
    master_.onValueChange = [this] { engine_.setMasterGain(static_cast<float>(master_.getValue())); };
    cueGain_.onValueChange = [this] { engine_.setCueGain(static_cast<float>(cueGain_.getValue())); };
    cueMix_.onValueChange = [this] { engine_.setCueMix(static_cast<float>(cueMix_.getValue())); };
    master_.onValueChange();
    cueGain_.onValueChange();
    cueMix_.onValueChange();

    split_.setButtonText(juce::String::fromUTF8("Dividir: máster izq. / cue der."));
    split_.onClick = [this] { updateRouting(); };
    audio_.setButtonText("Audio...");
    audio_.onClick = [this] { showAudioSettings(); };
    split_.setWantsKeyboardFocus(false);
    audio_.setWantsKeyboardFocus(false);
    for (auto* c : std::initializer_list<juce::Component*>{&deviceText_, &split_, &audio_, &profile_, &sources_})
        addAndMakeVisible(c);

    sources_.onLoad = [this](const juce::File& file) { loadFile(file); };
    const auto active = theme::apply(settings_.getValue(kProfileKey), look_);
    for (int i = 0; i < static_cast<int>(theme::profiles().size()); ++i) {
        const auto& profile = theme::profiles()[static_cast<size_t>(i)];
        profile_.addItem(profile.name, i + 1);
        if (profile.id == active) profile_.setSelectedId(i + 1, juce::dontSendNotification);
    }
    profile_.setTitle("Perfil de color");
    profile_.setWantsKeyboardFocus(false);
    profile_.onChange = [this] { chooseProfile(profile_.getSelectedItemIndex()); };

    setWantsKeyboardFocus(true);
    setSize(1280, 800);

    deviceText_.setText("Abriendo la salida de audio...", juce::dontSendNotification);
    updateRouting();
    // Abrir la salida puede tardar segundos (JUCE sondea los formatos): primero se ve la ventana.
    juce::Timer::callAfterDelay(100, [safe = SafePointer(this)] {
        if (safe != nullptr) safe->openAudio();
    });
    vblank_ = juce::VBlankAttachment(this, [this] { refresh(); });
}

void MainComponent::chooseProfile(int index) {
    if (index < 0) return;
    settings_.setValue(kProfileKey, theme::apply(theme::profiles()[static_cast<size_t>(index)].id, look_));
    if (auto* window = getTopLevelComponent()) {
        window->sendLookAndFeelChange();
        window->repaint();
    }
    timerCallback(); // color del texto de la tarjeta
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

void MainComponent::refresh() {
    if (!audioRunning_) {
        // Sin callback nadie atiende las órdenes: se aplican aquí, sin avanzar el audio.
        const juce::SpinLock::ScopedTryLockType lock(engineLock_);
        if (lock.isLocked()) engine_.process(nullptr, 0, 0);
    }
    for (auto* deck : decks_) deck->refresh(audioRunning_);
}

MainComponent::~MainComponent() {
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
        engine_.process(outputs, outputCount, frames);
        return;
    }
    for (int c = 0; c < outputCount; ++c)
        if (outputs[c] != nullptr) juce::FloatVectorOperations::clear(outputs[c], frames);
}

void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    const juce::SpinLock::ScopedLockType lock(engineLock_); // el audio aún no ha empezado
    engine_.prepare(device->getCurrentSampleRate());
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
    split_.setVisible(outputs == 2);
    engine_.setTwoChannelMode(split_.getToggleState() ? vynl::TwoChannelMode::splitCue
                                                      : vynl::TwoChannelMode::masterStereo);
}

void MainComponent::timerCallback() {
    engine_.collect();
    auto* device = devices_.getCurrentAudioDevice();
    if (device == nullptr) {
        deviceText_.setText(deviceError_.isNotEmpty() ? deviceError_ : "Sin salida de audio: elige una en Audio",
                            juce::dontSendNotification);
        deviceText_.setColour(juce::Label::textColourId, theme::error);
        return;
    }
    const double ms = 1000.0 * device->getCurrentBufferSizeSamples() / device->getCurrentSampleRate();
    const int xruns = device->getXRunCount();
    deviceText_.setText(
        device->getName() + " (" + device->getTypeName() + ")  |  "
            + juce::String(device->getActiveOutputChannels().countNumberOfSetBits()) + " canales  |  "
            + juce::String(device->getCurrentBufferSizeSamples()) + " muestras, " + juce::String(ms, 1)
            + " ms  |  CPU audio " + juce::String(100.0 * devices_.getCpuUsage(), 1) + " %"
            + (xruns >= 0 ? "  |  Cortes " + juce::String(xruns) : juce::String()),
        juce::dontSendNotification);
    deviceText_.setColour(juce::Label::textColourId, theme::dimText);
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
    if (key != juce::KeyPress::spaceKey) return false;
    decks_.getFirst()->togglePlay();
    return true;
}

void MainComponent::paint(juce::Graphics& g) { g.fillAll(theme::background); }

void MainComponent::resized() {
    auto area = getLocalBounds();
    auto footer = area.removeFromBottom(36).reduced(12, 4);
    deviceText_.setBounds(footer);

    auto mixer = area.removeFromBottom(76).reduced(12, 8);
    audio_.setBounds(mixer.removeFromRight(110));
    mixer.removeFromRight(10);
    profile_.setBounds(mixer.removeFromRight(150));
    mixer.removeFromRight(10);
    split_.setBounds(mixer.removeFromRight(230));
    const int width = mixer.getWidth() / 3;
    for (auto [slider, label] : {std::pair{&master_, &masterText_}, std::pair{&cueGain_, &cueGainText_},
                                 std::pair{&cueMix_, &cueMixText_}}) {
        auto column = mixer.removeFromLeft(width);
        label->setBounds(column.removeFromTop(22));
        slider->setBounds(column);
    }

    sources_.setBounds(area.removeFromBottom(area.getHeight() * 52 / 100));
    const int height = area.getHeight() / decks_.size();
    for (auto* deck : decks_) deck->setBounds(area.removeFromTop(height));
}
