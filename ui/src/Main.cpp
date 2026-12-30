#include "MainComponent.h"
#include "Theme.h"

class VynlApplication : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String&) override {
        juce::PropertiesFile::Options options;
        options.applicationName = "VYNL";
        options.folderName = "VYNL";
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        settings_ = std::make_unique<juce::PropertiesFile>(options);

        // Textos de los paneles que trae JUCE.
        juce::LocalisedStrings::setCurrentMappings(new juce::LocalisedStrings(juce::String::fromUTF8(R"es(language: Spanish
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
"(no audio output channels found)" = "(sin canales de salida)"
)es"), false));
        theme::apply(settings_->getValue("colourProfile"), look_);
        juce::LookAndFeel::setDefaultLookAndFeel(&look_);

        window_ = std::make_unique<Window>(*settings_, look_);
        // "VYNL.exe archivo.mp3" lo deja cargado, sin reproducir.
        const auto arguments = getCommandLineParameterArray();
        if (!arguments.isEmpty())
            window_->content().loadFile(0, juce::File::getCurrentWorkingDirectory().getChildFile(arguments[0].unquoted()));
    }

    void shutdown() override {
        window_.reset();
        settings_.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }

    void systemRequestedQuit() override { quit(); }

private:
    class Window : public juce::DocumentWindow {
    public:
        explicit Window(juce::PropertiesFile& settings, theme::Look& look)
            : DocumentWindow("VYNL", theme::background, allButtons) {
            setUsingNativeTitleBar(true);
            setContentOwned(new MainComponent(settings, look), true);
            setResizable(true, true);
            setResizeLimits(1000, 600, 4000, 3000);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        MainComponent& content() { return *static_cast<MainComponent*>(getContentComponent()); }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    theme::Look look_;
    std::unique_ptr<juce::PropertiesFile> settings_;
    std::unique_ptr<Window> window_;
};

START_JUCE_APPLICATION(VynlApplication)
