#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Language.h"
#include "Theme.h"

// Controles dibujados según DESIGN.md. El color se pide al dibujar para que el cambio de
// perfil sea inmediato.
using ColourSource = std::function<juce::Colour()>;

class Knob : public juce::Slider {
public:
    Knob(const juce::String& label, const juce::String& accessibleName, ColourSource colour, double low, double reset, double high);
    void setLabel(const juce::String& label) { label_ = label; repaint(); }
    const juce::String& label() const { return label_; }
    void paint(juce::Graphics& g) override;

private:
    juce::String label_;
    ColourSource colour_;
    double reset_;
};

class Fader : public juce::Slider {
public:
    Fader(const juce::String& accessibleName, bool vertical, ColourSource colour, double low, double reset, double high);
    void setInverted() { inverted_ = true; } // el máximo, abajo
    double valueToProportionOfLength(double value) override {
        const double p = juce::Slider::valueToProportionOfLength(value);
        return inverted_ ? 1.0 - p : p;
    }
    double proportionOfLengthToValue(double p) override {
        return juce::Slider::proportionOfLengthToValue(inverted_ ? 1.0 - p : p);
    }
    void paint(juce::Graphics& g) override;

private:
    ColourSource colour_;
    bool inverted_ = false;
};

// Botón plano. Con el color de relleno, el texto pasa a negro.
class Cell : public juce::Button {
public:
    enum class Icon { none, play, pause, headphones, left, right };

    explicit Cell(const juce::String& text = {}, ColourSource colour = {});
    void setIcon(Icon icon);
    void setFillWhenOn(ColourSource colour) { fill_ = std::move(colour); }
    // Pestaña: texto pequeño y, encendida, una raya de color en vez del relleno.
    void setTab() { tab_ = true; }
    // Distintivo numerado de los hot cues.
    void setBadge(const juce::String& badge, ColourSource colour);

    std::function<void(bool down)> onHold; // pulsar y soltar
    std::function<void()> onSecondary;     // botón derecho

private:
    void paintButton(juce::Graphics& g, bool over, bool down) override;
    void buttonStateChanged() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    ColourSource colour_, fill_, badgeColour_;
    juce::String badge_;
    Icon icon_ = Icon::none;
    bool held_ = false, tab_ = false;
};

// Nivel de un stem: tocar lo quita o lo pone, arrastrar de lado lo regula.
class StemCell : public juce::Slider {
public:
    StemCell(const juce::String& label, const juce::String& accessibleName, ColourSource colour);
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent&) override {}
    void setLabel(const juce::String& label) { label_ = label; repaint(); }
    const juce::String& label() const { return label_; }

private:
    juce::String label_;
    ColourSource colour_;
    double before_ = 1.0, last_ = 1.0; // al pulsar, y el que vuelve al ponerlo
    bool dragging_ = false;
};

// Elige una distribución de la pantalla; dibuja un croquis de ella.
class ViewButton : public juce::Button {
public:
    explicit ViewButton(int view) : juce::Button({}), view_(view) { setWantsKeyboardFocus(false); }
    void paintButton(juce::Graphics& g, bool over, bool down) override;

private:
    const int view_;
};

// Cambia al idioma elegido todo lo que ya está en pantalla.
void retranslate(juce::Component& root, bool wasEnglish);

class Meter : public juce::Component {
public:
    Meter() { setInterceptsMouseClicks(false, false); }
    void push(float peak); // una vez por fotograma
    void paint(juce::Graphics& g) override;

private:
    float level_ = 0.0f, hold_ = 0.0f;
    int holdFrames_ = 0, drawn_ = -1, drawnHold_ = -1;
};
