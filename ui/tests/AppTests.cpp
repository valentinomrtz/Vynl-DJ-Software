// La aplicación entera sin abrir ventana ni salida de audio. Con una carpeta como argumento
// guarda capturas; con canciones detrás, las carga en A y B.
#include "../src/TrackLoader.h"
#include "../src/CueStore.h"
#include "../src/GridStore.h"
#include "../src/MainComponent.h"

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::cout << (ok ? "  bien   " : "  FALLA  ") << what << std::endl;
    failures += !ok;
}
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
void run(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }

template <typename Type>
Type* find(juce::Component& root, const juce::String& title) {
    for (auto* child : root.getChildren()) {
        if (auto* typed = dynamic_cast<Type*>(child); typed != nullptr && child->getTitle() == title) return typed;
        if (auto* inside = find<Type>(*child, title)) return inside;
    }
    return nullptr;
}

void testRecorder(const juce::File& folder) {
    Recorder recorder;
    check(recorder.start(folder, 48000.0).isEmpty() && recorder.active(), "grabar: empieza");
    juce::AudioBuffer<float> block(2, 480);
    int n = 0;
    for (int b = 0; b < 300; ++b) {
        for (int i = 0; i < 480; ++i, ++n) {
            block.setSample(0, i, 0.5f * std::sin(0.05f * static_cast<float>(n % 100000)));
            block.setSample(1, i, -0.25f);
        }
        recorder.write(block.getArrayOfReadPointers(), 480);
        if (b % 50 == 0) juce::Thread::sleep(5);
    }
    recorder.stop();
    check(!recorder.lostAudio() && !recorder.active(), "grabar: no pierde nada");
    juce::WavAudioFormat wav;
    const std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(recorder.file().createInputStream().release(), true));
    check(reader != nullptr && reader->lengthInSamples == 144000 && reader->bitsPerSample == 24, "grabar: WAV de 24 bits completo");
    juce::AudioBuffer<float> read(2, 1000);
    reader->read(&read, 0, 1000, 70000, true, true);
    float worst = 0.0f;
    for (int i = 0; i < 1000; ++i) {
        worst = std::max(worst, std::abs(read.getSample(0, i) - 0.5f * std::sin(0.05f * static_cast<float>(70000 + i))));
        worst = std::max(worst, std::abs(read.getSample(1, i) + 0.25f));
    }
    check(worst < 1.0e-5f, "grabar: lo grabado es lo que sonaba");
    const auto first = recorder.file();
    recorder.start(folder, 44100.0);
    recorder.stop();
    check(recorder.file() != first && first.existsAsFile(), "grabar: nunca pisa otra grabación");
}

// Archivos dañados y nombres raros, sin pantalla ni audio.
void testLoader(const juce::File& folder) {
    const auto place = folder.getChildFile("cargar");
    place.createDirectory();
    const auto tone = [&](juce::AudioFormat& format, const juce::File& file, int bits, int frames) {
        juce::AudioBuffer<float> audio(2, frames);
        for (int i = 0; i < frames; ++i)
            for (int c = 0; c < 2; ++c) audio.setSample(c, i, 0.4f * std::sin(0.03f * static_cast<float>(i)) * (i % 11025 < 4000 ? 1.0f : 0.1f));
        std::unique_ptr<juce::OutputStream> out = file.createOutputStream();
        const auto writer = format.createWriterFor(out, juce::AudioFormatWriterOptions{}.withSampleRate(44100.0).withNumChannels(2).withBitsPerSample(bits));
        return writer != nullptr && writer->writeFromAudioSampleBuffer(audio, 0, frames);
    };
    const auto patched = [](const juce::File& file, const std::function<void(juce::MemoryBlock&)>& change) {
        juce::MemoryBlock data;
        file.loadFileAsData(data);
        change(data);
        file.replaceWithData(data.getData(), data.getSize());
    };
    juce::WavAudioFormat wav;
    juce::AiffAudioFormat aiff;
    juce::FlacAudioFormat flac;
    TrackLoader loader;

    const auto odd = place.getChildFile(utf8("Ñandú — 東京 🎧 Ünïcode.wav"));
    check(tone(wav, odd, 16, 44100) && loader.decode(odd).audio != nullptr, "cargar: nombres con cualquier letra");
    {
        CueStore cues(place.getChildFile(utf8("áéí 東.json")));
        CueStore::Cues saved{};
        saved[3] = 1234.5;
        check(cues.save(odd, saved) && CueStore(place.getChildFile(utf8("áéí 東.json"))).find(odd) == saved, "cargar: y sus hot cues se guardan");
    }

    {
        const auto spoilt = place.getChildFile("estropeado.json"), copy = place.getChildFile("estropeado.json.copia");
        const juce::String text("{\"C:\\\\a.mp3\": [1, 2, 3");
        spoilt.replaceWithText(text);
        CueStore(spoilt).save(odd, {});
        check(copy.loadFileAsString() == text, "cargar: unos hot cues ilegibles se apartan antes de escribir encima");
        copy.deleteFile();
        spoilt.replaceWithText(text);
        GridStore(spoilt).save(odd, {10.0, 128.0});
        check(copy.loadFileAsString() == text, "cargar: y unas rejillas también");
        copy.deleteFile();
        GridStore(spoilt).save(odd, {20.0, 128.0});
        check(!copy.exists(), "cargar: si se leen bien no hay copia");
    }

    const auto cut = place.getChildFile("cortado.aiff");
    tone(aiff, cut, 16, 44100);
    patched(cut, [](juce::MemoryBlock& data) { data.setSize(data.getSize() / 2); }); // como en una descarga a medias
    const auto half = loader.decode(cut);
    check(half.audio != nullptr && half.audio->frames() > 22000 && half.audio->frames() < 22200, "cargar: un AIFF cortado dura lo que hay, no lo que promete");

    const auto wild = place.getChildFile("disparatado.wav");
    tone(wav, wild, 32, 44100);
    const auto clean = loader.decode(wild);
    patched(wild, [](juce::MemoryBlock& data) {
        const float huge = 3.0e38f;
        for (int i = 0; i < 40; ++i) data.copyFrom(&huge, static_cast<int>(data.getSize()) / 2 / 4 * 4 + 4 * i, 4);
    });
    const auto rough = loader.decode(wild);
    check(clean.info != nullptr && rough.info != nullptr && std::abs(clean.info->autoGain - rough.info->autoGain) < 0.5f, "cargar: unos valores disparatados no cambian el volumen de la canción");

    // Con bytes cambiados o faltando: se carga lo que se pueda o se dice que no, pero nunca se cae.
    juce::Random random(7);
    bool sound = true;
    const std::pair<juce::AudioFormat*, const char*> formats[] = {{&wav, "roto.wav"}, {&aiff, "roto.aiff"}, {&flac, "roto.flac"}};
    for (const auto& [format, name] : formats) {
        const auto file = place.getChildFile(name);
        tone(*format, file, 16, 20000);
        juce::MemoryBlock good;
        file.loadFileAsData(good);
        for (int round = 0; round < 150; ++round) {
            auto bad = good;
            for (int i = 0; i < 1 + round % 6; ++i) bad[random.nextInt(round % 2 == 0 ? 100 : static_cast<int>(bad.getSize()))] = static_cast<char>(random.nextInt(256));
            if (round % 5 == 0) bad.setSize(static_cast<size_t>(random.nextInt(static_cast<int>(bad.getSize()))));
            file.replaceWithData(bad.getData(), bad.getSize());
            const auto r = loader.decode(file);
            sound = sound && (r.audio != nullptr ? std::isfinite(r.info->autoGain) && (format == &flac || r.audio->frames() <= 20100) : r.error.isNotEmpty());
        }
    }
    check(sound, "cargar: archivos dañados");
}

