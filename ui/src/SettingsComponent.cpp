#include "SettingsComponent.h"

namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
constexpr std::array<double, 4> kBrakes{0.0, 0.5, 1.0, 2.0};
constexpr std::array<double, 4> kRanges{6.0, 10.0, 16.0, 50.0};
constexpr std::array<const char*, kFeels> kFeelNames{"Jog al mezclar", "Jog en pausa", "Jog buscando", "Jog en la lista", "Pitch", "Jog en scratch"};
constexpr std::array<const char*, 7> kGeneralNames{"Colores de la onda", "Recorrido del tempo", "Frenado al pausar", "Igualar el volumen de las canciones", "Carpeta de música", "Carpeta de grabaciones", "Dibujar con la tarjeta gráfica"};
juce::File folderOr(const juce::PropertiesFile& settings, const char* key, const juce::File& usual) {
    const auto chosen = settings.getValue(key);
    return juce::File::isAbsolutePath(chosen) ? juce::File(chosen) : usual;
}
}

juce::File SettingsComponent::musicFolder(const juce::PropertiesFile& s) {
    return folderOr(s, "musicFolder", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("DJ"));
}
juce::File SettingsComponent::recordingsFolder(const juce::PropertiesFile& s) {
    return folderOr(s, "recordings", juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("VYNL"));
}
double SettingsComponent::tempoRange(const juce::PropertiesFile& s) {
    const double saved = s.getDoubleValue("tempoRange", 10.0);
    return std::find(kRanges.begin(), kRanges.end(), saved) != kRanges.end() ? saved : 10.0;
}

double SettingsComponent::brake(const juce::PropertiesFile& s) { return juce::jlimit(0.0, 5.0, s.getDoubleValue("platterBrake")); }

theme::WaveStyle SettingsComponent::waveStyle(const juce::PropertiesFile& s) { return static_cast<theme::WaveStyle>(juce::jlimit(0, 2, s.getIntValue("waveColours"))); }

