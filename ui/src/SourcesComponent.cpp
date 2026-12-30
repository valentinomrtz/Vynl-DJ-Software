#include "SourcesComponent.h"
#include <sstream>
#include "Theme.h"
#include "services/ServiceError.h"

namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

juce::String duration(double seconds) {
    const int s = juce::roundToInt(seconds);
    return s > 0 ? juce::String(s / 60) + ":" + juce::String(s % 60).paddedLeft('0', 2) : juce::String();
}

// Las direcciones vienen del servicio: solo se abren si son páginas suyas.
bool isServicePage(const juce::String& url) {
    return url.startsWith("https://open.spotify.com/") || url.startsWith("https://soundcloud.com/");
}
}

SourcesComponent::SourcesComponent(Services services, const juce::File& collection)
    : services_(std::move(services)) {
    const char* names[] = {"Archivos", "Spotify", "SoundCloud"};
    for (int i = 0; i < 3; ++i) {
        tabs_[i].setButtonText(names[i]);
        tabs_[i].setWantsKeyboardFocus(false);
        tabs_[i].onClick = [this, i] { select(static_cast<Source>(i)); };
        addAndMakeVisible(tabs_[i]);
    }

    playlistModel_.count = [this] { return static_cast<int>(playlists_.size()); };
    playlistModel_.name = [this](int row) {
        return juce::isPositiveAndBelow(row, playlists_.size()) ? playlists_[static_cast<size_t>(row)].name : juce::String();
    };
    playlistModel_.selected = [this](int row) { if (row >= 0) openPlaylist(row); };
    playlistModel_.activated = [](int) {};
    playlistModel_.draw = [this](int row, juce::Graphics& g, int w, int h, bool on) {
        if (!juce::isPositiveAndBelow(row, playlists_.size())) return;
        const auto& list = playlists_[static_cast<size_t>(row)];
        g.fillAll(on ? theme::text : theme::background);
        g.setColour(on ? juce::Colours::black : theme::text);
        g.setFont(15.0f);
        g.drawText(list.name, 12, 0, w - 70, h, juce::Justification::centredLeft);
        g.setColour(on ? juce::Colours::black : theme::dimText);
        if (list.count >= 0) g.drawText(juce::String(list.count), w - 58, 0, 46, h, juce::Justification::centredRight);
    };

    trackModel_.count = [this] { return static_cast<int>(rows_.size()); };
    trackModel_.name = [this](int row) {
        if (!juce::isPositiveAndBelow(row, rows_.size())) return juce::String();
        const auto& t = rows_[static_cast<size_t>(row)].track;
        return t.title + ", " + t.artist;
    };
    trackModel_.selected = [this](int) { updateButtons(); };
    trackModel_.activated = [this](int row) { loadRow(row); };
    trackModel_.draw = [this](int index, juce::Graphics& g, int w, int h, bool on) {
        if (!juce::isPositiveAndBelow(index, rows_.size())) return;
        const auto& row = rows_[static_cast<size_t>(index)];
        const auto level = row.match.level;
        g.fillAll(on ? theme::text : index % 2 == 0 ? theme::background : theme::cell);
        const auto main = on ? juce::Colours::black : theme::text;
        const auto dim = on ? juce::Colours::black : theme::dimText;
        int right = w - 12;
        g.setFont(15.0f);
        g.setColour(dim);
        g.drawText(duration(row.track.seconds), right - 50, 0, 50, h, juce::Justification::centredRight);
        right -= 62;
        if (current_ != local) {
            const bool found = level == vynl::MatchLevel::exact, maybe = level == vynl::MatchLevel::probable;
            g.setColour(on ? main : found ? theme::play : maybe ? theme::cue : theme::dimText);
            g.drawText(library_ == nullptr ? juce::String() : found ? utf8("En tu disco") : maybe ? utf8("Otra versión") : utf8("No la tienes"),
                       right - 110, 0, 110, h, juce::Justification::centredLeft);
            right -= 122;
        }
        const int half = (right - 12) * 3 / 5;
        g.setColour(current_ != local && level == vynl::MatchLevel::none ? dim : main);
        g.drawText(row.track.title, 12, 0, half - 12, h, juce::Justification::centredLeft);
        g.setColour(dim);
        g.drawText(row.track.artist, 12 + half, 0, right - half - 12, h, juce::Justification::centredLeft);
    };
    playlistBox_.setModel(&playlistModel_);
    trackBox_.setModel(&trackModel_);
    playlistBox_.setTitle("Listas");
    trackBox_.setTitle("Canciones");
    playlistBox_.setRowHeight(44);
    trackBox_.setRowHeight(44);

    search_.setTitle("Buscar");
    clientId_.setTitle("Client ID");
    clientSecret_.setTitle("Client Secret");
    clientSecret_.setPasswordCharacter(static_cast<juce::juce_wchar>(0x2022));
    for (auto* editor : {&search_, &clientId_, &clientSecret_}) {
        editor->setFont(juce::FontOptions(16.0f));
        editor->setJustification(juce::Justification::centredLeft);
    }
    search_.onTextChange = [this] { if (current_ == local) filterLocal(); };
    search_.onReturnKey = [this] { if (current_ != local) search(); };
    clientId_.onReturnKey = clientSecret_.onReturnKey = [this] { connect(); };

    load_.setButtonText("Cargar en el deck");
    open_.setButtonText("Abrir en el servicio");
    disconnect_.setButtonText("Desconectar");
    copy_.setButtonText("Copiar");
    load_.onClick = [this] { loadRow(trackBox_.getSelectedRow()); };
    open_.onClick = [this] {
        const int row = trackBox_.getSelectedRow();
        if (juce::isPositiveAndBelow(row, rows_.size()) && isServicePage(rows_[static_cast<size_t>(row)].track.url))
            juce::URL(rows_[static_cast<size_t>(row)].track.url).launchInDefaultBrowser();
    };
    connect_.onClick = [this] { connect(); };
    disconnect_.onClick = [this] { disconnect(); };
    portal_.onClick = [this] { juce::URL(remote().developerPage()).launchInDefaultBrowser(); };
    copy_.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard(remote().redirectToRegister());
        status(utf8("Dirección copiada"));
    };
    help_.setJustificationType(juce::Justification::topLeft);
    redirect_.setFont(juce::FontOptions(16.0f, juce::Font::bold));

    for (auto* c : std::initializer_list<juce::Component*>{&playlistBox_, &trackBox_, &search_, &clientId_, &clientSecret_,
             &status_, &help_, &redirect_, &load_, &open_, &connect_, &disconnect_, &portal_, &copy_})
        addChildComponent(c);
    status_.setVisible(true);
    lookAndFeelChanged();
    select(local);
    loadLibrary(collection);
}

