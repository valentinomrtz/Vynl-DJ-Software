#include "TraktorCollection.h"
#include <juce_data_structures/juce_data_structures.h>
#include "ServiceError.h"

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
    for (const auto* entry : entries->getChildWithTagNameIterator("ENTRY")) {
        const auto* location = entry->getChildByName("LOCATION");
        if (location == nullptr) continue;
        // Traktor separa las carpetas con "/:". En macOS el volumen es un nombre, no una letra.
        const auto volume = location->getStringAttribute("VOLUME");
        const auto path = (volume.endsWithChar(':') ? volume : juce::String())
            + location->getStringAttribute("DIR").replace("/:", "/") + location->getStringAttribute("FILE");
        if (!juce::File::isAbsolutePath(path)) continue;
        const juce::File file(path);
        if (!file.existsAsFile()) { ++result.missing; continue; }
        const auto* info = entry->getChildByName("INFO");
        result.tracks.push_back({entry->getStringAttribute("TITLE"), entry->getStringAttribute("ARTIST"), file,
                                 info != nullptr ? info->getDoubleAttribute("PLAYTIME") : 0.0});
    }
    return result;
}
