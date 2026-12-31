#include "SettingsComponent.h"

namespace {
constexpr std::array<const char*, kFeels> kFeelNames{"Jog al mezclar", "Jog en pausa", "Jog buscando", "Jog en la lista", "Pitch", "Jog en scratch"};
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
SettingsComponent::SettingsComponent(juce::PropertiesFile& settings, juce::AudioDeviceManager& devices, ControllerMap& map)
    : settings_(settings), devices_(devices), map_(map), diagram_(map) {
    setOpaque(true);
    setTitle(tr("Ajustes"));
    const char* names[] = {"Controladora", "Sonido", "Aspecto", "Mezcla", "Biblioteca"};
    for (size_t i = 0; i < tabs_.size(); ++i) {
        tabs_[i].setButtonText(tr(names[i]));
        tabs_[i].setTitle(tr(names[i]));
        tabs_[i].setTab();
        tabs_[i].onClick = [this, i] { show(static_cast<Page>(i)); };
        addAndMakeVisible(tabs_[i]);
    }
    close_.setTitle(tr("Cerrar ajustes"));
    close_.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible(close_);

    diagram_.onSelect = [this](int) { updateChoice(); };
    addChildComponent(diagram_);
    for (int layer = 0; layer < 2; ++layer) {
        auto& cell = choices_[static_cast<size_t>(layer)];
        cell.setTitle(layer == 0 ? tr("Función") : tr("Función con Automix"));
        cell.onClick = [this, layer] { chooseCommand(layer); };
        addChildComponent(cell);
    }
    for (int i = 0; i < kFeels; ++i) {
        auto& fader = feels_[static_cast<size_t>(i)];
        fader = std::make_unique<Fader>(tr("Sensibilidad: ") + tr(kFeelNames[static_cast<size_t>(i)]), false, [] { return theme::text; }, ControllerMap::kMinFeel, 1.0, ControllerMap::kMaxFeel);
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
        reset_.setButtonText(ask ? tr("¿Seguro? Toca otra vez") : tr("Restaurar todo"));
    };
    addChildComponent(lights_);
    addChildComponent(reset_);

    using List = std::vector<Choice>;
    addOption(look, "language", "Idioma", lang::english ? "en" : "es", List{{juce::String::fromUTF8("Español"), "es", {}}, {"English", "en", {}}});
    List profiles;
    for (const auto& profile : theme::profiles()) profiles.push_back({tr(profile.name), profile.id, tr("Perfil de color ") + tr(profile.name)});
    addOption(look, "colourProfile", "Colores", theme::profiles().front().id, std::move(profiles));
    addOption(look, "view", "Distribución", 0, List{{tr("Clásica"), 0, {}}, {tr("Ondas paralelas"), 1, {}}, {tr("Con controladora"), 2, {}}, {tr("Buscar música"), 3, {}}});
    addOption(look, "density", "Tamaño de los controles", 0, List{{tr("Compacto"), 0, {}}, {tr("Mediano"), 1, {}}, {tr("Táctil"), 2, {}}});
    addOption(look, "waveColours", "Colores de la onda", 0, List{{tr("Del deck"), 0, tr("Onda: ") + tr("Del deck")}, {tr("Por banda"), 1, tr("Onda: ") + tr("Por banda")}, {tr("Espectro"), 2, tr("Onda: ") + tr("Espectro")}});
    addSwitch(look, "showFx", "Efectos a la vista", true);
    addSwitch(look, "showMixer", "Mezclador a la vista", true);
    addOption(look, "maxFps", "Imágenes por segundo", 0, List{{tr("Las de la pantalla"), 0, {}}, {tr("30, equipo modesto"), 30, {}}});
    addSwitch(look, "gpu", "Dibujar con la tarjeta gráfica (al volver a abrir)", true);

    const auto percent = [](double value) { return Choice{tr("± ") + juce::String(static_cast<int>(value)) + " %", value, tr("Tempo hasta ") + juce::String(static_cast<int>(value)) + " %"}; };
    addOption(mixing, "tempoRange", "Recorrido del tempo", 10.0, List{percent(6.0), percent(10.0), percent(16.0), percent(50.0)});
    addOption(mixing, "bend", "Fuerza del pitch bend", 4.0, List{{"2 %", 2.0, {}}, {"4 %", 4.0, {}}, {"8 %", 8.0, {}}});
    const auto brake = [](double value) { const auto text = value == 0.0 ? tr("Al instante") : value < 1.0 ? juce::String(juce::roundToInt(1000.0 * value)) + " ms" : juce::String(juce::roundToInt(value)) + " s"; return Choice{text, value, tr("Frenado ") + text}; };
    addOption(mixing, "platterBrake", "Frenado al pausar", 0.0, List{brake(0.0), brake(0.5), brake(1.0), brake(2.0)});
    addOption(mixing, "fastCrossfader", "Curva del crossfader", 0, List{{tr("Gradual"), 0, {}}, {tr("De corte"), 1, {}}});
    addSwitch(mixing, "autoGain", "Igualar el volumen de las canciones", true);
    addSwitch(mixing, "limiter", "Limitador para no saturar", true);
    addSwitch(mixing, "softTakeover", "Mandos sin saltos al engancharse", true);
    addOption(mixing, "startAt", "Al cargar, colocarse en", 0, List{{tr("El principio"), 0, {}}, {tr("El primer golpe"), 1, {}}, {tr("El hot cue 1"), 2, {}}});
    addOption(mixing, "timeLeft", "Tiempo que muestra el deck", 1, List{{tr("Restante"), 1, {}}, {tr("Sonado"), 0, {}}});

    addSwitch(library, "autoStems", "Separar stems al cargar una canción", false);
    addSwitch(library, "dimPlayed", "Apagar lo que ya ha sonado hoy", true);
    addOption(library, "historySeconds", "Anotar en el historial tras", 20.0, List{{"10 s", 10.0, {}}, {"20 s", 20.0, {}}, {"60 s", 60.0, {}}});
    music_.setTitle(tr("Carpeta de música"));
    music_.onClick = [this] { pickFolder("musicFolder", musicFolder(settings_), onMusicFolder); };
    recordings_.setTitle(tr("Carpeta de grabaciones"));
    recordings_.onClick = [this] { pickFolder("recordings", recordingsFolder(settings_), {}); };
    for (auto* c : {&music_, &recordings_}) addChildComponent(c);
    updateFeels();
    updateOptions();
    updateChoice();
    show(controller);
}

void SettingsComponent::addOption(Page page, const char* key, const char* label, juce::var initial, std::vector<Choice> choices) {
    auto& option = options_.emplace_back(Option{page, key, juce::String::fromUTF8(label), std::move(initial), {}, {}, {}});
    for (auto& choice : choices) {
        auto cell = std::make_unique<Cell>(choice.text);
        cell->setTitle(choice.title.isNotEmpty() ? choice.title : tr(label) + ": " + choice.text);
        cell->onClick = [this, name = juce::String(key), chosen = choice.value] {
            settings_.setValue(name, chosen);
            updateOptions();
            if (onChange) onChange(name);
        };
        addChildComponent(*cell);
        option.values.push_back(choice.value);
        option.cells.push_back(std::move(cell));
    }
}

void SettingsComponent::addSwitch(Page page, const char* key, const char* label, bool initial) {
    addOption(page, key, label, initial ? 1 : 0, {{tr("Sí"), 1, {}}, {"No", 0, {}}});
}

juce::var SettingsComponent::value(const juce::String& key) const {
    const auto option = std::find_if(options_.begin(), options_.end(), [&](const auto& o) { return o.key == key; });
    if (option == options_.end()) return {};
    const auto saved = settings_.getValue(key);
    if (saved.isNotEmpty())
        for (const auto& v : option->values)
            if (v.isString() ? saved == v.toString() : std::abs(saved.getDoubleValue() - static_cast<double>(v)) < 1.0e-6) return v;
    return option->initial;
}

std::vector<juce::String> SettingsComponent::keys() const {
    std::vector<juce::String> all;
    for (const auto& o : options_) all.push_back(o.key);
    return all;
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
    for (auto& o : options_)
        for (auto& cell : o.cells) cell->setVisible(o.page == page);
    set({&music_, &recordings_}, page == library);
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
    reset_.setButtonText(tr("Restaurar todo"));
    const auto* control = ControllerDiagram::find(diagram_.selected());
    const bool mappable = control != nullptr && control->mappable();
    for (int layer = 0; layer < 2; ++layer) {
        auto& cell = choices_[static_cast<size_t>(layer)];
        cell.setEnabled(mappable && (layer == 0 || !control->isKnob()));
        cell.setButtonText(!cell.isEnabled() ? tr("Fija") : describe(map_.at(control->id, layer)));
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
            if (const auto name = tr(info.group); name != group) {
                if (rows > 11) {
                    menu.addColumnBreak();
                    rows = 0;
                }
                menu.addSectionHeader(name);
                group = name;
                ++rows;
            }
            menu.addItem(itemId(info.command, deck), tr(info.name), true, now == Binding{info.command, deck});
            ++rows;
        }
    };
    juce::PopupMenu menu;
    if (layer == 1) menu.addItem(itemId(Command::same, 0), tr(infoOf(Command::same).name), true, now.command == Command::same);
    menu.addItem(itemId(Command::none, 0), tr("Nada"), true, now.command == Command::none);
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
    chooser_ = std::make_unique<juce::FileChooser>(tr("Elige una carpeta"), now);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [safe = SafePointer(this), key, then](const juce::FileChooser& chooser) {
            const auto folder = chooser.getResult();
            if (safe == nullptr || !folder.isDirectory()) return;
            safe->settings_.setValue(key, folder.getFullPathName());
            safe->updateOptions();
            if (then) then(folder);
        });
}