SettingsComponent::SettingsComponent(juce::PropertiesFile& settings, juce::AudioDeviceManager& devices, ControllerMap& map)
    : settings_(settings), devices_(devices), map_(map), diagram_(map) {
    setOpaque(true);
    setTitle("Ajustes");
    const char* names[] = {"Controladora", "Sonido", "General"};
    for (size_t i = 0; i < tabs_.size(); ++i) {
        tabs_[i].setButtonText(names[i]);
        tabs_[i].setTitle(names[i]);
        tabs_[i].onClick = [this, i] { show(static_cast<Page>(i)); };
        addAndMakeVisible(tabs_[i]);
    }
    close_.setTitle("Cerrar ajustes");
    close_.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible(close_);

    diagram_.onSelect = [this](int) { updateChoice(); };
    addChildComponent(diagram_);
    for (int layer = 0; layer < 2; ++layer) {
        auto& cell = choices_[static_cast<size_t>(layer)];
        cell.setTitle(layer == 0 ? utf8("Función") : utf8("Función con Automix"));
        cell.onClick = [this, layer] { chooseCommand(layer); };
        addChildComponent(cell);
    }
    for (int i = 0; i < kFeels; ++i) {
        auto& fader = feels_[static_cast<size_t>(i)];
        fader = std::make_unique<Fader>("Sensibilidad: " + utf8(kFeelNames[static_cast<size_t>(i)]), false, [] { return theme::text; }, ControllerMap::kMinFeel, 1.0, ControllerMap::kMaxFeel);
        fader->setSkewFactorFromMidPoint(1.0);
        fader->onValueChange = [this, i, f = fader.get()] {
            map_.setFeel(static_cast<Feel>(i), f->getValue());
            repaint(feelLabels_[static_cast<size_t>(i)]);
        };
        addChildComponent(*fader);
    }
    lights_.onClick = [this] { if (onTestLights) onTestLights(); };
    reset_.onClick = [this] {
        if (confirmReset_) {
            map_.reset();
            updateFeels();
            diagram_.repaint();
        }
        const bool ask = !confirmReset_;
        updateChoice();
        confirmReset_ = ask;
        reset_.setButtonText(ask ? utf8("¿Seguro? Toca otra vez") : "Restaurar todo");
    };
    addChildComponent(lights_);
    addChildComponent(reset_);

    for (size_t i = 0; i < ranges_.size(); ++i) {
        ranges_[i].setButtonText(utf8("± ") + juce::String(static_cast<int>(kRanges[i])) + " %");
        ranges_[i].setTitle("Tempo hasta " + juce::String(static_cast<int>(kRanges[i])) + " %");
        ranges_[i].onClick = [this, i] {
            settings_.setValue("tempoRange", kRanges[i]);
            updateGeneral();
            if (onTempoRange) onTempoRange(kRanges[i]);
        };
        addChildComponent(ranges_[i]);
    }
    const char* styles[] = {"Del deck", "Por banda", "Espectro"};
    for (int i = 0; i < 3; ++i) {
        auto& cell = waves_[static_cast<size_t>(i)];
        cell.setButtonText(styles[i]);
        cell.setTitle(juce::String("Onda: ") + styles[i]);
        cell.onClick = [this, i] {
            settings_.setValue("waveColours", i);
            updateGeneral();
            if (onWaveStyle) onWaveStyle(static_cast<theme::WaveStyle>(i));
        };
        addChildComponent(cell);
    }
    autoGain_.setTitle("Igualar el volumen");
    autoGain_.onClick = [this] {
        settings_.setValue("autoGain", !autoGain(settings_));
        updateGeneral();
        if (onAutoGain) onAutoGain(autoGain(settings_));
    };
    addChildComponent(autoGain_);
    for (size_t i = 0; i < brakes_.size(); ++i) {
        brakes_[i].setButtonText(i == 0 ? juce::String("Al instante") : juce::String(kBrakes[i], i == 1 ? 1 : 0).replace(".", ",") + " s");
        brakes_[i].setTitle("Frenado " + brakes_[i].getButtonText());
        brakes_[i].onClick = [this, i] {
            settings_.setValue("platterBrake", kBrakes[i]);
            updateGeneral();
            if (onBrake) onBrake(kBrakes[i]);
        };
        addChildComponent(brakes_[i]);
    }
    music_.setTitle(utf8("Carpeta de música"));
    music_.onClick = [this] { pickFolder("musicFolder", musicFolder(settings_), onMusicFolder); };
    recordings_.setTitle("Carpeta de grabaciones");
    recordings_.onClick = [this] { pickFolder("recordings", recordingsFolder(settings_), {}); };
    gpu_.setTitle(utf8("Dibujar con la tarjeta gráfica"));
    gpu_.setClickingTogglesState(true);
    gpu_.setToggleState(settings_.getBoolValue("gpu", true), juce::dontSendNotification);
    gpu_.onClick = [this] {
        settings_.setValue("gpu", gpu_.getToggleState());
        updateGeneral();
    };
    for (auto* c : {&music_, &recordings_, &gpu_}) addChildComponent(c);
    updateFeels();
    updateGeneral();
    updateChoice();
    show(controller);
}

void SettingsComponent::open() {
    show(page_);
    setVisible(true);
    toFront(false);
}

void SettingsComponent::close() {
    setVisible(false);
    audio_.reset();
}

void SettingsComponent::show(Page page) {
    page_ = page;
    for (size_t i = 0; i < tabs_.size(); ++i) tabs_[i].setToggleState(i == static_cast<size_t>(page), juce::dontSendNotification);
    const auto set = [](std::initializer_list<juce::Component*> list, bool visible) { for (auto* c : list) c->setVisible(visible); };
    set({&diagram_, &choices_[0], &choices_[1], &lights_, &reset_}, page == controller);
    for (auto& f : feels_) f->setVisible(page == controller);
    for (auto& r : ranges_) r.setVisible(page == general);
    for (auto& b : brakes_) b.setVisible(page == general);
    for (auto& w : waves_) w.setVisible(page == general);
    set({&autoGain_, &music_, &recordings_, &gpu_}, page == general);
    audio_.reset();
    if (page == sound) {
        audio_ = std::make_unique<juce::AudioDeviceSelectorComponent>(devices_, 0, 0, 1, 4, false, false, false, false);
        audio_->setItemHeight(32);
        addAndMakeVisible(*audio_);
    }
    if (page == controller) updateChoice();
    resized();
    repaint();
}

void SettingsComponent::updateFeels() {
    for (int i = 0; i < kFeels; ++i)
        feels_[static_cast<size_t>(i)]->setValue(map_.feel(static_cast<Feel>(i)), juce::dontSendNotification);
    repaint();
}

