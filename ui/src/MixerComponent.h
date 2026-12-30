#pragma once
#include "Controls.h"
#include "vynl/Engine.h"

// Mezclador de dos canales.
class MixerComponent : public juce::Component {
public:
    explicit MixerComponent(vynl::Engine& engine);
    void refresh(int deck, const vynl::DeckState& state) { channels_[static_cast<size_t>(deck)]->meter.push(state.peak); }
    // Para las controladoras; posiciones de 0 a 1.
    void setVolume(int deck, float position) { channels_[static_cast<size_t>(deck)]->volume.setValue(position, juce::sendNotificationSync); }
    void setEq(int deck, vynl::EqBand band, float position);
    void setGain(int deck, float position) { channels_[static_cast<size_t>(deck)]->trim.setValue(2.0 * position - 1.0, juce::sendNotificationSync); }
    void setFilter(int deck, float position) { channels_[static_cast<size_t>(deck)]->filter.setValue(2.0 * position - 1.0, juce::sendNotificationSync); }
    void setCrossfader(float position) { crossfader_.setValue(position, juce::sendNotificationSync); }
    // Si a este lado del crossfader se le oye.
    bool audible(int deck) const { return deck == 0 ? crossfader_.getValue() < 0.99 : crossfader_.getValue() > 0.01; }
    void toggleHeadphones(int deck);
    bool headphones(int deck) const { return channels_[static_cast<size_t>(deck)]->headphones.getToggleState(); }
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct Channel {
        Channel(vynl::Engine& engine, int deck);
        Knob trim, high, mid, low, filter;
        Fader volume;
        Meter meter;
        Cell headphones;
    };
    std::array<std::unique_ptr<Channel>, 2> channels_;
    Fader crossfader_;
};
