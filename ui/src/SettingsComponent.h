#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ControllerDiagram.h"

// Ajustes, a pantalla completa bajo la barra superior. La música sigue sonando.
class SettingsComponent : public juce::Component {
public:
    SettingsComponent(juce::PropertiesFile& settings, juce::AudioDeviceManager& devices, ControllerMap& map);

    std::function<void()> onClose, onTestLights;
    std::function<void(const juce::String& key)> onChange; // ya guardado
    std::function<void(const juce::File&)> onMusicFolder;

    void open(); // el dispositivo de audio solo se consulta mientras se ve
    void close();
    enum Page { controller, sound, look, mixing, library };
    void refresh() { updateOptions(); updateChoice(); } // si algo se ha cambiado desde fuera
    void show(Page page);
    ControllerDiagram& diagram() { return diagram_; }
    void setConnected(bool on) { connected_ = on; repaint(); }

    static juce::File musicFolder(const juce::PropertiesFile& settings);
    static juce::File recordingsFolder(const juce::PropertiesFile& settings);
    // Valor de una opción, o el inicial si no se ha tocado o no es de los que se ofrecen.
    juce::var value(const juce::String& key) const;
    std::vector<juce::String> keys() const;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void updateChoice();
    void chooseCommand(int layer);
    void updateFeels();
    struct Choice {
        juce::String text;
        juce::var value;
        juce::String title; // para lectores de pantalla y pruebas
    };
    struct Option {
        Page page;
        juce::String key, label;
        juce::var initial;
        std::vector<juce::var> values;
        std::vector<std::unique_ptr<Cell>> cells;
        juce::Rectangle<int> labelArea;
    };
    void addOption(Page page, const char* key, const char* label, juce::var initial, std::vector<Choice> choices);
    void addSwitch(Page page, const char* key, const char* label, bool initial);
    void updateOptions();
    void pickFolder(const char* key, const juce::File& now, std::function<void(const juce::File&)> then);

    juce::PropertiesFile& settings_;
    juce::AudioDeviceManager& devices_;
    ControllerMap& map_;
    Page page_ = controller;

    std::array<Cell, 5> tabs_;
    Cell close_{tr("Volver")};
    ControllerDiagram diagram_;
    std::array<Cell, 2> choices_; // función normal y con Automix
    std::array<std::unique_ptr<Fader>, kFeels> feels_;
    Cell lights_{tr("Probar luces")}, reset_;
    bool confirmReset_ = false, connected_ = false;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> audio_;
    std::vector<Option> options_;
    Cell music_, recordings_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> side_, title_;
    std::array<juce::Rectangle<int>, 2> choiceLabels_;
    std::array<juce::Rectangle<int>, kFeels> feelLabels_;
    std::array<juce::Rectangle<int>, 2> folderLabels_;
};
