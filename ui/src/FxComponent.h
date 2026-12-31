#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Controls.h"
#include "vynl/Engine.h"

// Las dos unidades de efectos. Cada una encadena tres y se asigna al deck A, al B o a los dos.
class FxComponent : public juce::Component {
public:
    FxComponent(vynl::Engine& engine, juce::PropertiesFile& settings);
    void choose(int unit, int slot, vynl::FxType type);
    // Para las controladoras.
    void toggle(int unit, int slot) { flip(units_[static_cast<size_t>(unit)]->slots[static_cast<size_t>(slot)]->on); }
    bool isOn(int unit, int slot) const { return units_[static_cast<size_t>(unit)]->slots[static_cast<size_t>(slot)]->on.getToggleState(); }
    void toggleAssign(int unit, int deck) { flip(units_[static_cast<size_t>(unit)]->assign[static_cast<size_t>(deck)]); }
    bool assigned(int unit, int deck) const { return units_[static_cast<size_t>(unit)]->assign[static_cast<size_t>(deck)].getToggleState(); }
    juce::Slider& mix(int unit) { return units_[static_cast<size_t>(unit)]->mix; }
    void rename(); // los nombres de los efectos no se traducen, sus mandos sí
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
    static void flip(Cell& cell) {
        cell.setToggleState(!cell.getToggleState(), juce::dontSendNotification);
        cell.onClick();
    }
    void showMenu(int unit, int slot);

    void save();

    vynl::Engine& engine_;
    juce::PropertiesFile& settings_;
    std::array<std::unique_ptr<Unit>, vynl::kFxUnits> units_;
};
