#include "MainComponent.h"
#include "Theme.h"

namespace {
constexpr int kDecks = 1; // fase 1; el motor admite más
constexpr int kOutputs = 4; // máster 1-2 y auriculares 3-4
constexpr auto kDeviceKey = "audioDevice";

// Canales que la salida tiene de verdad. En modo compartido, Windows acepta cualquier
// número y lo mezcla: pedir 4 en una tarjeta estéreo colaría la preescucha en el máster.
int physicalOutputs(juce::AudioIODevice& device) {
    const int offered = device.getOutputChannelNames().size();
    if (device.getTypeName().containsIgnoreCase("Exclusive")) return offered;
    if (const auto channels = device.getDefaultOutputChannels())
        return std::min(offered, channels->countNumberOfSetBits());
    return offered;
}
}

MainComponent::MainComponent(juce::PropertiesFile& settings) : settings_(settings), engine_(kDecks) {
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
    for (auto* c : std::initializer_list<juce::Component*>{&deviceText_, &split_, &audio_})
        addAndMakeVisible(c);

    setWantsKeyboardFocus(true);
    setSize(1100, 640);

    deviceText_.setText("Abriendo la salida de audio...", juce::dontSendNotification);
    updateRouting();
    // Abrir la salida puede tardar segundos (JUCE sondea los formatos): primero se ve la ventana.
    juce::Timer::callAfterDelay(100, [safe = SafePointer(this)] {
        if (safe != nullptr) safe->openAudio();
    });
    vblank_ = juce::VBlankAttachment(this, [this] { for (auto* deck : decks_) deck->refresh(); });
}

void MainComponent::openAudio() {
    const auto saved = settings_.getXmlValue(kDeviceKey);
    deviceError_ = devices_.initialise(0, kOutputs, saved.get(), true);
    updateRouting(); // antes de que empiece a sonar
    devices_.addChangeListener(this);
    devices_.addAudioCallback(this);
    startTimer(500);
    timerCallback();
}

MainComponent::~MainComponent() {
    devices_.removeAudioCallback(this);
    devices_.removeChangeListener(this);
    devices_.closeAudioDevice();
}

void MainComponent::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs,
                                                     int outputCount, int frames,
                                                     const juce::AudioIODeviceCallbackContext&) {
    const juce::ScopedNoDenormals noDenormals;
    engine_.process(outputs, outputCount, frames);
}

void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    engine_.prepare(device->getCurrentSampleRate());
}

void MainComponent::changeListenerCallback(juce::ChangeBroadcaster*) {
    deviceError_.clear();
    if (const auto xml = devices_.createStateXml()) settings_.setValue(kDeviceKey, xml.get());
    updateRouting();
    timerCallback();
}

void MainComponent::limitToPhysicalOutputs() {
    auto* device = devices_.getCurrentAudioDevice();
    if (device == nullptr) return;
    const int physical = std::max(1, physicalOutputs(*device));
    if (device->getActiveOutputChannels().getHighestBit() < physical) return;

    auto setup = devices_.getAudioDeviceSetup();
    setup.useDefaultOutputChannels = false;
    setup.outputChannels.clear();
    setup.outputChannels.setRange(0, std::min(physical, kOutputs), true);
    deviceError_ = devices_.setAudioDeviceSetup(setup, false);
}

void MainComponent::updateRouting() {
    limitToPhysicalOutputs();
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
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
        devices_, 0, 0, 1, kOutputs, false, false, false, false);
    selector->setSize(520, 420);
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(selector.release());
    options.dialogTitle = "Salida de audio";
    options.dialogBackgroundColour = theme::background;
    options.componentToCentreAround = this;
    options.resizable = false;
    options.launchAsync();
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
    split_.setBounds(mixer.removeFromRight(230));
    const int width = mixer.getWidth() / 3;
    for (auto [slider, label] : {std::pair{&master_, &masterText_}, std::pair{&cueGain_, &cueGainText_},
                                 std::pair{&cueMix_, &cueMixText_}}) {
        auto column = mixer.removeFromLeft(width);
        label->setBounds(column.removeFromTop(22));
        slider->setBounds(column);
    }

    const int height = area.getHeight() / decks_.size();
    for (auto* deck : decks_) deck->setBounds(area.removeFromTop(height));
}
