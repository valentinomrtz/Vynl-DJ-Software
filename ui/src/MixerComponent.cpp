#include "MixerComponent.h"

namespace {
ColourSource deckColour(int deck) { return [deck] { return theme::decks[static_cast<size_t>(deck)].main; }; }
juce::String named(const char* what, int deck) { return tr(what) + (deck == 0 ? " A" : " B"); }
}

MixerComponent::Channel::Channel(vynl::Engine& engine, int deck)
    : trim("GAIN", named("Ganancia", deck), deckColour(deck), -1.0, 0.0, 1.0),
      high("HI", named("Agudos", deck), deckColour(deck), -1.0, 0.0, 1.0),
      mid("MID", named("Medios", deck), deckColour(deck), -1.0, 0.0, 1.0),
      low("LOW", named("Graves", deck), deckColour(deck), -1.0, 0.0, 1.0),
      filter("FILTER", named("Filtro", deck), [] { return theme::cue; }, -1.0, 0.0, 1.0),
      volume(named("Volumen", deck), true, [] { return theme::text; }, 0.0, 1.0, 1.0),
      headphones(deck == 0 ? "A" : "B") {
    trim.onValueChange = [this, &engine, deck] {
        const auto x = static_cast<float>(trim.getValue());
        engine.setTrim(deck, x * (x < 0.0f ? 24.0f : 12.0f));
    };
    const auto connect = [&engine, deck](Knob& knob, vynl::EqBand band) {
        knob.onValueChange = [&engine, &knob, deck, band] {
            const auto x = static_cast<float>(knob.getValue());
            engine.setEq(deck, band, x * (x < 0.0f ? 40.0f : 6.0f));
        };
    };
    connect(high, vynl::EqBand::high);
    connect(mid, vynl::EqBand::mid);
    connect(low, vynl::EqBand::low);
    filter.onValueChange = [this, &engine, deck] { engine.setFilter(deck, static_cast<float>(filter.getValue())); };
    // Curva cuadrática: el recorrido útil del fader queda repartido.
    volume.onValueChange = [this, &engine, deck] {
        const auto x = static_cast<float>(volume.getValue());
        engine.setVolume(deck, x * x);
    };
    headphones.setIcon(Cell::Icon::headphones);
    headphones.setTitle(named("Auriculares", deck));
    headphones.setFillWhenOn(deckColour(deck));
    headphones.setClickingTogglesState(true);
    headphones.onClick = [this, &engine, deck] { engine.setPfl(deck, headphones.getToggleState()); };
}

MixerComponent::MixerComponent(vynl::Engine& engine)
    : crossfader_("Crossfader", false, [] { return theme::text; }, 0.0, 0.5, 1.0) {
    setOpaque(true);
    for (int i = 0; i < 2; ++i) {
        channels_[static_cast<size_t>(i)] = std::make_unique<Channel>(engine, i);
        auto& c = *channels_[static_cast<size_t>(i)];
        for (auto* child : std::initializer_list<juce::Component*>{&c.trim, &c.high, &c.mid, &c.low, &c.filter, &c.volume, &c.meter, &c.headphones})
            addAndMakeVisible(child);
    }
    crossfader_.onValueChange = [this, &engine] { 
        const auto x = static_cast<float>(crossfader_.getValue());
        constexpr float edge = 0.06f; // en lo que tarda en abrirse del todo
        engine.setCrossfader(!fast_ ? x : x < edge ? 0.5f * x / edge : x > 1.0f - edge ? 1.0f - 0.5f * (1.0f - x) / edge : 0.5f);
    };
    addAndMakeVisible(crossfader_);
}

juce::Slider& MixerComponent::control(int deck, Control which) {
    auto& c = *channels_[static_cast<size_t>(deck)];
    switch (which) {
        case Control::high: return c.high;
        case Control::mid: return c.mid;
        case Control::low: return c.low;
        case Control::gain: return c.trim;
        case Control::filter: return c.filter;
        case Control::volume: break;
    }
    return c.volume;
}

void MixerComponent::setFastCrossfader(bool on) {
    fast_ = on;
    crossfader_.onValueChange();
}

void MixerComponent::toggleHeadphones(int deck) {
    auto& cell = channels_[static_cast<size_t>(deck)]->headphones;
    cell.setToggleState(!cell.getToggleState(), juce::dontSendNotification);
    cell.onClick();
}

void MixerComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::background);
    g.setColour(theme::gap);
    g.fillRect(0, crossfader_.getY() - 5, getWidth(), 1);
    if (!wide_) g.fillRect(0, channels_[0]->headphones.getY() - 1, getWidth(), channels_[0]->headphones.getHeight() + 1);
    else g.fillRect(getWidth() / 2, 0, 1, crossfader_.getY() - 5);
}

void MixerComponent::resized() {
    auto area = getLocalBounds();
    crossfader_.setBounds(area.removeFromBottom(theme::size(42, 46, 52)).reduced(8, 4));
    area.removeFromBottom(1);
    wide_ = area.getHeight() < 230;
    if (wide_) { // bajo y ancho: los mandos, en dos columnas con los auriculares
        for (size_t i = 0; i < 2; ++i) {
            auto& c = *channels_[i];
            auto column = (i == 0 ? area.removeFromLeft(area.getWidth() / 2) : area).reduced(5, 3);
            const auto take = [&](int width) { return i == 0 ? column.removeFromLeft(width) : column.removeFromRight(width); };
            auto first = take(46), second = take(46);
            const int height = first.getHeight() / 3;
            for (auto* knob : {&c.high, &c.mid, &c.low}) knob->setBounds(first.removeFromTop(height).reduced(0, 1));
            for (auto* knob : {&c.trim, &c.filter}) knob->setBounds(second.removeFromTop(height).reduced(0, 1));
            c.headphones.setBounds(second.withSizeKeepingCentre(44, std::min(30, second.getHeight())));
            take(3);
            c.meter.setBounds(take(8).reduced(0, 4));
            c.volume.setBounds(column);
        }
        return;
    }
    auto phones = area.removeFromBottom(theme::size(28, 34, 44));
    const int half = (phones.getWidth() - 1) / 2;
    channels_[0]->headphones.setBounds(phones.removeFromLeft(half));
    phones.removeFromLeft(1);
    channels_[1]->headphones.setBounds(phones);
    area.removeFromBottom(1);
    area.reduce(6, 4);
    for (size_t i = 0; i < 2; ++i) {
        auto& c = *channels_[i];
        auto column = i == 0 ? area.removeFromLeft(area.getWidth() / 2) : area;
        const auto take = [&](int width) { return i == 0 ? column.removeFromLeft(width) : column.removeFromRight(width); };
        auto knobs = take(54);
        const int height = knobs.getHeight() / 5;
        for (auto* knob : {&c.trim, &c.high, &c.mid, &c.low, &c.filter}) knob->setBounds(knobs.removeFromTop(height).reduced(0, 1));
        take(4);
        c.meter.setBounds(take(11).reduced(0, 6));
        take(2);
        c.volume.setBounds(column);
    }
}
