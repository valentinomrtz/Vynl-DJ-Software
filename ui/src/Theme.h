#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

// Colores del perfil activo. Se leen al dibujar; los componentes que copian alguno lo
// renuevan en lookAndFeelChanged().
namespace theme {
inline juce::Colour background, panel, cell, control, text, dimText, wave, play, cue, error;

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
    void drawComboBox(juce::Graphics&, int width, int height, bool, int, int, int, int, juce::ComboBox&) override;
};
}
