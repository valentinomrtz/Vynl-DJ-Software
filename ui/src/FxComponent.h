#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Controls.h"
#include "vynl/Engine.h"

// Las dos unidades de efectos. Cada una encadena tres y se asigna al deck A, al B o a los dos.
class FxComponent : public juce::Component {
public:
    FxComponent(vynl::Engine& engine, juce::PropertiesFile& settings);
    void choose(int unit, int slot, vynl::FxType type);
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct Slot {
        explicit Slot(const juce::String& place);
        Knob amount;
        Cell on, list{"..."};
        vynl::FxType type = vynl::FxType::delay;
    };
    struct Unit {
        explicit Unit(int index);
        std::array<Cell, 2> assign;
        Knob mix;
        std::array<std::unique_ptr<Slot>, vynl::kFxSlots> slots;
    };
    void showMenu(int unit, int slot);
    void save();

    vynl::Engine& engine_;
    juce::PropertiesFile& settings_;
    std::array<std::unique_ptr<Unit>, vynl::kFxUnits> units_;
};
