#include "ControllerMap.h"
#include "Language.h"

namespace {
constexpr auto kButtonsKey = "hercules.buttons";
constexpr auto kFeelKey = "hercules.feel";
constexpr int kDeckB = 20; // las notas del deck B son las del A más 20
using C = Command;
}

const std::vector<CommandInfo>& commandCatalog() {
    static const std::vector<CommandInfo> all{
        {C::none, "nada", "Nada", "", false, false},
        {C::same, "igual", "Lo mismo que sin Automix", "", false, false},
        {C::play, "play", "Play", "Reproducir", true, false},
        {C::cue, "cue", "Cue", "Reproducir", true, false},
        {C::sync, "sync", "Sync", "Reproducir", true, false},
        {C::keyLock, "tono", "Bloquear tono", "Reproducir", true, false},
        {C::keyDown, "tonomenos", "Bajar un semitono", "Reproducir", true, false},
        {C::keyUp, "tonomas", "Subir un semitono", "Reproducir", true, false},
        {C::keyMatch, "tonoigualar", "Igualar el tono", "Reproducir", true, false},
        {C::bendDown, "frenar", "Frenar", "Reproducir", true, false},
        {C::bendUp, "acelerar", "Acelerar", "Reproducir", true, false},
        {C::beatsBack, "atras4", "Atrás 4 golpes", "Reproducir", true, false},
        {C::beatsForward, "adelante4", "Adelante 4 golpes", "Reproducir", true, false},
        {C::beatsBack16, "atras16", "Atrás 16 golpes", "Reproducir", true, false},
        {C::beatsForward16, "adelante16", "Adelante 16 golpes", "Reproducir", true, false},
        {C::reverse, "reversa", "Marcha atrás", "Reproducir", true, false},
        {C::censor, "censura", "Censura (mantener)", "Reproducir", true, false},
        {C::slip, "slip", "Slip", "Reproducir", true, false},
        {C::quantize, "cuantizar", "Cuantizar", "Reproducir", true, false},
        {C::headphones, "cascos", "Auriculares", "Reproducir", true, false},
        {C::load, "cargar", "Cargar la elegida", "Reproducir", true, false},
        {C::loop8th, "bucle1_8", "Bucle de 1/8", "Bucles", true, false},
        {C::loopQuarter, "bucle1_4", "Bucle de 1/4", "Bucles", true, false},
        {C::loopHalfBeat, "bucle1_2", "Bucle de 1/2", "Bucles", true, false},
        {C::loop1, "bucle1", "Bucle de 1", "Bucles", true, false},
        {C::loop2, "bucle2", "Bucle de 2", "Bucles", true, false},
        {C::loop4, "bucle4", "Bucle de 4", "Bucles", true, false},
        {C::loop8, "bucle8", "Bucle de 8", "Bucles", true, false},
        {C::loop16, "bucle16", "Bucle de 16", "Bucles", true, false},
        {C::loopIn, "entrada", "Entrada del bucle", "Bucles", true, false},
        {C::loopOut, "salida", "Salida del bucle", "Bucles", true, false},
        {C::loopHalf, "mitad", "Bucle a la mitad", "Bucles", true, false},
        {C::loopDouble, "doble", "Bucle al doble", "Bucles", true, false},
        {C::loopBack, "bucleatras", "Mover bucle atrás", "Bucles", true, false},
        {C::loopForward, "bucleadelante", "Mover bucle adelante", "Bucles", true, false},
        {C::roll8, "roll8", "Roll de 1/8", "Loop roll (mantener)", true, false},
        {C::roll4, "roll4", "Roll de 1/4", "Loop roll (mantener)", true, false},
        {C::roll2, "roll2", "Roll de 1/2", "Loop roll (mantener)", true, false},
        {C::roll1, "roll1", "Roll de 1", "Loop roll (mantener)", true, false},
        {C::hotCue1, "hot1", "Hot cue 1", "Hot cues", true, false},
        {C::hotCue2, "hot2", "Hot cue 2", "Hot cues", true, false},
        {C::hotCue3, "hot3", "Hot cue 3", "Hot cues", true, false},
        {C::hotCue4, "hot4", "Hot cue 4", "Hot cues", true, false},
        {C::hotCue5, "hot5", "Hot cue 5", "Hot cues", true, false},
        {C::hotCue6, "hot6", "Hot cue 6", "Hot cues", true, false},
        {C::hotCue7, "hot7", "Hot cue 7", "Hot cues", true, false},
        {C::hotCue8, "hot8", "Hot cue 8", "Hot cues", true, false},
        {C::stemDrums, "bateria", "Batería", "Stems", true, false},
        {C::stemBass, "bajo", "Bajo", "Stems", true, false},
        {C::stemMelody, "melodia", "Melodía", "Stems", true, false},
        {C::stemVocals, "voz", "Voz", "Stems", true, false},
        {C::swapDrums, "pasabateria", "Pasar la batería", "Stems", true, false},
        {C::swapBass, "pasabajo", "Pasar el bajo", "Stems", true, false},
        {C::swapMelody, "pasamelodia", "Pasar la melodía", "Stems", true, false},
        {C::swapVocals, "pasavoz", "Pasar la voz", "Stems", true, false},
        {C::fxAssign1, "fx1deck", "FX 1 en este deck", "Efectos", true, false},
        {C::fxAssign2, "fx2deck", "FX 2 en este deck", "Efectos", true, false},
        {C::fx11, "fx11", "Efecto 1.1", "Efectos", false, false},
        {C::fx12, "fx12", "Efecto 1.2", "Efectos", false, false},
        {C::fx13, "fx13", "Efecto 1.3", "Efectos", false, false},
        {C::fx21, "fx21", "Efecto 2.1", "Efectos", false, false},
        {C::fx22, "fx22", "Efecto 2.2", "Efectos", false, false},
        {C::fx23, "fx23", "Efecto 2.3", "Efectos", false, false},
        {C::listUp, "arriba", "Subir en la lista", "Biblioteca", false, false},
        {C::listDown, "abajo", "Bajar en la lista", "Biblioteca", false, false},
        {C::folderOut, "salir", "Ir a carpetas y salir", "Biblioteca", false, false},
        {C::folderIn, "entrar", "Entrar en la carpeta", "Biblioteca", false, false},
        {C::jogScratch, "scratch", "Scratch con el jog", "General", false, false},
        {C::jogSearch, "buscar", "Buscar con el jog", "General", false, false},
        {C::zoomIn, "acercar", "Acercar la onda", "General", false, false},
        {C::zoomOut, "alejar", "Alejar la onda", "General", false, false},
        {C::nextView, "vista", "Cambiar de vista", "General", false, false},
        {C::layer, "capa", "Segunda función", "General", false, false},
        {C::record, "grabar", "Grabar", "General", false, false},
        {C::volume, "volumen", "Volumen", "Mezclador", true, true},
        {C::high, "agudos", "Agudos", "Mezclador", true, true},
        {C::mid, "medios", "Medios", "Mezclador", true, true},
        {C::low, "graves", "Graves", "Mezclador", true, true},
        {C::gain, "ganancia", "Ganancia", "Mezclador", true, true},
        {C::filter, "filtro", "Filtro", "Mezclador", true, true},
        {C::fxMix1, "fx1mezcla", "Mezcla de FX 1", "Efectos", false, true},
        {C::fxMix2, "fx2mezcla", "Mezcla de FX 2", "Efectos", false, true},
        {C::crossfader, "crossfader", "Crossfader", "Mezclador", false, true}};
    return all;
}

