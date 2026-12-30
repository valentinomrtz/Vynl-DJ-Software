#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>

// Colores del perfil activo. Se leen al dibujar; los componentes que copian alguno lo
// renuevan en lookAndFeelChanged().
namespace theme {
inline juce::Colour gap, background, panel, cell, control, high, text, dimText, faintText, play, cue, error;

struct DeckColours {
    juce::Colour main, dark, light;
};
inline std::array<DeckColours, 2> decks;
inline std::array<juce::Colour, 6> heat;     // nivel, de menos a más
inline std::array<juce::Colour, 8> hotCues;

// Archivo, en los cuatro cortes de DESIGN.md.
juce::Font body(float height);
juce::Font strong(float height);
juce::Font label(float height);
juce::Font display(float height);

struct Profile {
    juce::String id, name;
};
const std::vector<Profile>& profiles(); // de themes/perfiles.json

// Si el perfil no existe, usa el primero. Devuelve el que queda activo.
juce::String apply(const juce::String& id, juce::LookAndFeel& look);

// Controles planos y sin esquinas redondeadas (DESIGN.md).
class Look : public juce::LookAndFeel_V4 {
public:
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return body(14.0f); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return body(14.0f); }
    juce::Font getPopupMenuFont() override { return body(15.0f); }
    juce::Font getLabelFont(juce::Label&) override { return body(14.0f); }
    void drawComboBox(juce::Graphics&, int width, int height, bool, int, int, int, int, juce::ComboBox&) override;
};
}