void testHistory(const juce::File& folder) {
    const auto place = folder.getChildFile("historial-prueba");
    const juce::Time night(2026, 11, 30, 22, 41, 5);
    {
        History history(place);
        const juce::File song(folder.getChildFile("uno.mp3"));
        check(history.sessions().empty() && !place.exists(), "historial: sin canciones no crea nada");
        history.add({night, 1, utf8("Canción\trara"), "Artista", 128.5, "8A", song});
        history.add({night + juce::RelativeTime::minutes(4), 0, "Otra", "", 0.0, "", folder.getChildFile("dos.mp3")});
        check(history.playedNow(song) && !history.playedNow(folder), "historial: sabe lo que ya ha sonado");
    }
    History again(place);
    check(again.sessions().size() == 1 && again.sessions()[0].entries.size() == 2, "historial: se recupera");
    const auto& e = again.sessions()[0].entries[0];
    check(e.time == night && e.deck == 1 && e.title == utf8("Canción rara") && std::abs(e.bpm - 128.5) < 1e-9 && e.file.getFileName() == "uno.mp3", "historial: con todos los datos");
    check(!again.playedNow(e.file), "historial: otra sesión empieza de cero");
    again.add({night + juce::RelativeTime::hours(24), 0, "Tercera", "", 0.0, "", folder.getChildFile("tres.mp3")});
    check(again.sessions().size() == 2 && again.sessions()[0].entries.size() == 1, "historial: la nueva va primero");
}

