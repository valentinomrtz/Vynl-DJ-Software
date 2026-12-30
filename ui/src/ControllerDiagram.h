#pragma once
#include <map>
#include "ControllerMap.h"
#include "Controls.h"

// Dibujo de la Hercules DJ Control MP3 e2, con cada control en su sitio. Tocar uno lo elige;
// moverlo en el aparato lo enciende aquí.
class ControllerDiagram : public juce::Component {
public:
    enum class Shape { button, knob, dial, jog, verticalFader, horizontalFader, fixed };
    struct Control {
        int id; // nota o mando; el Shift de cada deck no envía nada
        juce::String name, legend;
        juce::Rectangle<float> area; // en las unidades del dibujo
        Shape shape;
        int deck; // -1 = centro
        bool isKnob() const { return shape == Shape::knob || shape == Shape::verticalFader || shape == Shape::horizontalFader; }
        bool mappable() const { return shape == Shape::button || isKnob(); }
    };
    static const std::vector<Control>& controls();
    static const Control* find(int id);

    explicit ControllerDiagram(const ControllerMap& map);

    std::function<void(int id)> onSelect;
    void select(int id);
    int selected() const { return selected_; }
    void button(int id, bool down);
    void knob(int id, float position);
    void turned(int id);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    juce::AffineTransform placement() const;
    juce::Rectangle<float> placed(const Control& c) const { return c.area.transformedBy(placement()); }
    void refresh(int id);

    const ControllerMap& map_;
    int selected_ = 0x0F;
    std::map<int, float> positions_;
    std::map<int, bool> held_;
    std::map<int, juce::uint32> turnedAt_;
};
