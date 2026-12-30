// La aplicación entera sin abrir ventana ni salida de audio. Con una carpeta como argumento
// guarda capturas; con canciones detrás, las carga en A y B.
#include "../src/MainComponent.h"

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::cout << (ok ? "  bien   " : "  FALLA  ") << what << std::endl;
    failures += !ok;
}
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

void testApp(const juce::File& folder, const juce::StringArray& arguments) {
    juce::PropertiesFile::Options options;
    juce::PropertiesFile settings(folder.getChildFile("VYNL.settings"), options);
    settings.setValue("gpu", false);
    settings.setValue("openAudio", false);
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
}

int main(int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI gui;
    juce::StringArray arguments;
    for (int i = 1; i < argc; ++i) arguments.add(juce::String::fromUTF8(argv[i]));
    const juce::TemporaryFile temporary("vynl");
    const auto folder = temporary.getFile();
    folder.createDirectory();
    testRecorder(folder);
    testApp(folder, arguments);
    if (arguments.size() > 2 && juce::SystemStats::getEnvironmentVariable("VYNL_PRUEBA_AUDIO", {}).isNotEmpty()) testAudio(folder, arguments);
    folder.deleteRecursively();
    return failures == 0 ? 0 : 1;
}