void SettingsComponent::updateOptions() {
    for (auto& o : options_) {
        const auto now = value(o.key);
        for (size_t i = 0; i < o.cells.size(); ++i) o.cells[i]->setToggleState(o.values[i] == now, juce::dontSendNotification);
    }
    music_.setButtonText(musicFolder(settings_).getFullPathName());
    recordings_.setButtonText(recordingsFolder(settings_).getFullPathName());
}

void SettingsComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::background);
    g.setColour(theme::gap);
    g.fillRect(0, 44, getWidth(), 1);
    if (page_ == controller) {
        g.setColour(connected_ ? theme::text : theme::error);
        g.setFont(theme::body(14.0f));
        g.drawText(connected_ ? tr("Hercules MP3 e2 conectada") : tr("Hercules MP3 e2 sin conectar"),
                   juce::Rectangle<int>(tabs_.back().getRight() + 16, 0, close_.getX() - tabs_.back().getRight() - 32, 44), juce::Justification::centredLeft);
        const auto* control = ControllerDiagram::find(diagram_.selected());
        g.setColour(theme::text);
        g.setFont(theme::strong(18.0f));
        g.drawText(control != nullptr ? tr(control->name) : juce::String(), title_, juce::Justification::centredLeft);
        g.setColour(theme::dimText);
        g.setFont(theme::body(13.0f));
        g.drawText(tr("Función"), choiceLabels_[0], juce::Justification::bottomLeft);
        g.drawText(tr("Con Automix pulsado"), choiceLabels_[1], juce::Justification::bottomLeft);
        for (size_t i = 0; i < feels_.size(); ++i) {
            g.setColour(theme::dimText);
            g.drawText(tr(kFeelNames[i]), feelLabels_[i], juce::Justification::centredLeft);
            g.setColour(theme::text);
            g.drawText(juce::String(juce::roundToInt(100.0 * feels_[i]->getValue())) + " %", feelLabels_[i], juce::Justification::centredRight);
        }
    }
    if (page_ < look) return;
    g.setColour(theme::text);
    g.setFont(theme::body(14.0f));
    const auto name = [&](const juce::String& text, juce::Rectangle<int> area) { g.drawFittedText(tr(text), area.withTrimmedRight(12), juce::Justification::centredLeft, 2); };
    for (const auto& o : options_)
        if (o.page == page_) name(o.label, o.labelArea);
    if (page_ != library) return;
    name(juce::String::fromUTF8("Carpeta de música"), folderLabels_[0]);
    name("Carpeta de grabaciones", folderLabels_[1]);
}

