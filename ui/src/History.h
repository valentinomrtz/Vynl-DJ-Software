#pragma once
#include <juce_core/juce_core.h>
#include <vector>

// Lo que ha sonado en cada sesión. Cada una es un archivo de texto con columnas separadas por
// tabuladores, que se puede abrir con cualquier programa. Sin canciones no se crea ninguno.
class History {
public:
    struct Entry {
        juce::Time time;
        int deck = 0;
        juce::String title, artist;
        double bpm = 0.0;
        juce::String key;
        juce::File file;
    };
    struct Session {
        juce::File file;
        std::vector<Entry> entries;
    };

    explicit History(juce::File folder);
    bool add(const Entry& entry); // a la sesión de ahora
    const std::vector<Session>& sessions() const { return sessions_; } // la más reciente, primero
    bool playedNow(const juce::File& track) const; // en la sesión de ahora

private:
    const juce::File folder_;
    std::vector<Session> sessions_;
    bool started_ = false; // la primera es la de ahora
};