SourcesComponent::~SourcesComponent() {
    if (cancelLogin_ != nullptr) *cancelLogin_ = true;
    netPool_.removeAllJobs(true, -1);
    diskPool_.removeAllJobs(true, -1);
}

template <typename Work, typename Done>
void SourcesComponent::fetch(Work work, Done done) {
    const int request = ++request_;
    if (cancelLogin_ != nullptr) *cancelLogin_ = true;
    netPool_.removeAllJobs(true, 0);
    busy_ = true;
    updateButtons();
    using Result = decltype(work());
    netPool_.addJob([safe = SafePointer(this), request, work = std::move(work), done = std::move(done)] {
        auto result = std::make_shared<Result>();
        juce::String error;
        try {
            *result = work();
        } catch (const ServiceError& e) {
            error = e.text();
        }
        juce::MessageManager::callAsync([safe, request, result, error, done] {
            if (safe == nullptr || safe->request_ != request) return;
            safe->busy_ = false;
            done(std::move(*result), error);
            safe->updateButtons();
        });
    });
}

void SourcesComponent::loadLibrary(const juce::File& file) {
    diskPool_.addJob([safe = SafePointer(this), file] {
        auto library = std::make_shared<Library>();
        juce::String error;
        try {
            if (file == juce::File()) throw ServiceError(utf8("No se ha encontrado ninguna colección de Traktor."));
            library->collection = traktor::read(file);
        } catch (const ServiceError& e) {
            error = e.text();
        }
        std::vector<vynl::TrackInfo> infos;
        for (const auto& t : library->collection.tracks) {
            infos.push_back({t.title.toStdString(), t.artist.toStdString(), t.seconds});
            library->searchable.push_back(vynl::simplify(infos.back().title + ' ' + infos.back().artist));
        }
        library->matcher = std::make_unique<vynl::LocalMatcher>(infos);
        juce::MessageManager::callAsync([safe, library, error] {
            if (safe == nullptr) return;
            safe->library_ = library;
            if (safe->current_ != local) return safe->matchRows();
            safe->filterLocal();
            if (error.isNotEmpty()) safe->status(error, true);
        });
    });
}