const CommandInfo& infoOf(Command command) {
    const auto& all = commandCatalog();
    return *std::find_if(all.begin(), all.end(), [command](const auto& i) { return i.command == command; });
}

juce::String describe(const Binding& b) {
    const auto& info = infoOf(b.command);
    return tr(info.name) + (info.deck ? (b.deck == 0 ? ", deck A" : ", deck B") : "");
}

const std::map<ControllerMap::Key, Binding>& ControllerMap::initial() {
    static const auto map = [] {
        std::map<Key, Binding> m;
        const std::array<std::pair<int, Command>, 18> deck{{
            {0x01, C::loop1}, {0x02, C::loop2}, {0x03, C::loop4}, {0x04, C::loop8},
            {0x05, C::hotCue1}, {0x06, C::hotCue2}, {0x07, C::hotCue3}, {0x08, C::hotCue4},
            {0x0A, C::bendDown}, {0x0B, C::bendUp}, {0x0C, C::beatsBack}, {0x0D, C::beatsForward},
            {0x0E, C::cue}, {0x0F, C::play}, {0x10, C::headphones}, {0x11, C::load}, {0x12, C::sync}, {0x13, C::keyLock}}};
        const std::array<std::pair<int, Command>, 12> second{{
            {0x0A, C::censor}, {0x0B, C::slip}, {0x0C, C::beatsBack16}, {0x0D, C::beatsForward16},
            {0x01, C::stemDrums}, {0x02, C::stemBass}, {0x03, C::stemMelody}, {0x04, C::stemVocals},
            {0x05, C::hotCue5}, {0x06, C::hotCue6}, {0x07, C::hotCue7}, {0x08, C::hotCue8}}};
        const std::array<std::pair<int, Command>, 4> knobs{{{0x34, C::volume}, {0x35, C::high}, {0x36, C::mid}, {0x37, C::low}}};
        for (int d = 0; d < 2; ++d) {
            for (const auto& [note, command] : deck) m[{note + d * kDeckB, 0}] = {command, d};
            for (const auto& [note, command] : second) m[{note + d * kDeckB, 1}] = {command, d};
            for (const auto& [number, command] : knobs) m[{number + d * 5, 0}] = {command, d};
        }
        m[{0x29, 0}] = {C::listUp, 0};
        m[{0x2A, 0}] = {C::listDown, 0};
        m[{0x2B, 0}] = {C::folderIn, 0};
        m[{0x2C, 0}] = {C::folderOut, 0};
        m[{0x2D, 0}] = {C::jogScratch, 0};
        m[{0x2D, 1}] = {C::jogSearch, 0};
        m[{0x2E, 0}] = {C::layer, 0};
        m[{0x38, 0}] = {C::crossfader, 0};
        return m;
    }();
    return map;
}

