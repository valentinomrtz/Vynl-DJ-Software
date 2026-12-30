#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <vector>

struct LocalTrack {
    juce::String title, artist, genre;
    juce::File file;
    double seconds = 0.0;
    double bpm = 0.0;           // 0 = desconocido
    double firstBeatMs = -1.0;  // origen de la rejilla; negativo = sin rejilla
    int key = -1;               // véase vynl/Key.h
    std::array<double, 8> hotCuesMs{-1, -1, -1, -1, -1, -1, -1, -1}; // negativo = vacío

    bool hasGrid() const { return bpm > 0.0 && firstBeatMs >= 0.0; }
};

struct LocalCollection {
    std::vector<LocalTrack> tracks; // solo las que existen en disco
    int missing = 0;                // entradas cuyo archivo ya no está, ni con otro nombre de carpeta
};

// Lee la colección de Traktor. Nunca la modifica. Lanza std::runtime_error con el motivo, en UTF-8.
namespace traktor {
juce::File findCollection(); // la de la versión más reciente
LocalCollection read(const juce::File& nml);
}

// Añade los archivos de audio de la carpeta que no estén ya, con el nombre como título.
void addFolder(LocalCollection& collection, const juce::File& folder);