void SourcesComponent::select(Source source) {
    ++request_; // lo que esté en camino ya no interesa
    busy_ = false;
    if (cancelLogin_ != nullptr) *cancelLogin_ = true;
    netPool_.removeAllJobs(true, 0);
    current_ = source;
    for (int i = 0; i < 3; ++i) tabs_[i].setToggleState(i == source, juce::dontSendNotification);
    search_.setText({}, false);
    clientSecret_.clear();
    playlists_.clear();
    playlistBox_.deselectAllRows();
    playlistBox_.updateContent();
    rows_.clear();
    trackBox_.deselectAllRows();
    trackBox_.updateContent();
    if (source == local) {
        if (library_ != nullptr) filterLocal();
        else status(utf8("Leyendo la colección de Traktor..."));
    } else if (remote().session().connected()) {
        showConnected();
    } else {
        const auto name = remote().session().config().service;
        clientId_.setText(remote().session().clientId(), false);
        portal_.setButtonText("Panel de " + name);
        redirect_.setText(remote().redirectToRegister(), juce::dontSendNotification);
        help_.setText(source == spotify
            ? utf8("VYNL lee tus listas y busca esas canciones en tu disco. El audio de Spotify no puede sonar en los decks: "
                   "sus condiciones prohíben mezclarlo.\n\n"
                   "Crea una app en el panel de Spotify (necesitas Premium), registra esta dirección de retorno y pega aquí su Client ID.")
            : utf8("Busca en SoundCloud y comprueba qué canciones tienes en tu disco. Su audio aún no se carga en los decks.\n\n"
                   "Crea una app en el panel de SoundCloud (necesitas Artist Pro), registra esta dirección de retorno y pega aquí sus claves."),
            juce::dontSendNotification);
        status({});
    }
    updateButtons();
    resized();
}

void SourcesComponent::showConnected() {
    status("Leyendo tus listas...");
    fetch([source = &remote()] { return source->playlists(); },
          [this](std::vector<RemotePlaylist> lists, const juce::String& error) {
              if (!remote().session().connected()) { // permiso caducado
                  select(current_);
                  return status(error, true);
              }
              playlists_ = std::move(lists);
              playlistBox_.updateContent();
              playlistBox_.repaint();
              if (error.isNotEmpty()) return status(error, true);
              status(remote().session().remembered() ? "Elige una lista"
                                                     : utf8("Elige una lista. La cuenta no se recordará al cerrar VYNL"));
          });
}

void SourcesComponent::connect() {
    if (busy_) { // el botón dice "Cancelar"
        select(current_);
        return;
    }
    const auto cancel = std::make_shared<std::atomic<bool>>(false);
    fetch([session = &remote().session(), cancel, id = clientId_.getText().trim(), secret = clientSecret_.getText().trim()] {
              session->login(id, secret, [](const juce::URL& url) {
                  juce::MessageManager::callAsync([url] { url.launchInDefaultBrowser(); });
              }, *cancel);
              return true;
          },
          [this](bool, const juce::String& error) {
              if (error.isNotEmpty()) return status(error, true);
              select(current_);
          });
    cancelLogin_ = cancel;
    status("Acepta el permiso en el navegador");
}

void SourcesComponent::disconnect() {
    fetch([source = &remote()] { source->disconnect(); return true; },
          [this](bool, const juce::String& error) {
              select(current_);
              if (error.isNotEmpty()) status(error, true);
              else status(utf8("Cuenta desconectada y datos borrados"));
          });
}

