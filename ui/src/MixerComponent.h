#pragma once
#include "Controls.h"
#include "vynl/Engine.h"

// Mezclador de dos canales.
class MixerComponent : public juce::Component {
public:
    explicit MixerComponent(vynl::Engine& engine);
    void refresh(int deck, const vynl::DeckState& state) { channels_[static_cast<size_t>(deck)]->meter.push(state.peak); }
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
