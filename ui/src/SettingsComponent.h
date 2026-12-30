#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ControllerDiagram.h"

// Ajustes, a pantalla completa bajo la barra superior. La música sigue sonando.
class SettingsComponent : public juce::Component {
public:
    SettingsComponent(juce::PropertiesFile& settings, juce::AudioDeviceManager& devices, ControllerMap& map);

    std::function<void()> onClose, onTestLights;
    std::function<void(double)> onTempoRange, onBrake;
    std::function<void(bool)> onAutoGain;
    std::function<void(theme::WaveStyle)> onWaveStyle;
    std::function<void(const juce::File&)> onMusicFolder;

    void open(); // el dispositivo de audio solo se consulta mientras se ve
    void close();
    enum Page { controller, sound, general };
    void show(Page page);
    ControllerDiagram& diagram() { return diagram_; }
    void setConnected(bool on) { connected_ = on; repaint(); }

    static juce::File musicFolder(const juce::PropertiesFile& settings);
    static juce::File recordingsFolder(const juce::PropertiesFile& settings);
    static double brake(const juce::PropertiesFile& settings); // en segundos
    static bool autoGain(const juce::PropertiesFile& settings) { return settings.getBoolValue("autoGain", true); }
    static theme::WaveStyle waveStyle(const juce::PropertiesFile& settings);
    static double tempoRange(const juce::PropertiesFile& settings);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void updateChoice();
    void chooseCommand(int layer);
    void updateFeels();
    void updateGeneral();
    void pickFolder(const char* key, const juce::File& now, std::function<void(const juce::File&)> then);

    juce::PropertiesFile& settings_;
    juce::AudioDeviceManager& devices_;
    ControllerMap& map_;
    Page page_ = controller;

    std::array<Cell, 3> tabs_;
    Cell close_{"Volver"};
    ControllerDiagram diagram_;
    std::array<Cell, 2> choices_; // función normal y con Automix
    std::array<std::unique_ptr<Fader>, kFeels> feels_;
    Cell lights_{"Probar luces"}, reset_;
    bool confirmReset_ = false, connected_ = false;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> audio_;
    std::array<Cell, 3> waves_;
    std::array<Cell, 4> ranges_, brakes_;
    Cell autoGain_, music_, recordings_, gpu_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> side_, title_;
    std::array<juce::Rectangle<int>, 2> choiceLabels_;
    std::array<juce::Rectangle<int>, kFeels> feelLabels_;
    std::array<juce::Rectangle<int>, 7> generalLabels_;
};