void SettingsComponent::updateChoice() {
    confirmReset_ = false;
    reset_.setButtonText("Restaurar todo");
    const auto* control = ControllerDiagram::find(diagram_.selected());
    const bool mappable = control != nullptr && control->mappable();
    for (int layer = 0; layer < 2; ++layer) {
        auto& cell = choices_[static_cast<size_t>(layer)];
        cell.setEnabled(mappable && (layer == 0 || !control->isKnob()));
        cell.setButtonText(!cell.isEnabled() ? "Fija" : describe(map_.at(control->id, layer)));
    }
    repaint(title_);
}

void SettingsComponent::chooseCommand(int layer) {
    const auto* control = ControllerDiagram::find(diagram_.selected());
    if (control == nullptr || !control->mappable()) return;
    const auto now = map_.at(control->id, layer);
    const auto itemId = [](Command command, int deck) { return static_cast<int>(command) * 2 + deck + 1; };
    // Las del deck del control van primero y sueltas; las del otro, en un submenú.
    const auto fill = [&](juce::PopupMenu& menu, bool perDeck, int deck) {
        juce::String group;
        int rows = 0;
        for (const auto& info : commandCatalog()) {
            if (juce::String(info.group).isEmpty() || info.knob != control->isKnob() || info.deck != perDeck) continue;
            if (info.command == Command::layer && layer == 1) continue;
            if (const auto name = utf8(info.group); name != group) {
                if (rows > 11) {
                    menu.addColumnBreak();
                    rows = 0;
                }
                menu.addSectionHeader(name);
                group = name;
                ++rows;
            }
            menu.addItem(itemId(info.command, deck), utf8(info.name), true, now == Binding{info.command, deck});
            ++rows;
        }
    };
    juce::PopupMenu menu;
    if (layer == 1) menu.addItem(itemId(Command::same, 0), utf8(infoOf(Command::same).name), true, now.command == Command::same);
    menu.addItem(itemId(Command::none, 0), "Nada", true, now.command == Command::none);
    for (int i = 0; i < 2; ++i) {
        const int deck = control->deck == 1 ? 1 - i : i;
        juce::PopupMenu sub;
        fill(sub, true, deck);
        menu.addSubMenu(deck == 0 ? "Deck A" : "Deck B", sub);
    }
    fill(menu, false, 0);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(choices_[static_cast<size_t>(layer)]).withStandardItemHeight(32),
        [safe = SafePointer(this), id = control->id, layer](int chosen) {
            if (safe == nullptr || chosen <= 0) return;
            safe->map_.set(id, layer, {static_cast<Command>((chosen - 1) / 2), (chosen - 1) % 2});
            safe->diagram_.repaint();
            safe->updateChoice();
        });
}

void SettingsComponent::pickFolder(const char* key, const juce::File& now, std::function<void(const juce::File&)> then) {
    chooser_ = std::make_unique<juce::FileChooser>("Elige una carpeta", now);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [safe = SafePointer(this), key, then](const juce::FileChooser& chooser) {
            const auto folder = chooser.getResult();
            if (safe == nullptr || !folder.isDirectory()) return;
            safe->settings_.setValue(key, folder.getFullPathName());
            safe->updateGeneral();
            if (then) then(folder);
        });
}

void SettingsComponent::updateGeneral() {
    const double range = tempoRange(settings_);
    for (size_t i = 0; i < ranges_.size(); ++i) ranges_[i].setToggleState(kRanges[i] == range, juce::dontSendNotification);
    for (size_t i = 0; i < waves_.size(); ++i) waves_[i].setToggleState(i == static_cast<size_t>(waveStyle(settings_)), juce::dontSendNotification);
    for (size_t i = 0; i < brakes_.size(); ++i) brakes_[i].setToggleState(kBrakes[i] == brake(settings_), juce::dontSendNotification);
    autoGain_.setToggleState(autoGain(settings_), juce::dontSendNotification);
    autoGain_.setButtonText(autoGain(settings_) ? utf8("Sí") : "No");
    music_.setButtonText(musicFolder(settings_).getFullPathName());
    recordings_.setButtonText(recordingsFolder(settings_).getFullPathName());
    gpu_.setButtonText(gpu_.getToggleState() ? utf8("Sí (al volver a abrir)") : "No (al volver a abrir)");
}

void SettingsComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::background);
    g.setColour(theme::gap);
    g.fillRect(0, 0, getWidth(), 45);
    if (page_ == controller) {
        g.setColour(connected_ ? theme::text : theme::error);
        g.setFont(theme::body(14.0f));
        g.drawText(connected_ ? "Hercules MP3 e2 conectada" : "Hercules MP3 e2 sin conectar",
                   juce::Rectangle<int>(tabs_[2].getRight() + 16, 0, close_.getX() - tabs_[2].getRight() - 32, 44), juce::Justification::centredLeft);
        const auto* control = ControllerDiagram::find(diagram_.selected());
        g.setColour(theme::text);
        g.setFont(theme::strong(18.0f));
        g.drawText(control != nullptr ? control->name : juce::String(), title_, juce::Justification::centredLeft);
        g.setColour(theme::dimText);
        g.setFont(theme::body(13.0f));
        g.drawText(utf8("Función"), choiceLabels_[0], juce::Justification::bottomLeft);
        g.drawText("Con Automix pulsado", choiceLabels_[1], juce::Justification::bottomLeft);
        for (size_t i = 0; i < feels_.size(); ++i) {
            g.setColour(theme::dimText);
            g.drawText(utf8(kFeelNames[i]), feelLabels_[i], juce::Justification::centredLeft);
            g.setColour(theme::text);
            g.drawText(juce::String(juce::roundToInt(100.0 * feels_[i]->getValue())) + " %", feelLabels_[i], juce::Justification::centredRight);
        }
    }
    if (page_ == general) {
        g.setColour(theme::text);
        g.setFont(theme::body(15.0f));
        for (size_t i = 0; i < generalLabels_.size(); ++i) g.drawText(utf8(kGeneralNames[i]), generalLabels_[i], juce::Justification::centredLeft);
    }
}

void SettingsComponent::resized() {
    auto area = getLocalBounds();
    auto top = area.removeFromTop(44);
    close_.setBounds(top.removeFromRight(110));
    for (auto& tab : tabs_) {
        tab.setBounds(top.removeFromLeft(130));
        top.removeFromLeft(1);
    }
    area.removeFromTop(1);
    if (page_ == controller) {
        side_ = area.removeFromRight(300).reduced(16, 10);
        diagram_.setBounds(area.reduced(8));
        auto side = side_;
        title_ = side.removeFromTop(30);
        for (size_t i = 0; i < choices_.size(); ++i) {
            choiceLabels_[i] = side.removeFromTop(22);
            side.removeFromTop(3);
            choices_[i].setBounds(side.removeFromTop(40));
        }
        auto buttons = side.removeFromBottom(40);
        lights_.setBounds(buttons.removeFromLeft(110));
        buttons.removeFromLeft(1);
        reset_.setBounds(buttons);
        side.removeFromTop(14);
        side.removeFromBottom(8);
        const int height = std::min(66, side.getHeight() / kFeels);
        for (size_t i = 0; i < feels_.size(); ++i) {
            auto row = side.removeFromTop(height);
            feelLabels_[i] = row.removeFromTop(18);
            feels_[i]->setBounds(row.withHeight(std::min(36, row.getHeight())));
        }
    } else if (page_ == sound && audio_ != nullptr) {
        audio_->setBounds(area.reduced(16).withWidth(std::min(640, area.getWidth() - 32)));
    } else if (page_ == general) {
        area = area.reduced(20, 16).withWidth(std::min(860, area.getWidth() - 40));
        for (size_t i = 0; i < generalLabels_.size(); ++i) {
            auto row = area.removeFromTop(44);
            area.removeFromTop(10);
            generalLabels_[i] = row.removeFromLeft(250);
            if (i == 0)
                for (auto& w : waves_) {
                    w.setBounds(row.removeFromLeft(121));
                    row.removeFromLeft(1);
                }
            else if (i < 3)
                for (auto& r : i == 1 ? ranges_ : brakes_) {
                    r.setBounds(row.removeFromLeft(90));
                    row.removeFromLeft(1);
                }
            else if (i == 3) autoGain_.setBounds(row.removeFromLeft(90));
            else (i == 4 ? music_ : i == 5 ? recordings_ : gpu_).setBounds(row);
        }
    }
}
