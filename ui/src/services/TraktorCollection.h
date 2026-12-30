#pragma once
#include <juce_core/juce_core.h>
#include <vector>

struct LocalTrack {
    juce::String title, artist;
    juce::File file;
    double seconds = 0.0;
};

struct LocalCollection {
    std::vector<LocalTrack> tracks; // solo las que existen en disco
    int missing = 0;                // entradas cuyo archivo ya no está
};

// Lee la colección de Traktor. Nunca la modifica.
namespace traktor {
juce::File findCollection(); // la de la versión más reciente
LocalCollection read(const juce::File& nml);
}
