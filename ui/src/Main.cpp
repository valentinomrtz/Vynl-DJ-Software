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

        look_.setColour(juce::TextButton::buttonColourId, theme::control);
        look_.setColour(juce::TextButton::textColourOffId, theme::text);
        look_.setColour(juce::Label::textColourId, theme::text);
        look_.setColour(juce::Slider::thumbColourId, theme::text);
        look_.setColour(juce::Slider::trackColourId, theme::wave);
        look_.setColour(juce::Slider::backgroundColourId, theme::control);
        juce::LookAndFeel::setDefaultLookAndFeel(&look_);

        window_ = std::make_unique<Window>(*settings_);
        // "VYNL.exe archivo.mp3" lo deja cargado, sin reproducir.
        const auto arguments = getCommandLineParameterArray();
        if (!arguments.isEmpty())
            window_->content().loadFile(juce::File::getCurrentWorkingDirectory().getChildFile(arguments[0].unquoted()));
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
        explicit Window(juce::PropertiesFile& settings)
            : DocumentWindow("VYNL", theme::background, allButtons) {
            setUsingNativeTitleBar(true);
            setContentOwned(new MainComponent(settings), true);
            setResizable(true, true);
            setResizeLimits(900, 520, 4000, 3000);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        MainComponent& content() { return *static_cast<MainComponent*>(getContentComponent()); }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    juce::LookAndFeel_V4 look_;
    std::unique_ptr<juce::PropertiesFile> settings_;
    std::unique_ptr<Window> window_;
};

START_JUCE_APPLICATION(VynlApplication)
