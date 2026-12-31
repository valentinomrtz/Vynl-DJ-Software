#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <map>

// Los textos se escriben en español en el código; aquí se cambian al inglés. La tabla está en
// English.inc y tests/comprobar_idiomas.py avisa si falta alguno.
namespace lang {
using Table = std::map<juce::String, juce::String>;

inline std::atomic<bool> english{false};

inline const Table& toEnglish() {
    static const auto table = [] {
        const std::pair<const char*, const char*> all[] = {
#include "English.inc"
        };
        Table t;
        for (const auto& [es, en] : all) t[juce::String::fromUTF8(es)] = juce::String::fromUTF8(en);
        return t;
    }();
    return table;
}

inline const Table& toSpanish() {
    static const auto table = [] {
        Table t;
        for (const auto& [es, en] : toEnglish()) t.emplace(en, es);
        return t;
    }();
    return table;
}

// Lo que acaba en espacio en la tabla vale como principio: «Bucle de » + «1/4 A».
inline juce::String change(const juce::String& text, const Table& table) {
    if (text.isEmpty()) return text;
    if (const auto it = table.find(text); it != table.end()) return it->second;
    if (text.endsWith(" A") || text.endsWith(" B")) {
        const auto base = text.dropLastCharacters(2), changed = change(base, table);
        if (changed != base) return changed + text.getLastCharacters(2);
    }
    const std::pair<const juce::String, juce::String>* best = nullptr;
    for (const auto& entry : table)
        if (entry.first.endsWithChar(' ') && text.startsWith(entry.first) && (best == nullptr || entry.first.length() > best->first.length())) best = &entry;
    if (best == nullptr) // «Distribución: Clásica»
        if (const auto it = table.find(text.upToFirstOccurrenceOf(": ", false, false)); it != table.end())
            return it->second + ": " + change(text.fromFirstOccurrenceOf(": ", false, false), table);
    return best != nullptr ? best->second + change(text.substring(best->first.length()), table) : text;
}

// Para los textos de los paneles que trae JUCE, que vienen en inglés.
inline void use(bool inEnglish) {
    english = inEnglish;
    juce::LocalisedStrings::setCurrentMappings(inEnglish ? nullptr : new juce::LocalisedStrings(juce::String::fromUTF8(R"es(language: Spanish
countries: es
"Audio device type:" = "Sistema de audio:"
"Output:" = "Salida:"
"Device:" = "Dispositivo:"
"Active output channels:" = "Canales de salida:"
"Sample rate:" = "Frecuencia:"
"Audio buffer size:" = "Tamaño del búfer:"
"Test" = "Probar"
"none" = "ninguna"
"Control Panel" = "Panel de la tarjeta"
"Reset Device" = "Reiniciar"
"Show this device's control panel" = "Abrir el panel de la tarjeta"
"Show advanced settings..." = "Más ajustes..."
"(no audio output channels found)" = "(sin canales de salida)
)es"), false));
}

// Inicial: el del sistema, si es español; si no, inglés.
template <typename Settings>
bool wantsEnglish(const Settings& settings) {
    const auto usual = juce::SystemStats::getUserLanguage().startsWithIgnoreCase("es") ? "es" : "en";
    return settings.getValue("language", usual) == "en";
}
}

inline juce::String tr(const juce::String& text) { return lang::english ? lang::change(text, lang::toEnglish()) : text; }
inline juce::String tr(const char* text) { return tr(juce::String::fromUTF8(text)); }
