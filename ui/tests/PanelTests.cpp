// Maneja el panel de fuentes como lo haría el usuario, con una sesión ya iniciada.
#include "../src/History.h"
#include "../src/SourcesComponent.h"
#include "../src/Theme.h"
#include "../src/TrackLoader.h"

void check(bool ok, const char* what);

namespace {
template <typename Type, typename Match>
Type* find(juce::Component& root, Match match) {
    for (auto* child : root.getChildren())
        if (auto* typed = dynamic_cast<Type*>(child); typed != nullptr && child->isVisible() && match(*typed)) return typed;
    return nullptr;
}
bool click(juce::Component& root, const char* text) {
    auto* b = find<juce::Button>(root, [&](auto& x) { return x.getButtonText() == juce::String::fromUTF8(text); });
    if (b == nullptr || !b->isEnabled()) return false;
    b->onClick();
    return true;
}
template <typename Condition>
bool waitFor(Condition condition) {
    for (int i = 0; i < 500; ++i) {
        if (condition()) return true;
        juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
    }
    return false;
}
}

// 100 tramas MP3 de silencio con basura detrás: JUCE estima que dura más de lo que dura.
void testMp3(const juce::File& folder, bool withInfo) {
    juce::MemoryBlock data;
    for (int i = 0; i < 100; ++i) {
        const juce::uint8 header[] = {0xff, 0xfb, 0x90, 0x00};
        data.append(header, 4);
        data.append(std::array<char, 413>{}.data(), 413);
    }
    data.append(std::array<char, 8000>{}.data(), 8000);
    if (withInfo) data.copyFrom("Info", 36, 4);
    const auto file = folder.getChildFile("largo.mp3");
    file.replaceWithData(data.getData(), data.getSize());
    TrackLoader loader;
    LoadResult result;
    bool done = false;
    LocalTrack track;
    track.file = file;
    loader.load(track, [&](LoadResult r) { result = std::move(r); done = true; });
    check(waitFor([&] { return done; }) && result.error.isEmpty() && result.audio != nullptr
          && result.info->frames > 95 * 1152 && result.info->frames <= 101 * 1152, "MP3 con la duración mal estimada");
    check(std::abs(result.info->traktorOffsetMs - (withInfo ? -26.122 : 0.0)) < 0.01, "desfase con los tiempos de Traktor");
}

void testPanel(const juce::File& folder, const juce::File& collection, const juce::File& captures) {
    theme::Look look;
    theme::apply("acido", look);
    juce::LookAndFeel::setDefaultLookAndFeel(&look);
    {
        const auto music = folder.getChildFile("DJ");
        music.getChildFile("Techno").createDirectory();
        music.getChildFile("Techno/Subsuelo.mp3").replaceWithText("x");
        History history(folder.getChildFile("historial"));
        history.add({juce::Time(2026, 11, 30, 22, 41, 5), 0, "Perdida", "Alguien", 120.0, "8A", folder.getChildFile("no-esta.mp3")});
        SourcesComponent panel(collection, music);
        panel.setHistory(history);
        panel.setSize(1280, 340);
        juce::File loaded;
        int loadedDeck = -1;
        panel.onLoad = [&](int deck, const LocalTrack& t) { loaded = t.file; loadedDeck = deck; };

        const auto list = [&](const char* title) { return find<juce::ListBox>(panel, [&](auto& x) { return x.getTitle() == title; }); };
        const auto says = [&](const char* text) {
            return find<juce::Label>(panel, [&](auto& x) { return x.getText().contains(juce::String::fromUTF8(text)); }) != nullptr;
        };
        const auto snap = [&](const char* name) {
            if (captures == juce::File()) return;
            const auto file = captures.getChildFile(name);
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(panel.createComponentSnapshot(panel.getLocalBounds()), out);
        };

        check(waitFor([&] { return says("2 canciones"); }), "panel: Traktor y carpeta");
        auto* box = find<juce::TextEditor>(panel, [](auto& x) { return x.getTitle() == "Buscar"; });
        box->setText("rele");
        check(waitFor([&] { return says("1 canción"); }), "panel: busca sin tildes");
        check(click(panel, "Artista") && says("Nada con ese nombre"), "panel: buscar solo por artista");
        check(click(panel, "×") && box->isEmpty() && says("2 canciones") && click(panel, "Todo"), "panel: borrar la búsqueda");
        auto* tracks = list("Canciones");
        tracks->selectRow(0);
        snap("panel.png");
        const auto press = [&](int row, int fromRight) { // toca A o B en una fila
            loaded = {};
            loadedDeck = -1;
            const juce::Point<float> at(static_cast<float>(tracks->getVisibleRowWidth() - fromRight), 20.0f);
            const auto now = juce::Time::getCurrentTime();
            tracks->getListBoxModel()->listBoxItemClicked(row, juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at,
                juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, tracks, tracks, now, at, now, 1, false));
        };
        press(0, 60);
        check(loadedDeck == 0 && loaded.getFileName().startsWith("Rel"), "panel: A carga el archivo local");
        press(1, 20);
        check(loadedDeck == 1 && loaded.getFileName() == "Subsuelo.mp3", "panel: B carga la otra");
        press(0, 300);
        check(loadedDeck == -1, "panel: tocar la fila no carga nada");
        // Lo mismo con clics de verdad, que pasan por la ventana y por la lista. Fuera de la pantalla.
        panel.setTopLeftPosition(-20000, -20000);
        panel.addToDesktop(juce::ComponentPeer::windowIsTemporary);
        panel.setVisible(true);
        const auto click2 = [&](int row, int fromRight) {
            loadedDeck = -1;
            const auto at = panel.getLocalPoint(tracks, juce::Point<int>(tracks->getVisibleRowWidth() - fromRight, row * tracks->getRowHeight() + 20)).toFloat();
            for (const int buttons : {0, static_cast<int>(juce::ModifierKeys::leftButtonModifier), 0}) {
                panel.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, at, juce::ModifierKeys(buttons),
                    juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
                juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
            }
            return loadedDeck;
        };
        bool allRight = true;
        for (int i = 0; i < 12; ++i) allRight = click2(i % 2, i % 4 < 2 ? 60 : 20) == (i % 4 < 2 ? 0 : 1) && allRight;
        check(allRight, "panel: doce clics seguidos en A y B, en filas distintas");
        panel.removeFromDesktop();
        // Historial: aunque el archivo ya no esté se ve, pero no se carga.
        auto* tree = list("Carpetas");
        check(tree->getListBoxModel()->getNameForRow(1) == "Historial", "panel: historial en las carpetas");
        tree->getListBoxModel()->listBoxItemClicked(1, juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, tree, tree, {}, {}, {}, 1, false));
        check(tree->getListBoxModel()->getNameForRow(2) == "30/12/2026, 22:41", "panel: con sus sesiones");
        check(tracks->getListBoxModel()->getNameForRow(0) == "Perdida, Alguien", "panel: lo que sonó");
        press(0, 60);
        check(loadedDeck == -1, "panel: no carga lo que ya no está en el disco");
        snap("historial.png");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