void SourcesComponent::openPlaylist(int index) {
    if (!juce::isPositiveAndBelow(index, playlists_.size())) return;
    const auto list = playlists_[static_cast<size_t>(index)];
    setRows({});
    status("Leyendo " + list.name + "...");
    fetch([source = &remote(), id = list.id] { return source->tracks(id); },
          [this](std::vector<RemoteTrack> tracks, const juce::String& error) {
              if (!remote().session().connected()) select(current_);
              if (error.isNotEmpty()) return status(error, true);
              setRows(std::move(tracks));
          });
}

void SourcesComponent::search() {
    const auto text = search_.getText().trim();
    if (text.isEmpty() || !remote().canSearch()) return;
    playlistBox_.deselectAllRows();
    setRows({});
    status("Buscando...");
    fetch([source = &remote(), text] { return source->search(text); },
          [this](std::vector<RemoteTrack> tracks, const juce::String& error) {
              if (!remote().session().connected()) select(current_);
              if (error.isNotEmpty()) return status(error, true);
              setRows(std::move(tracks));
          });
}

void SourcesComponent::filterLocal() {
    if (library_ == nullptr) return;
    std::istringstream stream{vynl::simplify(search_.getText().toStdString())};
    const std::vector<std::string> wanted{std::istream_iterator<std::string>{stream}, {}};
    rows_.clear();
    const auto& tracks = library_->collection.tracks;
    for (size_t i = 0; i < tracks.size(); ++i) {
        if (!std::all_of(wanted.begin(), wanted.end(), [&](const std::string& w) {
                return library_->searchable[i].find(w) != std::string::npos; })) continue;
        rows_.push_back({{tracks[i].title, tracks[i].artist, {}, tracks[i].seconds, true},
                         {vynl::MatchLevel::exact, static_cast<int>(i)}});
    }
    trackBox_.deselectAllRows();
    trackBox_.updateContent();
    trackBox_.repaint();
    auto text = juce::String(rows_.size()) + " canciones";
    if (const int missing = library_->collection.missing; missing > 0 && wanted.empty())
        text << utf8(". Otras ") << missing << utf8(" de Traktor no están en su carpeta");
    status(text);
    updateButtons();
}

void SourcesComponent::setRows(std::vector<RemoteTrack> tracks) {
    rows_.clear();
    for (auto& t : tracks) rows_.push_back({std::move(t), {}});
    trackBox_.deselectAllRows();
    trackBox_.updateContent();
    trackBox_.repaint();
    status(juce::String(rows_.size()) + " canciones");
    matchRows();
}

void SourcesComponent::matchRows() {
    if (library_ == nullptr || rows_.empty()) return;
    std::vector<vynl::TrackInfo> wanted;
    for (const auto& row : rows_)
        wanted.push_back({row.track.title.toStdString(), row.track.artist.toStdString(), row.track.seconds});
    diskPool_.addJob([safe = SafePointer(this), library = library_, request = request_, wanted = std::move(wanted)] {
        std::vector<vynl::Match> matches;
        for (const auto& info : wanted) {
            if (juce::ThreadPoolJob::getCurrentThreadPoolJob()->shouldExit()) return;
            matches.push_back(library->matcher->find(info));
        }
        juce::MessageManager::callAsync([safe, request, matches = std::move(matches)] {
            // Si ya se ha pedido otra lista, estas coincidencias no le corresponden.
            if (safe == nullptr || safe->request_ != request || safe->rows_.size() != matches.size()) return;
            int exact = 0, probable = 0;
            for (size_t i = 0; i < matches.size(); ++i) {
                safe->rows_[i].match = matches[i];
                exact += matches[i].level == vynl::MatchLevel::exact;
                probable += matches[i].level == vynl::MatchLevel::probable;
            }
            safe->trackBox_.repaint();
            safe->status(juce::String(matches.size()) + " canciones: " + juce::String(exact) + " en tu disco, "
                         + juce::String(probable) + utf8(" en otra versión"));
            safe->updateButtons();
        });
    });
}

void SourcesComponent::loadRow(int index) {
    if (!juce::isPositiveAndBelow(index, rows_.size()) || library_ == nullptr || !onLoad) return;
    const auto& match = rows_[static_cast<size_t>(index)].match;
    if (match.index >= 0) onLoad(library_->collection.tracks[static_cast<size_t>(match.index)].file);
}

