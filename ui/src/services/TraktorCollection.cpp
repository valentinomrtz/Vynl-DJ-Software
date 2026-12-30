#include "TraktorCollection.h"
#include <juce_data_structures/juce_data_structures.h>
#include "ServiceError.h"
#include <algorithm>
#include <set>

juce::File traktor::findCollection() {
    const auto root = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Native Instruments");
    juce::File best;
    for (const auto& folder : root.findChildFiles(juce::File::findDirectories, false, "Traktor*")) {
        const auto file = folder.getChildFile("collection.nml");
        if (file.existsAsFile()
            && (best == juce::File() || folder.getFileName().compareNatural(best.getParentDirectory().getFileName()) > 0))
            best = file;
    }
    return best;
}

LocalCollection traktor::read(const juce::File& nml) {
    const auto xml = juce::parseXML(nml);
    const auto* entries = xml != nullptr ? xml->getChildByName("COLLECTION") : nullptr;
    if (entries == nullptr) throw ServiceError(juce::String::fromUTF8("No se puede leer la colección de Traktor."));

    LocalCollection result;
    juce::StringArray missing;
    std::set<juce::String> present;
    for (const auto* entry : entries->getChildWithTagNameIterator("ENTRY")) {
        const auto* location = entry->getChildByName("LOCATION");
        if (location == nullptr) continue;
        // Traktor separa las carpetas con "/:". En macOS el volumen es un nombre, no una letra.
        const auto volume = location->getStringAttribute("VOLUME");
        const auto path = (volume.endsWithChar(':') ? volume : juce::String())
            + location->getStringAttribute("DIR").replace("/:", "/") + location->getStringAttribute("FILE");
        if (!juce::File::isAbsolutePath(path)) continue;
        const juce::File file(path);
        if (!file.existsAsFile()) { missing.add(file.getFileName().toLowerCase()); continue; }
        present.insert(file.getFileName().toLowerCase());
        const auto* info = entry->getChildByName("INFO");
        LocalTrack track;
        track.title = entry->getStringAttribute("TITLE");
        track.artist = entry->getStringAttribute("ARTIST");
        track.file = file;
        if (info != nullptr) {
            track.seconds = info->getDoubleAttribute("PLAYTIME");
            track.genre = info->getStringAttribute("GENRE");
        }
        if (const auto* tempo = entry->getChildByName("TEMPO")) track.bpm = tempo->getDoubleAttribute("BPM");
        if (const auto* key = entry->getChildByName("MUSICAL_KEY")) track.key = key->getIntAttribute("VALUE", -1);
        for (const auto* mark : entry->getChildWithTagNameIterator("CUE_V2")) {
            const double start = mark->getDoubleAttribute("START", -1.0);
            const int hotCue = mark->getIntAttribute("HOTCUE", -1);
            if (mark->getIntAttribute("TYPE") == 4 && track.firstBeatMs < 0.0) {
                track.firstBeatMs = start;
                if (const auto* grid = mark->getChildByName("GRID")) track.bpm = grid->getDoubleAttribute("BPM", track.bpm);
            }
            if (juce::isPositiveAndBelow(hotCue, 8)) track.hotCuesMs[static_cast<size_t>(hotCue)] = start;
        }
        result.tracks.push_back(std::move(track));
    }
    // Si las canciones se han cambiado de carpeta, Traktor guarda también la entrada antigua.
    result.missing = static_cast<int>(std::count_if(missing.begin(), missing.end(), [&](const auto& name) { return present.count(name) == 0; }));
    return result;
}

void addFolder(LocalCollection& collection, const juce::File& folder) {
    if (!folder.isDirectory()) return;
    std::set<juce::File> known;
    for (const auto& track : collection.tracks) known.insert(track.file);
    for (const auto& file : folder.findChildFiles(juce::File::findFiles | juce::File::ignoreHiddenFiles, true, "*.mp3;*.wav;*.flac;*.ogg;*.aif;*.aiff;*.m4a")) {
        if (known.count(file) != 0) continue;
        LocalTrack track;
        track.file = file;
        track.title = file.getFileNameWithoutExtension();
        collection.tracks.push_back(std::move(track));
    }
}
