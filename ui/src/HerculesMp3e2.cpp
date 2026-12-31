#include "HerculesMp3e2.h"
#include "Language.h"

namespace {
constexpr int kNotes = 0x30;
int steps(int value) { return value < 64 ? value : value - 128; } // giros: 1 adelante, 127 atrás
float position(int value) { return value <= 64 ? static_cast<float>(value) / 128.0f : 0.5f + static_cast<float>(value - 64) / 126.0f; }
}

HerculesMp3e2::~HerculesMp3e2() {
    if (output_ != nullptr)
        for (int note = 1; note < kNotes; ++note) light(note, false);
    close();
    cancelPendingUpdate();
}

void HerculesMp3e2::start() {
    if (const auto path = juce::SystemStats::getEnvironmentVariable("VYNL_MIDI_LOG", {}); juce::File::isAbsolutePath(path))
        log_ = juce::File(path).createOutputStream();
    list_ = juce::MidiDeviceListConnection::make([this] { look(); });
    look();
}

void HerculesMp3e2::look() {
    const auto ours = [](const juce::MidiDeviceInfo& d) { return d.name.containsIgnoreCase("MP3 e2"); };
    const auto inputs = juce::MidiInput::getAvailableDevices();
    const auto found = std::find_if(inputs.begin(), inputs.end(), ours);
    if (found == inputs.end()) {
        failedId_.clear();
        if (input_ == nullptr) return;
        close();
        if (onConnection) onConnection(false, {});
        return;
    }
    if ((input_ != nullptr && id_ == found->identifier) || failedId_ == found->identifier) return;
    close();
    input_ = juce::MidiInput::openDevice(found->identifier, this);
    if (input_ == nullptr) {
        failedId_ = found->identifier; // no insistir ni repetir el aviso hasta que se reconecte
        if (onConnection) onConnection(false, tr("La Hercules está ocupada por otro programa. Ciérralo y vuelve a conectarla"));
        return;
    }
    id_ = found->identifier;
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
        if (ours(d)) {
            output_ = juce::MidiOutput::openDevice(d.identifier);
            break;
        }
    lights_.fill(0);
    connectedAt_ = juce::Time::getMillisecondCounter();
    input_->start();
    if (output_ != nullptr) output_->sendMessageNow(juce::MidiMessage(0xB0, 0x7F, 0x7F)); // pide la posición de los mandos
    if (onConnection) onConnection(true, {});
}

void HerculesMp3e2::close() {
    if (input_ != nullptr) input_->stop();
    input_.reset();
    output_.reset();
    id_.clear();
    const juce::ScopedLock lock(lock_);
    pending_.clear();
}

void HerculesMp3e2::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) {
    {
        const juce::ScopedLock lock(lock_);
        pending_.push_back(message);
    }
    triggerAsyncUpdate();
}

void HerculesMp3e2::handleAsyncUpdate() {
    std::vector<juce::MidiMessage> messages;
    {
        const juce::ScopedLock lock(lock_);
        messages.swap(pending_);
    }
    for (const auto& m : messages) {
        if (log_ != nullptr) {
            log_->writeText(juce::String(m.getTimeStamp(), 3) + " " + juce::String::toHexString(m.getRawData(), m.getRawDataSize()) + "\n", false, false, nullptr);
            log_->flush();
        }
        // Al conectar manda la posición de todo, también la de los jogs y el pitch: esas no son giros.
        const auto number = m.getRawDataSize() == 3 ? m.getRawData()[1] : 0;
        const bool turn = (m.getRawData()[0] & 0xF0) == 0xB0 && number >= 0x30 && number <= 0x33;
        if (turn && juce::Time::getMillisecondCounter() - connectedAt_ < 500) continue;
        handle(m);
    }
}

void HerculesMp3e2::handle(const juce::MidiMessage& message) {
    if (message.getRawDataSize() != 3) return;
    const auto* raw = message.getRawData();
    const int type = raw[0] & 0xF0, number = raw[1], value = raw[2]; // el canal se puede cambiar en su panel: no importa
    if (type == 0x90 || type == 0x80) {
        if (number < kNotes) onButton(number, type == 0x90 && value > 0);
        return;
    }
    if (type != 0xB0) return;
    if (number == 0x30 || number == 0x31) return onJog(number - 0x30, steps(value));
    if (number == 0x32 || number == 0x33) return onPitch(number - 0x32, steps(value));
    if (number >= 0x34 && number <= 0x3C) onKnob(number, position(value));
}

void HerculesMp3e2::light(int note, bool on) {
    auto& last = lights_[static_cast<size_t>(note)];
    if (output_ == nullptr || last == (on ? 2 : 1)) return;
    last = on ? 2 : 1;
    output_->sendMessageNow(juce::MidiMessage(0x90, note, on ? 0x7F : 0));
}