void SourcesComponent::updateButtons() {
    const bool remoteView = current_ != local;
    const bool connected = remoteView && remote().session().connected();
    const bool form = remoteView && !connected;
    const int row = trackBox_.getSelectedRow();
    const bool selected = juce::isPositiveAndBelow(row, rows_.size());

    playlistBox_.setVisible(connected);
    trackBox_.setVisible(!form);
    load_.setVisible(!form);
    load_.setEnabled(selected && rows_[static_cast<size_t>(row)].match.index >= 0);
    load_.setButtonText(selected && rows_[static_cast<size_t>(row)].match.level == vynl::MatchLevel::probable
                            ? utf8("Cargar la otra versión") : utf8("Cargar en el deck"));
    open_.setVisible(connected);
    open_.setButtonText(remoteView ? "Abrir en " + remote().session().config().service : juce::String());
    open_.setEnabled(selected && isServicePage(rows_[static_cast<size_t>(row)].track.url));
    disconnect_.setVisible(connected);
    search_.setVisible(!form && (!remoteView || remote().canSearch()));
    search_.setTextToShowWhenEmpty(remoteView ? "Buscar en SoundCloud" : "Buscar en tus archivos", theme::dimText);
    for (auto* c : std::initializer_list<juce::Component*>{&help_, &redirect_, &copy_, &clientId_, &connect_, &portal_})
        c->setVisible(form);
    clientSecret_.setVisible(form && remote().session().config().needsSecret);
    connect_.setButtonText(busy_ ? "Cancelar" : "Conectar");
    for (auto* c : {&clientId_, &clientSecret_}) c->setEnabled(!busy_);
}

void SourcesComponent::status(const juce::String& text, bool isError) {
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, isError ? theme::error : theme::dimText);
}

void SourcesComponent::lookAndFeelChanged() {
    clientId_.setTextToShowWhenEmpty("Client ID", theme::dimText);
    clientSecret_.setTextToShowWhenEmpty("Client Secret", theme::dimText);
    for (auto* editor : {&search_, &clientId_, &clientSecret_}) editor->applyColourToAllText(theme::text);
    status(status_.getText());
    updateButtons();
}

void SourcesComponent::paint(juce::Graphics& g) { g.fillAll(theme::panel); }

void SourcesComponent::resized() {
    auto area = getLocalBounds();
    auto top = area.removeFromTop(44);
    for (auto& tab : tabs_) {
        tab.setBounds(top.removeFromLeft(112));
        top.removeFromLeft(1);
    }
    disconnect_.setBounds(top.removeFromRight(120));
    if (search_.isVisible()) search_.setBounds(top.removeFromRight(std::min(300, top.getWidth() / 2)).reduced(4));
    status_.setBounds(top.reduced(8, 0));
    area.removeFromTop(1);

    // Formulario de conexión
    auto form = area.reduced(16, 12);
    form.setWidth(std::min(720, form.getWidth()));
    help_.setBounds(form.removeFromTop(100));
    auto line = form.removeFromTop(44);
    portal_.setBounds(line.removeFromLeft(200));
    line.removeFromLeft(8);
    copy_.setBounds(line.removeFromRight(90));
    redirect_.setBounds(line);
    form.removeFromTop(8);
    line = form.removeFromTop(44);
    connect_.setBounds(line.removeFromRight(120));
    line.removeFromRight(8);
    if (clientSecret_.isVisible()) {
        clientSecret_.setBounds(line.removeFromRight(line.getWidth() / 2));
        line.removeFromRight(8);
    }
    clientId_.setBounds(line);

    // Listas
    auto actions = area.removeFromBottom(44);
    load_.setBounds(actions.removeFromRight(200));
    actions.removeFromRight(1);
    open_.setBounds(actions.removeFromRight(180));
    area.removeFromBottom(1);
    if (playlistBox_.isVisible()) {
        playlistBox_.setBounds(area.removeFromLeft(std::min(260, area.getWidth() / 3)));
        area.removeFromLeft(1);
    }
    trackBox_.setBounds(area);
}
