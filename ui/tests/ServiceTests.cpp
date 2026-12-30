// Recorre los servicios completos contra un servidor de imitación (servidor_falso.py).
// Uso: vynl_service_tests http://127.0.0.1:PUERTO [carpeta para capturas]
#include <juce_events/juce_events.h>
#include <iostream>
#include "../src/services/RemoteSource.h"
#include "../src/services/SecretStore.h"
#include "../src/services/ServiceError.h"
#include "../src/services/TraktorCollection.h"

namespace {
int failures = 0;
}
void check(bool ok, const char* what) {
    std::cout << (ok ? "  bien   " : "  FALLA  ") << what << std::endl;
    if (!ok) ++failures;
}
void testPanel(const juce::String& base, const juce::File& folder, const juce::File& collection, const juce::File& captures);
void testMp3(const juce::File& folder, bool withInfo);

namespace {
template <typename Function>
juce::String errorOf(Function&& f) {
    try { f(); } catch (const ServiceError& e) { return e.text(); }
    return {};
}
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const juce::ScopedJuceInitialiser_GUI juce;
    const juce::String base(argv[1]);
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getChildFile("vynl-pruebas-" + juce::String(juce::Random::getSystemRandom().nextInt(1 << 30)));
    folder.createDirectory();
    std::atomic<bool> cancelled{false};
    // Hace de navegador: el servidor falso redirige a 127.0.0.1 con el código.
    const auto browser = [](const juce::URL& url) {
        juce::Thread::launch([url] { url.readEntireTextStream(); });
    };

    std::cout << "Spotify" << std::endl;
    auto spotify = makeSpotify(folder, base + "/sp", base + "/spa");
    check(!spotify->session().connected(), "empieza sin conectar");
    check(errorOf([&] { spotify->playlists(); }).contains("Conecta"), "sin cuenta, lo dice");
    check(errorOf([&] { spotify->session().login("malo", {}, browser, cancelled); }).contains("Client ID"), "Client ID erróneo");
    spotify->session().login("id-bueno", {}, browser, cancelled);
    check(spotify->session().connected(), "login con PKCE verificado por el servidor");
    const auto lists = spotify->playlists();
    check(lists.size() == 53 && lists[1].name == "Lista 0" && lists[1].count == 3, "listas paginadas");
    const auto tracks = spotify->tracks("lista0");
    check(tracks.size() == 1 && tracks[0].artist == juce::String::fromUTF8("Polígono, Ana") && tracks[0].seconds == 201.5,
          "canciones, sin episodios ni huecos");
    check(spotify->tracks("liked").size() == 1, "canciones que te gustan");
    check(errorOf([&] { spotify->tracks("limite"); }).contains("7 segundos"), "límite de peticiones");
    check(errorOf([&] { spotify->tracks("../me"); }).isNotEmpty(), "identificador no válido");
    check(spotify->tracks("caduca").size() == 1, "renueva el permiso si caduca a medias");

   #if JUCE_WINDOWS
    check(spotify->session().remembered(), "credenciales guardadas");
    juce::MemoryBlock raw;
    folder.getChildFile("spotify.cred").loadFileAsData(raw);
    check(raw.getSize() > 0 && !raw.toString().contains("refresco"), "el archivo está cifrado");
    auto again = makeSpotify(folder, base + "/sp", base + "/spa");
    check(again->session().connected() && again->playlists().size() == 53, "la sesión sobrevive al reinicio");
   #endif
    check(errorOf([&] { spotify->tracks("revocada"); }).contains("caducado") && !spotify->session().connected(), "permiso retirado");
    spotify->disconnect();
    check(!folder.getChildFile("spotify.cred").exists(), "desconectar borra las credenciales");

    std::cout << "SoundCloud" << std::endl;
    auto cloud = makeSoundCloud(folder, base + "/sc", base + "/sca");
    check(errorOf([&] { cloud->session().login("id-bueno", {}, browser, cancelled); }).contains("Secret"), "exige el secreto");
    cloud->session().login("id-bueno", "secreto", browser, cancelled);
    const auto found = cloud->search(juce::String::fromUTF8("relé & más"));
    check(found.size() == 2 && found[0].artist == "Sello" && found[0].playable && !found[1].playable, "búsqueda y acceso");
    check(cloud->playlists().size() == 2, "listas");
    check(cloud->tracks("liked").size() == 3, "me gusta, dos páginas");
    check(errorOf([&] { cloud->tracks("trampa"); }).contains("no válida") || errorOf([&] { cloud->tracks("trampa"); }).isNotEmpty(),
          "no sigue páginas de otro servidor");
    cloud->disconnect();
    check(!cloud->session().connected(), "desconectar");

    std::cout << "Cancelar" << std::endl;
    cancelled = true;
    check(errorOf([&] { spotify->session().login("id-bueno", {}, [](const juce::URL&) {}, cancelled); }).contains("cancelada"), "cancelar el login");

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
    const auto captures = argc > 2 ? juce::File(juce::String::fromUTF8(argv[2])) : juce::File();
    testPanel(base, folder, nml, captures);
    testMp3(folder, false);
    testMp3(folder, true);
    nml.replaceWithText("roto");
    check(errorOf([&] { traktor::read(nml); }).isNotEmpty(), "colección dañada");

    folder.deleteRecursively();
    std::cout << (failures == 0 ? "Todo bien" : "Hay fallos") << std::endl;
    return failures == 0 ? 0 : 1;
}
