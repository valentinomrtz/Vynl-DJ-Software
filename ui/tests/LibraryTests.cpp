// Colección de Traktor, panel de música y carga de MP3. Uso: vynl_library_tests [carpeta para capturas]
#include <juce_events/juce_events.h>
#include <iostream>
#include "../src/TraktorCollection.h"

namespace {
int failures = 0;
}
void check(bool ok, const char* what) {
    std::cout << (ok ? "  bien   " : "  FALLA  ") << what << std::endl;
    if (!ok) ++failures;
}
void testPanel(const juce::File& folder, const juce::File& collection, const juce::File& captures);
void testMp3(const juce::File& folder, bool withInfo);

namespace {
template <typename Function>
juce::String errorOf(Function&& f) {
    try { f(); } catch (const std::runtime_error& e) { return juce::String::fromUTF8(e.what()); }
    return {};
}
}

int main(int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getChildFile("vynl-pruebas-" + juce::String(juce::Random::getSystemRandom().nextInt(1 << 30)));
    folder.createDirectory();
    std::cout << "Traktor" << std::endl;
    const auto song = folder.getChildFile(juce::String::fromUTF8("Relé ñ.mp3"));
    song.replaceWithText("x");
    const auto path = folder.getFullPathName().replaceCharacter('\\', '/');
    const auto volume = path.upToFirstOccurrenceOf("/", false, false);
    const auto dir = path.fromFirstOccurrenceOf("/", true, false).replace("/", "/:") + "/:";
    const auto entry = [&](const juce::String& file) {
        return "<ENTRY TITLE=\"Rel&#233;\" ARTIST=\"A &amp; B\"><LOCATION DIR=\"" + dir + "\" FILE=\"" + file + "\" VOLUME=\"" + volume
            + "\"/><INFO PLAYTIME=\"200\"/><TEMPO BPM=\"124.5\"/><MUSICAL_KEY VALUE=\"15\"/>"
              "<CUE_V2 TYPE=\"0\" START=\"1000.5\" HOTCUE=\"2\"/><CUE_V2 TYPE=\"4\" START=\"50\" HOTCUE=\"-1\"><GRID BPM=\"125\"/></CUE_V2></ENTRY>";
    };
    const auto nml = folder.getChildFile("collection.nml");
    nml.replaceWithText("<?xml version=\"1.0\" encoding=\"UTF-8\"?><NML VERSION=\"20\"><COLLECTION ENTRIES=\"2\">"
                        + entry(song.getFileName()) + entry("falta.mp3") + "</COLLECTION></NML>");
    const auto collection = traktor::read(nml);
    check(collection.tracks[0].hasGrid() && collection.tracks[0].bpm == 125.0 && collection.tracks[0].key == 15
          && collection.tracks[0].hotCuesMs[2] == 1000.5 && collection.tracks[0].hotCuesMs[0] < 0.0, "rejilla, tono y hot cues");
    check(collection.tracks.size() == 1 && collection.missing == 1 && collection.tracks[0].artist == "A & B"
          && collection.tracks[0].seconds == 200.0, "colección con un archivo perdido");
    const auto captures = argc > 1 ? juce::File(juce::String::fromUTF8(argv[1])) : juce::File();
    testPanel(folder, nml, captures);
    testMp3(folder, false);
    testMp3(folder, true);
    nml.replaceWithText("roto");
    check(errorOf([&] { traktor::read(nml); }).isNotEmpty(), "colección dañada");

    folder.deleteRecursively();
    std::cout << (failures == 0 ? "Todo bien" : "Hay fallos") << std::endl;
    return failures == 0 ? 0 : 1;
}
