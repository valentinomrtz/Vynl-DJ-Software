#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <map>
#include <vector>

// Qué hace cada botón y cada mando de la controladora, y cuánto responden los giros.
// Se guarda en los ajustes solo lo que cambia respecto al reparto inicial.
enum class Command {
    none, same, // same: en la segunda capa, lo mismo que sin ella
    play, cue, sync, keyLock, headphones, load, bendDown, bendUp, beatsBack, beatsForward,
    loop8th, loopQuarter, loopHalfBeat, loop1, loop2, loop4, loop8, loop16,
    hotCue1, hotCue2, hotCue3, hotCue4, hotCue5, hotCue6, hotCue7, hotCue8,
    stemDrums, stemBass, stemMelody, stemVocals, swapDrums, swapBass, swapMelody, swapVocals, fxAssign1, fxAssign2,
    fx11, fx12, fx13, fx21, fx22, fx23,
    slip, quantize, reverse, censor, loopIn, loopOut, loopHalf, loopDouble, loopBack, loopForward,
    roll8, roll4, roll2, roll1, beatsBack16, beatsForward16, keyDown, keyUp, keyMatch,
    listUp, listDown, folderOut, folderIn, jogScratch, jogSearch, zoomIn, zoomOut, nextView, layer, record,
    // Mandos con recorrido
    volume, high, mid, low, gain, filter, fxMix1, fxMix2, crossfader
};

struct CommandInfo {
    Command command;
    const char* id;    // el que se guarda
    const char* name;
    const char* group;
    bool deck;         // actúa sobre un deck
    bool knob;
};
const std::vector<CommandInfo>& commandCatalog();
const CommandInfo& infoOf(Command command);

struct Binding {
    Command command = Command::none;
    int deck = 0;
    bool operator==(const Binding&) const = default;
};
juce::String describe(const Binding& binding);

enum class Feel { jogMix, jogPaused, jogSearch, jogList, pitch, jogScratch }; // se guardan en este orden
constexpr int kFeels = 6;

class ControllerMap {
public:
    explicit ControllerMap(juce::PropertiesFile& settings);

    // control: número de nota o de mando (docs/controladoras.md). layer: 0 normal, 1 con Automix.
    Binding at(int control, int layer) const; // puede ser "same"
    Binding resolve(int control, bool layer) const;
    bool changed(int control) const;
    void set(int control, int layer, Binding binding);
    void reset();

    double feel(Feel f) const { return feel_[static_cast<size_t>(f)]; } // 1 = el inicial
    void setFeel(Feel f, double value);
    static constexpr double kMinFeel = 0.05, kMaxFeel = 3.0;

private:
    using Key = std::pair<int, int>;
    static const std::map<Key, Binding>& initial();
    void save();

    juce::PropertiesFile& settings_;
    std::map<Key, Binding> changes_;
    std::array<double, kFeels> feel_{1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
};
