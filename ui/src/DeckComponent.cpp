#include "DeckComponent.h"
#include "Theme.h"

namespace {
juce::String formatTime(double seconds) {
    const int tenths = static_cast<int>(std::max(0.0, seconds) * 10.0);
    return juce::String::formatted("%02d:%02d.%d", tenths / 600, tenths / 10 % 60, tenths % 10);
}
}

void HoldButton::buttonStateChanged() {
    juce::TextButton::buttonStateChanged();
    if (isDown() == held_) return;
    held_ = isDown();
    if (onHold) onHold(held_);
}

DeckComponent::DeckComponent(vynl::Engine& engine, TrackLoader& loader, int deck)
    : engine_(engine), loader_(loader), deck_(deck) {
    title_.setText("Deck " + juce::String(deck + 1), juce::dontSendNotification);
    title_.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    title_.setMinimumHorizontalScale(0.7f);
    time_.setFont(juce::FontOptions(22.0f));
    time_.setJustificationType(juce::Justification::centredRight);
    tempoText_.setText("Tempo 0.0 %", juce::dontSendNotification);
    volumeText_.setText("Volumen", juce::dontSendNotification);
    tempoText_.setJustificationType(juce::Justification::centred);
    volumeText_.setJustificationType(juce::Justification::centred);
    showStatus("Arrastra un archivo o pulsa Cargar", false);

    load_.setButtonText("Cargar");
    play_.setButtonText("Play");
    cue_.setButtonText("Cue");
    pfl_.setButtonText("Auriculares");
    pfl_.setClickingTogglesState(true);

    tempo_.setSliderStyle(juce::Slider::LinearVertical);
    tempo_.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    tempo_.setRange(-8.0, 8.0, 0.01);
    tempo_.setDoubleClickReturnValue(true, 0.0);
    volume_.setSliderStyle(juce::Slider::LinearVertical);
    volume_.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    volume_.setRange(0.0, 1.0);
    volume_.setValue(1.0, juce::dontSendNotification);

    for (auto* button : {static_cast<juce::Button*>(&load_), static_cast<juce::Button*>(&play_),
                         static_cast<juce::Button*>(&cue_), static_cast<juce::Button*>(&pfl_)})
        button->setWantsKeyboardFocus(false);

    load_.onClick = [this] { chooseFile(); };
    play_.onClick = [this] { togglePlay(); };
    cue_.onHold = [this](bool down) { cue(down); };
    pfl_.onClick = [this] { engine_.setPfl(deck_, pfl_.getToggleState()); };
    tempo_.onValueChange = [this] {
        engine_.setTempo(deck_, 1.0 + tempo_.getValue() / 100.0);
        tempoText_.setText(juce::String::formatted("Tempo %+.1f %%", tempo_.getValue()),
                           juce::dontSendNotification);
    };
    volume_.onValueChange = [this] { engine_.setVolume(deck_, static_cast<float>(volume_.getValue())); };
    detail_.onSeek = overview_.onSeek = [this](double frame) { engine_.seek(deck_, frame); };

    for (auto* c : std::initializer_list<juce::Component*>{&title_, &time_, &status_, &tempoText_,
             &volumeText_, &detail_, &overview_, &load_, &play_, &pfl_, &cue_, &tempo_, &volume_})
        addAndMakeVisible(c);
    lookAndFeelChanged();
}

void DeckComponent::lookAndFeelChanged() {
    play_.setColour(juce::TextButton::buttonOnColourId, theme::play);
    pfl_.setColour(juce::TextButton::buttonOnColourId, theme::wave);
    cue_.setColour(juce::TextButton::textColourOffId, theme::cue);
    showStatus(status_.getText(), statusIsError_);
}

void DeckComponent::showStatus(const juce::String& text, bool isError) {
    statusIsError_ = isError;
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, isError ? theme::error : theme::dimText);
}

void DeckComponent::chooseFile() {
    chooser_ = std::make_unique<juce::FileChooser>("Cargar un track", juce::File{}, loader_.wildcard());
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = SafePointer(this)](const juce::FileChooser& chooser) {
            const auto file = chooser.getResult();
            if (safe != nullptr && file != juce::File{}) safe->loadFile(file);
        });
}

void DeckComponent::loadFile(const juce::File& file) {
    if (loading_ || pendingTrack_ != nullptr) return;
    if (state_.playing) {
        showStatus(juce::String::fromUTF8("El deck está sonando: páralo antes de cargar otro track"), true);
        return;
    }
    loading_ = true;
    load_.setEnabled(false);
    showStatus("Cargando " + file.getFileName() + "...", false);
    loader_.load(file, [safe = SafePointer(this)](LoadResult result) {
        if (safe != nullptr) safe->finishLoad(std::move(result));
    });
}

