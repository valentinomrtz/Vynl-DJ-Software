#include "HerculesMp3e2.h"

namespace {
constexpr int kDeckB = 20; // las notas del deck B son las del A más 20
struct ButtonNote { HerculesMp3e2::Button button; int note; };
using B = HerculesMp3e2::Button;
constexpr std::array<ButtonNote, 18> kButtons{{
    {B::pad1, 0x01}, {B::pad2, 0x02}, {B::pad3, 0x03}, {B::pad4, 0x04}, {B::pad5, 0x05}, {B::pad6, 0x06},
    {B::pad7, 0x07}, {B::pad8, 0x08}, {B::bendDown, 0x0A}, {B::bendUp, 0x0B}, {B::back, 0x0C}, {B::forward, 0x0D},
    {B::cue, 0x0E}, {B::play, 0x0F}, {B::headphones, 0x10}, {B::load, 0x11}, {B::sync, 0x12}, {B::keyLock, 0x13}}};
struct GlobalNote { HerculesMp3e2::Global button; int note; };
using G = HerculesMp3e2::Global;
constexpr std::array<GlobalNote, 6> kGlobals{{{G::nextTrack, 0x29}, {G::previousTrack, 0x2A}, {G::files, 0x2B},
                                              {G::folder, 0x2C}, {G::search, 0x2D}, {G::shift, 0x2E}}};
int steps(int value) { return value < 64 ? value : value - 128; } // giros: 1 adelante, 127 atrás
float position(int value) { return value <= 64 ? static_cast<float>(value) / 128.0f : 0.5f + static_cast<float>(value - 64) / 126.0f; }
}

HerculesMp3e2::~HerculesMp3e2() {
    if (output_ != nullptr)
        for (int note = 1; note < 0x30; ++note) light(note, false);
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
        if (onConnection) onConnection(false, juce::String::fromUTF8("La Hercules está ocupada por otro programa. Ciérralo y vuelve a conectarla"));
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
        const bool down = type == 0x90 && value > 0;
        for (const auto& g : kGlobals)
            if (g.note == number) return onGlobal(g.button, down);
        for (const auto& b : kButtons)
            for (int deck = 0; deck < 2; ++deck)
                if (b.note + deck * kDeckB == number) return onButton(deck, b.button, down);
        return;
    }
    if (type != 0xB0) return;
    if (number == 0x30 || number == 0x31) return onJog(number - 0x30, steps(value));
    if (number == 0x32 || number == 0x33) return onPitch(number - 0x32, steps(value));
    if (number == 0x38) return onCrossfader(position(value));
    if (number >= 0x34 && number <= 0x37) return onPot(0, static_cast<Pot>(number - 0x34), position(value));
    if (number >= 0x39 && number <= 0x3C) return onPot(1, static_cast<Pot>(number - 0x39), position(value));
}

int HerculesMp3e2::noteFor(int deck, Button button) {
    for (const auto& b : kButtons)
        if (b.button == button) return b.note + deck * kDeckB;
    return 0;
}

void HerculesMp3e2::light(Global button, bool on) {
    for (const auto& g : kGlobals)
        if (g.button == button) light(g.note, on);
}

void HerculesMp3e2::light(int note, bool on) {
    auto& last = lights_[static_cast<size_t>(note)];
    if (output_ == nullptr || last == (on ? 2 : 1)) return;
    last = on ? 2 : 1;
    output_->sendMessageNow(juce::MidiMessage(0x90, note, on ? 0x7F : 0));
}
