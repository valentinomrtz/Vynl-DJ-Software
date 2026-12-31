#pragma once
#include "Controls.h"
#include "vynl/Engine.h"

// Mezclador de dos canales.
class MixerComponent : public juce::Component {
public:
    explicit MixerComponent(vynl::Engine& engine);
    void refresh(int deck, const vynl::DeckState& state) { channels_[static_cast<size_t>(deck)]->meter.push(state.peak); }
    // Para las controladoras.
    enum class Control { volume, high, mid, low, gain, filter };
    juce::Slider& control(int deck, Control which);
    juce::Slider& crossfader() { return crossfader_; }
    void setFastCrossfader(bool on); // corta en los extremos, para scratch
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
    bool fast_ = false, wide_ = false;
};