void DeckComponent::finishLoad(LoadResult result) {
    loading_ = false;
    load_.setEnabled(true);
    if (result.error.isNotEmpty()) {
        showStatus(result.error, true);
        return;
    }
    pendingId_ = result.audio.get();
    rejectedSeen_ = state_.rejectedLoads;
    if (!engine_.load(deck_, std::move(result.audio))) {
        showStatus("El motor de audio no responde. Revisa la salida en Audio", true);
        return;
    }
    pendingTrack_ = std::move(result.info);
}

void DeckComponent::confirmLoad() {
    if (pendingTrack_ == nullptr) return;
    if (state_.rejectedLoads != rejectedSeen_) {
        // El track anterior arrancó durante la carga.
        pendingTrack_.reset();
        showStatus(juce::String::fromUTF8("El deck está sonando: páralo antes de cargar otro track"), true);
        return;
    }
    if (state_.track != pendingId_) return;
    track_ = std::move(pendingTrack_);
    detail_.setTrack(track_);
    overview_.setTrack(track_);
    title_.setText(track_->title, juce::dontSendNotification);
    showStatus(juce::String(track_->sampleRate / 1000.0, 1) + " kHz", false);
}

bool DeckComponent::requireAudio() {
    if (!audioRunning_) showStatus("Sin salida de audio: elige una en Audio", true);
    return audioRunning_;
}

void DeckComponent::togglePlay() {
    if (requireAudio()) engine_.togglePlay(deck_);
}

void DeckComponent::cue(bool down) {
    if (!down) releasePending_ = !engine_.cueRelease(deck_);
    else if (requireAudio()) engine_.cuePress(deck_);
}

void DeckComponent::refresh(bool audioRunning) {
    audioRunning_ = audioRunning;
    // Una orden de soltar perdida dejaría el cue enganchado.
    if (releasePending_) releasePending_ = !engine_.cueRelease(deck_);
    state_ = engine_.readDeck(deck_);
    confirmLoad();
    // Si se pierde la salida, el track no debe arrancar solo cuando vuelva.
    if (!audioRunning_ && state_.playing) engine_.pause(deck_);

    play_.setToggleState(state_.playing, juce::dontSendNotification);
    play_.setButtonText(state_.playing ? "Pausa" : "Play");

    const float meter = std::max(state_.peak, meter_ * 0.9f);
    if (std::abs(meter - meter_) > 0.001f) repaint(meterArea_);
    meter_ = meter;

    if (track_ == nullptr) return;
    detail_.setPosition(state_.position, state_.cuePoint);
    overview_.setPosition(state_.position, state_.cuePoint);
    const double remaining = static_cast<double>(track_->frames) - state_.position;
    time_.setText(formatTime(state_.position / track_->sampleRate) + "  -"
                      + formatTime(remaining / track_->sampleRate),
                  juce::dontSendNotification);
}

void DeckComponent::paint(juce::Graphics& g) {
    g.setColour(theme::panel);
    g.fillRect(meterArea_);
    const auto level = juce::jlimit(0.0f, 1.0f, meter_);
    g.setColour(level >= 0.99f ? theme::error : theme::play);
    g.fillRect(meterArea_.toFloat().removeFromBottom(level * static_cast<float>(meterArea_.getHeight())));
}

void DeckComponent::resized() {
    auto area = getLocalBounds().reduced(12);

    auto sliders = area.removeFromRight(210);
    meterArea_ = sliders.removeFromRight(14);
    sliders.removeFromRight(8);
    auto volume = sliders.removeFromRight(88);
    volumeText_.setBounds(volume.removeFromBottom(28));
    volume_.setBounds(volume);
    tempoText_.setBounds(sliders.removeFromBottom(28));
    tempo_.setBounds(sliders);
    area.removeFromRight(12);

    auto header = area.removeFromTop(36);
    time_.setBounds(header.removeFromRight(210));
    title_.setBounds(header);
    status_.setBounds(area.removeFromTop(26));
    area.removeFromTop(6);

    auto buttons = area.removeFromBottom(84);
    const int width = (buttons.getWidth() - 30) / 4;
    for (auto* b : {static_cast<juce::Component*>(&cue_), static_cast<juce::Component*>(&play_),
                    static_cast<juce::Component*>(&pfl_), static_cast<juce::Component*>(&load_)}) {
        b->setBounds(buttons.removeFromLeft(width));
        buttons.removeFromLeft(10);
    }
    area.removeFromBottom(12);
    overview_.setBounds(area.removeFromBottom(56));
    area.removeFromBottom(8);
    detail_.setBounds(area);
}
