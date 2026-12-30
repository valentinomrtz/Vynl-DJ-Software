#pragma once
#include <juce_core/juce_core.h>

// Guarda secretos cifrados con la cuenta del usuario del sistema.
// En sistemas sin implementación no guarda nada: la sesión dura lo que la aplicación.
namespace secrets {
juce::String load(const juce::File& file);
bool save(const juce::File& file, const juce::String& text);
}