void SettingsComponent::resized() {
    auto area = getLocalBounds();
    auto top = area.removeFromTop(44);
    close_.setBounds(top.removeFromRight(110));
    for (auto& tab : tabs_) {
        tab.setBounds(top.removeFromLeft(108));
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
    } else if (page_ >= look) {
        area = area.reduced(20, 14).withWidth(std::min(900, area.getWidth() - 40));
        int rows = page_ == library ? 2 : 0;
        for (const auto& o : options_) rows += o.page == page_;
        const int gap = 8, height = juce::jlimit(28, theme::size(34, 38, 44), area.getHeight() / rows - gap);
        const auto next = [&] {
            const auto row = area.removeFromTop(height);
            area.removeFromTop(gap);
            return row;
        };
        for (auto& o : options_) {
            if (o.page != page_) continue;
            auto row = next();
            o.labelArea = row.removeFromLeft(280);
            const int count = static_cast<int>(o.cells.size()), width = std::min(count > 4 ? 115 : 130, (row.getWidth() - count) / count);
            for (auto& cell : o.cells) {
                cell->setBounds(row.removeFromLeft(width));
                row.removeFromLeft(1);
            }
        }
        if (page_ == library)
            for (size_t i = 0; i < 2; ++i) {
                auto row = next();
                folderLabels_[i] = row.removeFromLeft(280);
                (i == 0 ? music_ : recordings_).setBounds(row);
            }
    }
}