ControllerMap::ControllerMap(juce::PropertiesFile& settings) : settings_(settings) {
    // control.capa=orden.deck, separados por espacios. Lo que no se entienda se deja como venía.
    for (const auto& item : juce::StringArray::fromTokens(settings.getValue(kButtonsKey), " ", "")) {
        const auto where = item.upToFirstOccurrenceOf("=", false, false), what = item.fromFirstOccurrenceOf("=", false, false);
        const Key key{where.upToFirstOccurrenceOf(".", false, false).getIntValue(), where.fromFirstOccurrenceOf(".", false, false).getIntValue()};
        const auto id = what.upToFirstOccurrenceOf(".", false, false);
        for (const auto& info : commandCatalog())
            if (id == info.id && initial().count({key.first, 0}) != 0 && (key.second == 0 || key.second == 1))
                changes_[key] = {info.command, juce::jlimit(0, 1, what.fromFirstOccurrenceOf(".", false, false).getIntValue())};
    }
    const auto feels = juce::StringArray::fromTokens(settings.getValue(kFeelKey), " ", "");
    for (int i = 0; i < std::min(kFeels, feels.size()); ++i)
        if (const double v = feels[i].getDoubleValue(); v > 0.0) feel_[static_cast<size_t>(i)] = juce::jlimit(kMinFeel, kMaxFeel, v);
}

Binding ControllerMap::at(int control, int layer) const {
    if (const auto it = changes_.find({control, layer}); it != changes_.end()) return it->second;
    if (const auto it = initial().find({control, layer}); it != initial().end()) return it->second;
    return {layer == 1 ? Command::same : Command::none, 0};
}

Binding ControllerMap::resolve(int control, bool layer) const {
    if (layer)
        if (const auto b = at(control, 1); b.command != Command::same) return b;
    return at(control, 0);
}

bool ControllerMap::changed(int control) const { return changes_.count({control, 0}) + changes_.count({control, 1}) != 0; }

void ControllerMap::set(int control, int layer, Binding binding) {
    changes_.erase({control, layer});
    if (!(at(control, layer) == binding)) changes_[{control, layer}] = binding;
    save();
}

void ControllerMap::reset() {
    changes_.clear();
    feel_.fill(1.0);
    save();
}

void ControllerMap::setFeel(Feel f, double value) {
    feel_[static_cast<size_t>(f)] = juce::jlimit(kMinFeel, kMaxFeel, value);
    save();
}

void ControllerMap::save() {
    juce::StringArray items, feels;
    for (const auto& [key, b] : changes_)
        items.add(juce::String(key.first) + "." + juce::String(key.second) + "=" + infoOf(b.command).id + "." + juce::String(b.deck));
    for (const double f : feel_) feels.add(juce::String(f, 3));
    settings_.setValue(kButtonsKey, items.joinIntoString(" "));
    settings_.setValue(kFeelKey, feels.joinIntoString(" "));
}