void testApp(const juce::File& folder, const juce::StringArray& arguments) {
    juce::PropertiesFile::Options options;
    juce::PropertiesFile settings(folder.getChildFile("VYNL.settings"), options);
    settings.setValue("gpu", false);
    settings.setValue("openAudio", false);
    settings.setValue("language", "es");
    theme::Look look;
    theme::apply("acido", look);
    juce::LookAndFeel::setDefaultLookAndFeel(&look);
    const auto snap = [&](MainComponent& app, const char* name) {
        if (arguments.isEmpty()) return;
        const auto file = juce::File(arguments[0]).getChildFile(name);
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(app.createComponentSnapshot(app.getLocalBounds(), true, 1.5f), out);
    };
    {
        MainComponent app(settings, look);
        const auto frames = [&](int count) { // sin ventana nadie pide fotogramas
            for (int i = 0; i < count; ++i) {
                run(20);
                app.refresh();
            }
        };
        frames(40); // primero la biblioteca, que trae BPM y hot cues
        for (int d = 0; d < 2; ++d)
            if (arguments.size() > d + 1) app.loadFile(d, juce::File(arguments[d + 1]));
        if (arguments.size() > 1) frames(200);

        auto* fx = find<FxComponent>(app, {});
        auto* effect = find<Cell>(app, "Efecto 1.1");
        check(fx != nullptr && effect != nullptr && effect->getButtonText() == "Delay", "app: efectos iniciales");
        fx->choose(0, 0, vynl::FxType::transposeStretch);
        check(effect->getButtonText() == "Transpose Stretch" && settings.getValue("fxTypes").startsWith("Transpose Stretch|"), "app: elegir efecto y recordarlo");
        for (const char* title : {"Efecto 1.1", "Efecto 2.2", "Bloquear tono A"}) {
            auto* cell = find<Cell>(app, title);
            cell->setToggleState(true, juce::dontSendNotification);
            cell->onClick();
        }
        check(settings.getBoolValue("keyLock0") && !settings.getBoolValue("keyLock1"), "app: recuerda el bloqueo de tono");
        auto* record = find<Cell>(app, "Grabar");
        record->onClick();
        check(!record->getToggleState(), "app: sin audio no se graba");
        for (int d = 0; d < 2; ++d) { // soltar una canción en cada deck
            auto* deck = dynamic_cast<DeckComponent*>(find<Cell>(app, d == 0 ? "Play A" : "Play B")->getParentComponent());
            const auto lost = folder.getChildFile(d == 0 ? "a.mp3" : "b.mp3");
            const juce::DragAndDropTarget::SourceDetails song("vynl:" + lost.getFullPathName(), &app, {}), other("otra cosa", &app, {});
            check(deck->isInterestedInDragSource(song) && !deck->isInterestedInDragSource(other), "app: el deck acepta canciones y nada más");
            deck->itemDragEnter(song);
            if (d == 0) snap(app, "app-arrastre.png");
            if (arguments.size() < 2) deck->itemDropped(song);
            else deck->itemDragExit(song);
        }
        if (arguments.size() > 1) { // arrastre de verdad, con la ventana fuera de la pantalla
            app.setTopLeftPosition(-20000, -20000);
            app.addToDesktop(juce::ComponentPeer::windowIsTemporary);
            app.setVisible(true);
            frames(5);
            auto* songs = find<juce::ListBox>(app, "Canciones");
            const auto mouse = [&](juce::Point<int> at, int buttons) {
                app.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, at.toFloat(), juce::ModifierKeys(buttons),
                    juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
                run(20);
            };
            const int row = 3, left = juce::ModifierKeys::leftButtonModifier;
            auto at = app.getLocalPoint(songs, juce::Point<int>(200, row * songs->getRowHeight() + 20));
            const auto target = app.getLocalPoint(find<Cell>(app, "Play B"), juce::Point<int>(80, -100));
            const auto name = songs->getListBoxModel()->getNameForRow(row);
            mouse(at, 0);
            mouse(at, left);
            for (int i = 1; i <= 10; ++i) mouse(at + (target - at) * i / 10, left);
            const bool dragging = app.isDragAndDropActive();
            snap(app, "app-soltar.png");
            mouse(target, 0);
            frames(200);
            const auto* loadedB = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play B")->getParentComponent())->track();
            check(dragging && loadedB != nullptr && name.startsWith(loadedB->title), "app: arrastrar una canción al deck B la carga");
            app.removeFromDesktop();
        }
        { // controladora: los mismos mensajes que envía la Hercules
            const auto send = [&](int status, int number, int value) { app.controller().handle(juce::MidiMessage(status, number, value)); };
            const auto near = [](double a, double b) { return std::abs(a - b) < 0.001; };
            send(0xB0, 0x39, 0);
            send(0xB0, 0x34, 127);
            check(near(find<Fader>(app, "Volumen B")->getValue(), 0.0) && near(find<Fader>(app, "Volumen A")->getValue(), 1.0), "hercules: volumen");
            send(0xB3, 0x35, 0); // en otro canal también vale
            check(near(find<Knob>(app, "Agudos A")->getValue(), -1.0), "hercules: EQ");
            send(0xB0, 0x35, 64);
            check(near(find<Knob>(app, "Agudos A")->getValue(), 0.0), "hercules: el centro es el centro");
            send(0xB0, 0x38, 127);
            check(near(find<Fader>(app, "Crossfader")->getValue(), 1.0), "hercules: crossfader");
            const double tempo = find<Fader>(app, "Tempo B")->getValue();
            send(0xB0, 0x33, 1);
            send(0xB0, 0x33, 1);
            send(0xB0, 0x33, 127);
            check(near(find<Fader>(app, "Tempo B")->getValue(), tempo + 0.05), "hercules: pitch");
            const bool phones = find<Cell>(app, "Auriculares B")->getToggleState();
            send(0x90, 0x24, 127);
            send(0x90, 0x24, 0);
            check(find<Cell>(app, "Auriculares B")->getToggleState() != phones, "hercules: auriculares");
            send(0x90, 0x24, 127);
            if (arguments.size() > 1) {
                const auto press = [&](int note) { send(0x90, note, 127); send(0x90, note, 0); };
                auto* list = find<juce::ListBox>(app, "Canciones");
                auto* tree = find<juce::ListBox>(app, "Carpetas");
                press(0x2A);
                const int first = list->getSelectedRow();
                press(0x2A);
                check(list->getSelectedRow() == first + 1, "hercules: la flecha abajo baja");
                press(0x29);
                check(list->getSelectedRow() == first, "hercules: la flecha arriba sube");
                const int all = tree->getListBoxModel()->getNumRows(), songsBefore = list->getListBoxModel()->getNumRows();
                press(0x2C); // a las carpetas
                press(0x2A); // la primera
                check(tree->getSelectedRow() == 1 && list->getListBoxModel()->getNumRows() < songsBefore, "hercules: la carpeta elegida filtra las canciones");
                press(0x2B); // la abre
                check(tree->getListBoxModel()->getNumRows() > all, "hercules: Files abre la carpeta");
                press(0x2A);
                check(tree->getSelectedRow() == 2, "hercules: baja a la subcarpeta");
                snap(app, "hercules-carpetas.png");
                press(0x2B); // a sus canciones
                check(tree->getSelectedRow() == 2 && list->getSelectedRow() == 0, "hercules: y de ahí a sus canciones");
                press(0x2C);
                press(0x2C); // sube
                check(tree->getSelectedRow() == 1, "hercules: Carpeta sube un nivel");
                press(0x2C); // cierra
                check(tree->getListBoxModel()->getNumRows() == all, "hercules: y la cierra");
                press(0x2C);
                check(tree->getSelectedRow() == 0, "hercules: hasta Todas");
                press(0x2B);
                press(0x2A);
                press(0x11);
                frames(200);
                auto* deck = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play A")->getParentComponent());
                auto* songs = find<juce::ListBox>(app, "Canciones");
                check(deck->track() != nullptr && songs->getListBoxModel()->getNameForRow(songs->getSelectedRow()).startsWith(deck->track()->title), "hercules: carga la elegida");
                const double before = deck->state().position;
                for (int i = 0; i < 10; ++i) send(0xB0, 0x30, 1);
                frames(3);
                const double moved = deck->state().position - before;
                check(moved > 2000.0 && moved < 2500.0, "hercules: el jog mueve la canción parada");
            }
        }
        { // pads y modos
            const auto click = [&](const char* title) { find<Cell>(app, title)->onClick(); frames(3); };
            const auto hold = [&](const juce::String& title, bool down) { find<Cell>(app, title)->onHold(down); frames(3); };
            click("Slip A");
            check(find<Cell>(app, "Slip A")->getToggleState(), "pads: slip");
            click("Slip A");
            const bool quantized = find<Cell>(app, "Cuantizar A")->getToggleState();
            click("Cuantizar A");
            check(quantized && !settings.getBoolValue("quantize0", true), "pads: cuantizar viene puesto y se recuerda");
            click("Cuantizar A");
            click("Pads LOOP A");
            check(!find<Cell>(app, "Hot cue 1 A")->isVisible() && find<Cell>(app, "Loop IN A")->isVisible(), "pads: cambian de modo");
            if (arguments.size() > 1) {
                auto* deck = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play A")->getParentComponent());
                hold("Loop 1/2 A", true);
                hold("Loop 1/2 A", false);
                check(deck->loops(0.5), "pads: bucle de medio golpe");
                hold(juce::String::fromUTF8("Loop × 2 A"), true);
                check(deck->loops(1.0) && find<Cell>(app, "Bucle de 1 A")->getToggleState(), "pads: doblar el bucle");
                const double start = deck->state().loopStart;
                hold("Loop Mover + A", true);
                check(deck->loops(1.0) && deck->state().loopStart > start, "pads: mover el bucle");
                snap(app, "pads-loop.png");
                deck->loop(1);
                frames(3);
                check(!deck->state().looping, "pads: el mismo largo lo quita");
                click("Pads SALTO A");
                const double before = deck->state().position;
                hold("Salto +4 A", true);
                const double jumped = deck->state().position - before;
                hold("Salto -4 A", true);
                check(jumped > 0.0 && std::abs(deck->state().position - before) < 0.01, "pads: saltar golpes y volver");
                snap(app, "pads-salto.png");
            }
            if (arguments.size() > 1) {
                auto* deck = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play A")->getParentComponent());
                auto* other = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play B")->getParentComponent());
                for (const char* shorter : {"Bucle de 1/2 A", "Bucle de 1/4 A"}) {
                    auto* cell = find<Cell>(app, shorter);
                    check(cell->isVisible(), "bucles: los cortos están a la vista");
                    click(shorter);
                    check(cell->getToggleState(), "bucles: se ponen");
                }
                find<Cell>(app, utf8("Bucles más cortos A"))->onClick();
                check(find<Cell>(app, "Bucle de 1/8 A")->isVisible(), "bucles: la flecha enseña más cortos");
                deck->loop(1.0 / 32.0);
                frames(3);
                check(deck->loops(1.0 / 32.0) && find<Cell>(app, "Bucle de 1/32 A")->isVisible(), "bucles: el puesto siempre se ve");
                deck->loop(1.0 / 32.0);
                frames(3);

                find<HeaderTap>(app, "Cambiar el tono A")->onClick();
                hold("Clave Tono + A", true);
                hold("Clave Tono + A", true);
                check(deck->keyShift() == 2 && deck->keyNow() == vynl::transpose(deck->track()->key, 2), "tono: sube dos semitonos");
                snap(app, "tono.png");
                hold("Clave Igualar A", true);
                check(vynl::compatible(deck->keyNow(), other->keyNow()), "tono: igualar encaja con el otro deck");
                hold("Clave Original A", true);
                check(deck->keyShift() == 0, "tono: original");

                find<HeaderTap>(app, "Corregir la rejilla A")->onClick();
                const double bpm = deck->track()->bpm;
                hold("Rejilla BPM + A", true);
                hold("Rejilla BPM + A", false);
                check(std::abs(deck->track()->bpm - bpm - 0.01) < 1.0e-6, "rejilla: BPM");
                deck->skip(1.0);
                frames(3);
                hold(juce::String::fromUTF8("Rejilla 1 aquí A"), true);
                hold(juce::String::fromUTF8("Rejilla 1 aquí A"), false);
                const auto saved = GridStore(settings.getFile().getSiblingFile("rejillas.json")).find(deck->track()->file);
                check(saved && std::abs(saved->bpm - deck->track()->bpm) < 1.0e-6, "rejilla: se guarda");
                find<Cell>(app, "Rejilla Mover + A")->onHold(true);
                frames(40);
                hold("Rejilla Mover + A", false);
                const auto moved = GridStore(settings.getFile().getSiblingFile("rejillas.json")).find(deck->track()->file);
                check(moved->firstMs > saved->firstMs + 3.0, "rejilla: mantener repite");
                snap(app, "rejilla.png");
                hold("Rejilla Original A", true);
                check(deck->track()->bpm == bpm && !GridStore(settings.getFile().getSiblingFile("rejillas.json")).find(deck->track()->file), "rejilla: volver a la original");
            }
            click("Pads ROLL A");
            app.setSize(1000, 600);
            frames(2);
            snap(app, "pads-1000.png");
            app.setSize(1280, 800);
            click("Pads CUES A");
        }
        { // zoom de la onda
            auto* a = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play A")->getParentComponent());
            auto* b = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play B")->getParentComponent());
            auto* out = find<Cell>(app, utf8("Ver más canción B"));
            auto* in = find<Cell>(app, utf8("Ver más de cerca A"));
            const double usual = a->zoomLevel();
            out->onClick();
            check(a->zoomLevel() == 2.0 * usual && b->zoomLevel() == 2.0 * usual, "zoom: los dos decks a la vez");
            if (arguments.size() > 1) for (auto* deck : {a, b}) deck->skip(40.0);
            for (int i = 0; i < 10; ++i) out->onClick();
            frames(4);
            check(a->zoomLevel() == WaveformView::kMaxZoom && !out->isEnabled(), "zoom: tope al alejar");
            snap(app, "zoom-lejos.png");
            for (int i = 0; i < 12; ++i) in->onClick();
            frames(4);
            check(a->zoomLevel() == WaveformView::kMinZoom && !in->isEnabled(), "zoom: tope al acercar");
            snap(app, "zoom-cerca.png");
            app.keyPressed(juce::KeyPress('-', {}, '-'));
            app.keyPressed(juce::KeyPress('-', {}, '-'));
            check(a->zoomLevel() == usual && settings.getDoubleValue("waveZoom") == usual, "zoom: teclas, y se recuerda");
        }
        { // ajustes
            const auto send = [&](int status, int number, int value) { app.controller().handle(juce::MidiMessage(status, number, value)); };
            find<Cell>(app, "Abrir ajustes")->onClick();
            auto& panel = app.settingsPanel();
            check(panel.isVisible(), "ajustes: se abren");
            send(0xB0, 0x3B, 100);
            send(0x90, 0x2D, 127);
            send(0x90, 0x2D, 0);
            check(panel.diagram().selected() == 0x2D, "ajustes: pulsar un botón lo elige en el diagrama");
            send(0x90, 0x2D, 127);
            send(0x90, 0x2D, 0);
            frames(2);
            snap(app, "ajustes-controladora.png");
            { // el reparto se guarda y se recupera
                ControllerMap map(settings);
                map.set(0x2D, 0, {Command::fx11, 0});
                map.set(0x35, 0, {Command::filter, 1});
                map.setFeel(Feel::jogMix, 0.4);
                ControllerMap again(settings);
                check(again.at(0x2D, 0) == Binding{Command::fx11, 0} && again.at(0x35, 0) == Binding{Command::filter, 1}
                          && std::abs(again.feel(Feel::jogMix) - 0.4) < 1e-6 && again.changed(0x2D) && !again.changed(0x2E), "ajustes: el reparto se recuerda");
                again.set(0x2D, 0, {Command::jogScratch, 0});
                check(!again.changed(0x2D), "ajustes: volver a lo inicial no cuenta como cambio");
                again.reset();
                check(ControllerMap(settings).at(0x35, 0) == Binding{Command::high, 0}, "ajustes: restaurar");
            }
            for (const auto& control : ControllerDiagram::controls())
                for (const auto& other : ControllerDiagram::controls())
                    if (&control != &other && control.area.intersects(other.area)) check(false, ("ajustes: se pisan " + control.name + " y " + other.name).toRawUTF8());
            find<Cell>(app, "Mezcla")->onClick();
            find<Cell>(app, "Tempo hasta 16 %")->onClick();
            check(find<Fader>(app, "Tempo A")->getMaximum() == 16.0 && settings.getDoubleValue("tempoRange") == 16.0, "ajustes: recorrido del tempo");
            snap(app, "ajustes-mezcla.png");
            find<Cell>(app, "Biblioteca")->onClick();
            snap(app, "ajustes-biblioteca.png");
            find<Cell>(app, "Aspecto")->onClick();
            snap(app, "ajustes-aspecto.png");
            find<Cell>(app, "Tempo hasta 10 %")->onClick();
            if (arguments.size() > 1) app.loadFile(0, juce::File(arguments[2]));
            frames(150);
            for (const char* style : {"Por banda", "Espectro", "Del deck"}) {
                find<Cell>(app, juce::String("Onda: ") + style)->onClick();
                panel.setVisible(false);
                if (arguments.size() > 1) for (int d = 0; d < 2; ++d)
                    dynamic_cast<DeckComponent*>(find<Cell>(app, d == 0 ? "Play A" : "Play B")->getParentComponent())->skip(40.0);
                frames(8);
                if (juce::String(style) != "Del deck") snap(app, juce::String(style) == "Espectro" ? "onda-espectro.png" : "onda-bandas.png");
                panel.setVisible(true);
            }
            check(settings.getIntValue("waveColours", -1) == 0, "ajustes: colores de la onda");
            find<Cell>(app, "Sonido")->onClick();
            frames(2);
            snap(app, "ajustes-sonido.png");
            find<Cell>(app, "Controladora")->onClick();
            app.setSize(1000, 600);
            frames(2);
            snap(app, "ajustes-1000.png");
            app.setSize(1280, 800);
            find<Cell>(app, "Cerrar ajustes")->onClick();
            check(!panel.isVisible(), "ajustes: se cierran");
        }
        { // distribuciones
            const char* names[] = {"Vista: Clásica", "Vista: Ondas paralelas", "Vista: Con controladora", "Vista: Buscar música"};
            const char* files[] = {"vista-clasica", "vista-paralela", "vista-controladora", "vista-musica"};
            for (int v = 3; v >= 0; --v) {
                find<ViewButton>(app, utf8(names[v]))->onClick();
                for (const auto [w, h] : {std::pair(1280, 800), std::pair(1000, 600)}) {
                    app.setSize(w, h);
                    frames(4);
                    snap(app, (juce::String(files[v]) + (w == 1000 ? "-1000.png" : ".png")).toRawUTF8());
                    auto* list = find<juce::ListBox>(app, "Canciones");
                    check(list->getHeight() >= 90 && app.getLocalBounds().contains(app.getLocalArea(list, list->getLocalBounds())), names[v]);
                }
                auto* a = find<WaveformView>(app, "Onda A");
                auto* b = find<WaveformView>(app, "Onda B");
                if (v == 1 || v == 2) check(a != nullptr && b != nullptr && a->getScreenX() == b->getScreenX() && a->getWidth() == b->getWidth(), "vistas: las ondas quedan alineadas");
                if (v == 3) check(a == nullptr && b == nullptr, "vistas: sin ondas");
                app.setSize(1280, 800);
            }
            check(find<WaveformView>(app, "Onda A") != nullptr && settings.getIntValue("view", -1) == 0, "vistas: se vuelve a la clásica y se recuerda");
        }
        { // efectos en pantallas bajas: la fila no cabe y se abren con un botón
            auto* open = find<Cell>(app, "Abrir los efectos");
            auto* row = find<FxComponent>(app, {});
            auto* list = find<juce::ListBox>(app, "Canciones");
            auto* play = find<Cell>(app, "Play A");
            const auto inside = [&](juce::Component& c) { return app.getLocalBounds().contains(app.getLocalArea(&c, c.getLocalBounds())); };
            const auto press = [&] {
                open->setToggleState(!open->getToggleState(), juce::dontSendNotification);
                open->onClick();
                frames(2);
            };
            const auto resize = [&](int w, int h) { app.setSize(w, h); frames(2); };
            const auto area = [&](juce::Component* c) { return app.getLocalArea(c, c->getLocalBounds()); };
            find<Cell>(app, "Efecto 1.1")->setToggleState(true, juce::sendNotificationSync);
            for (const auto [w, h] : {std::pair(1280, 800), std::pair(1280, 720)}) {
                resize(w, h);
                check(row->isVisible() && row->getY() == 53 && !open->isVisible(), "efectos: desde 720 de alto, la fila de siempre");
            }
            const std::pair<const char*, int> sizes[] = {{"Compacto", 28}, {"Mediano", 28}, {"Táctil", 44}};
            for (const auto& [size, smallest] : sizes) {
                find<Cell>(app, utf8("Tamaño de los controles: ") + utf8(size))->onClick();
                for (const auto [w, h] : {std::pair(1280, 719), std::pair(1280, 700), std::pair(1024, 600), std::pair(1000, 600)}) {
                    resize(w, h);
                    const auto name = "fx-" + utf8(size).toLowerCase().replaceCharacter(utf8("á")[0], 'a') + "-" + juce::String(w) + "x" + juce::String(h);
                    check(!row->isVisible() && open->isVisible() && inside(*open) && open->getWidth() >= 44 && open->getHeight() >= 44, "efectos: en una pantalla baja queda el botón");
                    if (h != 719) snap(app, (name + "-cerrado.png").toRawUTF8());
                    const auto before = area(play), songs = area(list);
                    press();
                    if (h != 719) snap(app, (name + "-abierto.png").toRawUTF8());
                    check(row->isVisible() && inside(*row) && area(play) == before, "efectos: se abren sin mover los decks");
                    check(area(list).getY() >= area(row).getBottom() && area(list).getBottom() == songs.getBottom() && list->getHeight() >= list->getRowHeight(), "efectos: la lista sigue debajo");
                    bool reachable = true;
                    for (auto* c : row->getChildren()) {
                        reachable = reachable && inside(*c) && c->getWidth() >= smallest && c->getHeight() >= 42;
                        if (smallest == 44) reachable = reachable && c->getHeight() >= 44;
                        for (auto* other : row->getChildren()) reachable = reachable && (c == other || !c->getBounds().intersects(other->getBounds()));
                    }
                    check(reachable, "efectos: todos los mandos caben y se pueden tocar");
                    press();
                    check(!row->isVisible() && area(list) == songs, "efectos: y se cierran");
                }
            }
            press();
            find<ViewButton>(app, utf8("Vista: Ondas paralelas"))->onClick();
            frames(2);
            check(row->isVisible() && inside(*row) && list->getHeight() >= list->getRowHeight(), "efectos: también con las ondas paralelas");
            snap(app, "fx-tactil-paralela-1000x600-abierto.png");
            find<ViewButton>(app, utf8("Vista: Con controladora"))->onClick();
            check(!row->isVisible() && !open->isVisible(), "efectos: con la controladora no hacen falta");
            find<ViewButton>(app, utf8("Vista: Clásica"))->onClick();
            find<Cell>(app, utf8("Efectos a la vista: No"))->onClick();
            check(!row->isVisible() && !open->isVisible(), "efectos: si se quitan en Ajustes, tampoco sale el botón");
            find<Cell>(app, utf8("Efectos a la vista: Sí"))->onClick();
            press();
            find<Cell>(app, "Abrir ajustes")->onClick();
            press();
            check(row->isVisible() && !app.settingsPanel().isVisible(), "efectos: al abrirlos se cierran los ajustes, que los tapan");
            resize(1280, 800);
            check(row->isVisible() && row->getY() == 53 && !open->isVisible(), "efectos: al crecer la ventana vuelve la fila");
            resize(1280, 700);
            press();
            find<Cell>(app, utf8("Tamaño de los controles: Compacto"))->onClick();
            resize(1280, 800);
        }
        { // tamaños e idioma
            auto* play = find<Cell>(app, "Play A");
            const int before = play->getHeight();
            find<Cell>(app, utf8("Tamaño de los controles: Táctil"))->onClick();
            frames(4);
            check(play->getHeight() >= 44 && before < 36, "ajustes: controles para los dedos");
            snap(app, "tactil.png");
            app.setSize(1000, 600);
            frames(4);
            snap(app, "tactil-1000.png");
            app.setSize(1280, 800);
            find<Cell>(app, utf8("Tamaño de los controles: Compacto"))->onClick();
            std::map<juce::Component*, juce::String> texts;
            std::function<void(juce::Component&, const std::function<void(juce::Component&)>&)> each = [&](juce::Component& c, const std::function<void(juce::Component&)>& act) {
                for (auto* child : c.getChildren()) { act(*child); each(*child, act); }
            };
            const auto textOf = [](juce::Component& c) {
                auto* button = dynamic_cast<juce::Button*>(&c);
                auto* knob = dynamic_cast<Knob*>(&c);
                return c.getTitle() + "|" + (button != nullptr ? button->getButtonText() : knob != nullptr ? knob->label() : juce::String());
            };
            each(app, [&](juce::Component& c) { texts[&c] = textOf(c); });
            find<Cell>(app, "Idioma: English")->onClick();
            frames(4);
            check(find<Cell>(app, "Open settings") != nullptr && find<Cell>(app, "Key lock A") != nullptr, "idioma: pasa al inglés sin reiniciar");
            each(app, [&](juce::Component& c) {
                const auto text = textOf(c);
                if (dynamic_cast<juce::TextEditor*>(&c) == nullptr && !text.contains(utf8("Español")) && text != tr(text) ) check(false, ("idioma: sin traducir " + text).toRawUTF8());
                if (text.containsAnyOf(utf8("áéíóúñ¿")) && !text.contains(utf8("Español"))) check(false, ("idioma: queda en español " + text).toRawUTF8());
            });
            snap(app, "ingles.png");
            find<Cell>(app, "Open settings")->onClick();
            for (const char* page : {"Appearance", "Mixing", "Library", "Controller"}) {
                find<Cell>(app, page)->onClick();
                snap(app, ("ingles-" + juce::String(page).toLowerCase() + ".png").toRawUTF8());
            }
            find<Cell>(app, "Close settings")->onClick();
            find<Cell>(app, "Language: English")->onClick(); // tocar el puesto no hace nada
            Cell* spanish = nullptr;
            each(app, [&](juce::Component& c) { if (auto* cell = dynamic_cast<Cell*>(&c); cell != nullptr && cell->getButtonText() == utf8("Español")) spanish = cell; });
            spanish->onClick();
            int changed = 0;
            each(app, [&](juce::Component& c) {
                if (const auto it = texts.find(&c); it != texts.end() && it->second != textOf(c)) {
                    ++changed;
                    std::cout << "    " << it->second << " -> " << textOf(c) << std::endl;
                }
            });
            check(changed == 0, "idioma: al volver al español todo queda como estaba");
        }
        { // enganche suave de los mandos
            const auto send = [&](int value) { app.controller().handle(juce::MidiMessage(0xB0, 0x34, value)); };
            auto* volume = find<Fader>(app, "Volumen A");
            send(127);
            volume->setValue(0.2, juce::sendNotificationSync); // con el ratón
            send(120);
            check(std::abs(volume->getValue() - 0.2) < 1e-9, "mandos: no salta");
            send(10);
            check(volume->getValue() < 0.1, "mandos: al pasar por el sitio se engancha");
            send(127);
            check(volume->getValue() > 0.99, "mandos: y ya lo sigue");
        }
        auto* folders = find<juce::ListBox>(app, "Carpetas");
        check(folders != nullptr && folders->isVisible(), "app: hay carpetas");
        if (arguments.size() > 1) {
            auto* model = folders->getListBoxModel();
            for (int row = 0; row < model->getNumRows(); ++row)
                if (model->getNameForRow(row) == "Techno") {
                    const juce::MouseEvent click(juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, folders, folders, {}, {}, {}, 1, false);
                    model->listBoxItemClicked(row, click);
                    break;
                }
            frames(5);
            snap(app, "app-carpetas.png");
            model->listBoxItemClicked(0, juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, folders, folders, {}, {}, {}, 1, false));
        }
        auto* search = find<juce::TextEditor>(app, "Buscar");
        search->setText("remix");
        frames(5);
        snap(app, "app.png");
        auto* fields = find<Cell>(app, "Buscar solo en el artista");
        fields->onClick();
        app.setSize(1000, 600);
        frames(5);
        if (auto* open = find<Cell>(app, "Abrir los efectos"); !open->getToggleState()) {
            open->setToggleState(true, juce::dontSendNotification);
            open->onClick();
        }
        for (const char* title : {"Efecto 2.3", "Grabar", "Bloquear tono B", "Buscar solo en el artista"}) {
            auto* c = find<Cell>(app, title);
            check(app.getLocalBounds().contains(app.getLocalArea(c, c->getLocalBounds())) && c->getWidth() >= 28, title);
        }
        snap(app, "app-1000.png");
    }
    {
        MainComponent again(settings, look);
        check(find<Cell>(again, "Efecto 1.1")->getButtonText() == "Transpose Stretch" && find<Cell>(again, "Bloquear tono A")->getToggleState(),
              "app: al volver a abrir, todo sigue");
        check(!find<Cell>(again, "Efecto 1.1")->getToggleState(), "app: los efectos arrancan apagados");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

// Solo a mano (variable VYNL_PRUEBA_AUDIO): usa la salida de audio de verdad, casi en silencio.
void testAudio(const juce::File& folder, const juce::StringArray& arguments) {
    juce::PropertiesFile settings(folder.getChildFile("Audio.settings"), juce::PropertiesFile::Options());
    settings.setValue("gpu", false);
    settings.setValue("recordings", folder.getChildFile("rec").getFullPathName());
    settings.setValue("historySeconds", 1.0);
    settings.setValue("language", "es");
    theme::Look look;
    theme::apply("acido", look);
    juce::LookAndFeel::setDefaultLookAndFeel(&look);
    {
        MainComponent app(settings, look);
        const auto frames = [&](int count) { for (int i = 0; i < count; ++i) { run(20); app.refresh(); } };
        find<Knob>(app, juce::String::fromUTF8("Máster"))->setValue(0.004);
        frames(150);
        for (int d = 0; d < 2; ++d) app.loadFile(d, juce::File(arguments[d + 1]));
        frames(200);
        const auto press = [&](const char* title) {
            auto* c = find<Cell>(app, title);
            if (c->getClickingTogglesState()) c->setToggleState(!c->getToggleState(), juce::dontSendNotification);
            c->onClick();
        };
        for (const char* title : {"Bloquear tono A", "Bloquear tono B", "Efecto 1.1", "Efecto 1.2", "Efecto 2.3"}) press(title);
        find<Fader>(app, "Tempo A")->setValue(4.0, juce::sendNotificationSync);
        press("Play A");
        frames(20);
        press("Sync B");
        press("Play B");
        { // TAP: tocando mal a propósito, la rejilla acaba donde la de Traktor
            auto* deck = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play B")->getParentComponent());
            const double wanted = deck->track()->bpm;
            deck->skip(60.0);
            frames(10);
            find<HeaderTap>(app, "Corregir la rejilla B")->onClick();
            const double start = juce::Time::getMillisecondCounterHiRes(), beat = 60000.0 / deck->bpmNow() * 1.004;
            for (int i = 0; i < 12; ++i) {
                while (juce::Time::getMillisecondCounterHiRes() < start + i * beat + (i % 3) * 12.0) { run(1); app.refresh(); }
                find<Cell>(app, "Rejilla TAP B")->onHold(true);
                find<Cell>(app, "Rejilla TAP B")->onHold(false);
            }
            std::cout << "  TAP: " << deck->track()->bpm << ", Traktor: " << wanted << std::endl;
            check(std::abs(deck->track()->bpm - wanted) < 0.05, "audio: TAP afina con los golpes");
            find<Cell>(app, "Rejilla Original B")->onHold(true);
            find<Cell>(app, "Pads CUES B")->onClick();
        }
        { // historial
            const History history(settings.getFile().getSiblingFile("historial"));
            check(!history.sessions().empty() && !history.sessions().front().entries.front().title.isEmpty(), "audio: el historial apunta lo que suena");
            auto* folders = find<juce::ListBox>(app, "Carpetas")->getListBoxModel();
            check(folders->getNameForRow(1) == "Historial", "audio: el historial sale en la biblioteca");
        }
        { // scratch con los mensajes de la Hercules
            auto* deck = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play A")->getParentComponent());
            const auto send = [&](int status, int number, int value) { app.controller().handle(juce::MidiMessage(status, number, value)); };
            frames(25);
            send(0x90, 0x2D, 127);
            send(0x90, 0x2D, 0);
            const double before = deck->state().position;
            for (int i = 0; i < 40; ++i) { send(0xB0, 0x30, 127); send(0xB0, 0x30, 127); frames(1); }
            check(deck->state().scratching && deck->state().position < before - 20000.0, "audio: el jog hace scratch hacia atrás");
            frames(15);
            const double released = deck->state().position;
            frames(15);
            check(!deck->state().scratching && deck->state().playing && deck->state().position > released + 5000.0, "audio: al soltarlo sigue sonando");
            send(0x90, 0x2D, 127);
            send(0x90, 0x2D, 0);
        }
        auto* record = find<Cell>(app, "Grabar");
        record->onClick();
        check(record->getToggleState(), "audio: empieza a grabar");
        frames(300);
        std::cout << "  boton: " << record->getButtonText() << std::endl;
        record->onClick();
        const auto files = folder.getChildFile("rec").findChildFiles(juce::File::findFiles, false, "*.wav");
        juce::WavAudioFormat wav;
        const std::unique_ptr<juce::AudioFormatReader> reader(files.isEmpty() ? nullptr : wav.createReaderFor(files[0].createInputStream().release(), true));
        check(reader != nullptr && reader->lengthInSamples > 3 * reader->sampleRate, "audio: hay grabación");
        if (reader != nullptr) {
            juce::AudioBuffer<float> all(2, static_cast<int>(reader->lengthInSamples));
            reader->read(&all, 0, all.getNumSamples(), 0, true, true);
            const float peak = all.getMagnitude(0, all.getNumSamples());
            std::cout << "  " << all.getNumSamples() / reader->sampleRate << " s, pico " << peak << std::endl;
            check(peak > 0.0003f && peak < 0.02f, "audio: se graba lo que suena");
        }
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

// Solo a mano: VYNL_PRUEBA_STEMS=carpeta con el separador. Tarda varios minutos.
void testStems(const juce::File& folder, const juce::StringArray& arguments, const juce::String& tools) {
    juce::PropertiesFile settings(folder.getChildFile("Stems.settings"), juce::PropertiesFile::Options());
    settings.setValue("gpu", false);
    settings.setValue("openAudio", false);
    settings.setValue("stemsFolder", tools);
    settings.setValue("language", "es");
    settings.setValue("stemsCache", folder.getChildFile("stems").getFullPathName());
    theme::Look look;
    theme::apply("acido", look);
    juce::LookAndFeel::setDefaultLookAndFeel(&look);
    const juce::File song(arguments[2]);
    const auto snap = [&](MainComponent& app, const char* name) {
        const auto file = juce::File(arguments[0]).getChildFile(name);
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(app.createComponentSnapshot(app.getLocalBounds(), true, 1.5f), out);
    };
    for (const bool again : {false, true}) {
        MainComponent app(settings, look);
        const auto frames = [&](int count) { for (int i = 0; i < count; ++i) { run(20); app.refresh(); } };
        frames(60);
        app.loadFile(0, song);
        frames(200);
        auto* button = find<Cell>(app, "Stems A");
        auto* vocals = find<StemCell>(app, "VOZ A");
        find<Cell>(app, "Pads STEMS A")->onClick();
        const auto start = juce::Time::getMillisecondCounter();
        if (!again) {
            button->onClick();
            for (int i = 0; i < 600 && !button->getButtonText().contains(", faltan"); ++i) frames(5);
            std::cout << "  " << button->getButtonText() << std::endl;
            snap(app, "stems-separando.png");
            for (int i = 0; i < 9000 && !vocals->isVisible() && button->getButtonText() != "Separar stems"; ++i) frames(5);
            std::cout << "  separar: " << (juce::Time::getMillisecondCounter() - start) / 1000 << " s" << std::endl;
        } else {
            for (int i = 0; i < 200 && !vocals->isVisible(); ++i) frames(5);
        }
        check(vocals->isVisible(), again ? "stems: la segunda vez salen solos" : "stems: separa la canción");
        vocals->setValue(0.0, juce::sendNotificationSync);
        find<StemCell>(app, "BAJO A")->setValue(0.4, juce::sendNotificationSync);
        frames(3);
        snap(app, "stems.png");
        if (!again) continue;
        auto* deck = dynamic_cast<DeckComponent*>(find<Cell>(app, "Play A")->getParentComponent());
        deck->skip(40.0);
        for (const char* stem : {"BATERÍA A", "BAJO A"}) find<StemCell>(app, utf8(stem))->setValue(1.0, juce::sendNotificationSync);
        frames(4);
        snap(app, "stems-onda-antes.png");
        find<StemCell>(app, utf8("BATERÍA A"))->setValue(0.0, juce::sendNotificationSync);
        frames(4);
        snap(app, "stems-onda-sin-bateria.png");
        { // pasar un stem de un deck al otro
            app.loadFile(1, song);
            auto* mine = find<StemCell>(app, "BAJO A");
            auto* theirs = find<StemCell>(app, "BAJO B");
            find<Cell>(app, "Pads STEMS B")->onClick();
            for (int i = 0; i < 300 && !theirs->isVisible(); ++i) frames(5);
            auto* pass = find<Cell>(app, "Pasar al otro deck: BAJO A");
            theirs->setValue(0.0, juce::sendNotificationSync);
            pass->onClick();
            check(mine->getValue() == 0.0 && theirs->getValue() == 1.0, "stems: el bajo pasa al otro deck");
            frames(3);
            snap(app, "stems-pasar.png");
            pass->onClick();
            check(mine->getValue() == 1.0 && theirs->getValue() == 0.0, "stems: y vuelve");
        }
        // Preparar varias: la que ya está no se repite, y se puede parar a medias.
        auto* search = find<juce::TextEditor>(app, "Buscar");
        auto* prepare = [&] {
            std::function<Cell*(juce::Component&)> look2 = [&](juce::Component& c) -> Cell* {
                for (auto* child : c.getChildren()) {
                    if (auto* cell = dynamic_cast<Cell*>(child); cell != nullptr && cell->getButtonText() == "Preparar stems") return cell;
                    if (auto* inside = look2(*child)) return inside;
                }
                return nullptr;
            };
            return look2(app);
        }();
        check(prepare != nullptr && prepare->isVisible(), "stems: botón de preparar");
        prepare->onClick();
        check(prepare->getButtonText() == "Preparar stems", "stems: con toda la biblioteca avisa y no empieza");
        search->setText(deck->track()->title + " " + deck->track()->artist);
        frames(10);
        snap(app, "stems-lista.png");
        prepare->onClick();
        check(prepare->getButtonText() == "Preparar stems", "stems: la ya separada no se repite");
        search->setText("Diafonie");
        frames(10);
        prepare->onClick();
        check(prepare->getButtonText() == "Parar 1/1", "stems: prepara lo que se ve en la lista");
        frames(400);
        snap(app, "stems-preparando.png");
        app.setSize(1000, 600);
        frames(4);
        snap(app, "stems-1000.png");
        app.setSize(1280, 800);
        prepare->onClick();
        frames(50);
        check(prepare->getButtonText() == "Preparar stems" && folder.getChildFile("stems").getNumberOfChildFiles(juce::File::findFiles) == 1, "stems: parar no deja restos");
    }
    // Qué lleva cada stem: nivel total y parte por debajo de 200 Hz.
    TrackLoader loader;
    const auto loaded = loader.decode(song);
    StemService service(tools, folder.getChildFile("stems"));
    auto request = std::make_shared<StemService::Request>();
    std::unique_ptr<vynl::Stems> stems;
    bool done = false;
    request->onDone = [&](StemService::Result r, const juce::String&) { stems = std::move(r.stems); done = true; };
    service.request(song, loaded.audio->frames(), request);
    for (int i = 0; i < 1000 && !done; ++i) run(20);
    check(stems != nullptr, "stems: se leen");
    if (stems == nullptr) return;
    const auto report = [&](const char* name, auto&& at) {
        double total = 0.0, low = 0.0, state = 0.0, state2 = 0.0;
        const double k = 1.0 - std::exp(-2.0 * 3.14159265 * 200.0 / loaded.audio->sampleRate);
        for (std::int64_t i = 0; i < loaded.audio->frames(); ++i) {
            const double x = at(static_cast<size_t>(i));
            state += k * (x - state);
            state2 += k * (state - state2);
            total += x * x;
            low += state2 * state2;
        }
        std::cout << "  " << name << ": " << juce::String(10.0 * std::log10(total / static_cast<double>(loaded.audio->frames()) + 1e-12), 1)
                  << " dB, graves " << juce::roundToInt(100.0 * low / (total + 1e-12)) << " %" << std::endl;
    };
    const auto stem = [&](size_t s) { return [&, s](size_t i) { return static_cast<double>(stems->data[s][2 * i]) * vynl::Stems::kScale; }; };
    report("mezcla  ", [&](size_t i) { return static_cast<double>(loaded.audio->left[i]); });
    report("bateria ", stem(0));
    report("bajo    ", stem(1));
    report("voz     ", stem(2));
    report("melodia ", [&](size_t i) { return static_cast<double>(loaded.audio->left[i]) - stem(0)(i) - stem(1)(i) - stem(2)(i); });
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
}

int main(int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI gui;
    juce::StringArray arguments;
    for (int i = 1; i < argc; ++i) arguments.add(juce::String::fromUTF8(argv[i]));
    const juce::TemporaryFile temporary("vynl");
    const auto folder = temporary.getFile();
    folder.createDirectory();
    testRecorder(folder);
    testLoader(folder);
    testHistory(folder);
    testApp(folder, arguments);
    if (arguments.size() > 2 && juce::SystemStats::getEnvironmentVariable("VYNL_PRUEBA_AUDIO", {}).isNotEmpty()) testAudio(folder, arguments);
    if (const auto tools = juce::SystemStats::getEnvironmentVariable("VYNL_PRUEBA_STEMS", {}); arguments.size() > 2 && tools.isNotEmpty()) testStems(folder, arguments, tools);
    folder.deleteRecursively();
    return failures == 0 ? 0 : 1;
}
