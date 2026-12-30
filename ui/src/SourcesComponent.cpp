#include "SourcesComponent.h"
#include <cmath>
#include "Theme.h"
#include "services/ServiceError.h"
#include "vynl/Key.h"

namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

constexpr int kLoadCell = 46; // zona táctil de A y de B en cada fila

juce::String duration(double seconds) {
    const int s = juce::roundToInt(seconds);
    return s > 0 ? juce::String(s / 60) + ":" + juce::String(s % 60).paddedLeft('0', 2) : juce::String();
}

juce::String songs(size_t count) { return juce::String(count) + (count == 1 ? utf8(" canción") : juce::String(" canciones")); }

// Las direcciones vienen del servicio: solo se abren si son páginas suyas.
bool isServicePage(const juce::String& url) {
    return url.startsWith("https://open.spotify.com/") || url.startsWith("https://soundcloud.com/");
}
}

SourcesComponent::SourcesComponent(Services services, const juce::File& collection, const juce::File& music)
    : services_(std::move(services)) {
    const char* names[] = {"Archivos", "Spotify", "SoundCloud"};
    for (int i = 0; i < 3; ++i) {
        tabs_[i].setButtonText(names[i]);
        tabs_[i].setWantsKeyboardFocus(false);
        tabs_[i].onClick = [this, i] { select(static_cast<Source>(i)); };
        addAndMakeVisible(tabs_[i]);
    }

    const char* fields[] = {"Todo", "Título", "Artista"};
    for (int i = 0; i < 3; ++i) {
        fields_[i].setButtonText(utf8(fields[i]));
        fields_[i].setTitle(utf8(i == 0 ? "Buscar en título y artista" : i == 1 ? "Buscar solo en el título" : "Buscar solo en el artista"));
        fields_[i].setToggleState(i == 0, juce::dontSendNotification);
        fields_[i].onClick = [this, i] {
            for (int k = 0; k < 3; ++k) fields_[k].setToggleState(k == i, juce::dontSendNotification);
            filterLocal();
        };
        addChildComponent(fields_[i]);
    }
    clear_.setButtonText(utf8("×"));
    clear_.setTitle(utf8("Borrar la búsqueda"));
    clear_.onClick = [this] { clearSearch(); };
    addChildComponent(clear_);

    playlistModel_.count = [this] { return static_cast<int>(current_ == local ? visibleFolders_.size() : playlists_.size()); };
    playlistModel_.name = [this](int row) {
        if (current_ == local) {
            if (!juce::isPositiveAndBelow(row, visibleFolders_.size()) || library_ == nullptr) return juce::String();
            const int f = visibleFolders_[static_cast<size_t>(row)];
            if (f == kHistory) return juce::String("Historial");
            if (f <= kSession) return history_->sessions()[static_cast<size_t>(sessionOf(f))].entries.front().time.formatted("%d/%m/%Y, %H:%M");
            return f < 0 ? juce::String("Todas") : utf8(library_->folders[static_cast<size_t>(f)].name.c_str());
        }
        return juce::isPositiveAndBelow(row, playlists_.size()) ? playlists_[static_cast<size_t>(row)].name : juce::String();
    };
    playlistModel_.selected = [this](int row) { if (row >= 0 && current_ != local) openPlaylist(row); };
    playlistModel_.clicked = [this](int row, const juce::MouseEvent&) { if (current_ == local) openFolder(row); };
    playlistModel_.activated = [](int) {};
    playlistModel_.draw = [this](int row, juce::Graphics& g, int w, int h, bool on) {
        if (current_ == local) return drawFolder(row, g, w, h, on);
        if (!juce::isPositiveAndBelow(row, playlists_.size())) return;
        const auto& list = playlists_[static_cast<size_t>(row)];
        g.fillAll(on ? theme::text : theme::background);
        g.setColour(on ? juce::Colours::black : theme::text);
        g.setFont(theme::body(14.0f));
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
    trackModel_.activated = [this](int row) { loadRow(row, 0); };
    trackModel_.draw = [this](int row, juce::Graphics& g, int w, int h, bool on) { drawTrack(row, g, w, h, on); };
    trackModel_.dragged = [this](int row) { return dragDescription(row); };
    trackModel_.clicked = [this](int row, const juce::MouseEvent& e) {
        const int fromRight = trackBox_.getVisibleRowWidth() - e.x;
        if (fromRight < 2 * kLoadCell) loadRow(row, fromRight < kLoadCell ? 1 : 0);
    };
    playlistBox_.setModel(&playlistModel_);
    trackBox_.setModel(&trackModel_);
    playlistBox_.setTitle("Listas");
    trackBox_.setTitle("Canciones");
    playlistBox_.setRowHeight(40);
    trackBox_.setRowHeight(40);

    search_.setTitle("Buscar");
    clientId_.setTitle("Client ID");
    clientSecret_.setTitle("Client Secret");
    clientSecret_.setPasswordCharacter(static_cast<juce::juce_wchar>(0x2022));
    for (auto* editor : {&search_, &clientId_, &clientSecret_}) {
        editor->setFont(theme::body(15.0f));
        editor->setJustification(juce::Justification::centredLeft);
    }
    search_.onTextChange = [this] { if (current_ == local) filterLocal(); };
    search_.onReturnKey = [this] { current_ == local ? enterList() : search(); };
    search_.onEscapeKey = [this] { clearSearch(); trackBox_.grabKeyboardFocus(); };
    searchKeys_.pressed = [this](const juce::KeyPress& key) {
        if (key != juce::KeyPress::downKey) return false;
        enterList();
        return true;
    };
    search_.addKeyListener(&searchKeys_);
    clientId_.onReturnKey = clientSecret_.onReturnKey = [this] { connect(); };

    compatible_.setClickingTogglesState(true);
    compatible_.onClick = [this] { filterLocal(); };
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
    redirect_.setFont(theme::strong(15.0f));

    for (auto* c : std::initializer_list<juce::Component*>{&playlistBox_, &trackBox_, &search_, &clientId_, &clientSecret_,
             &status_, &help_, &redirect_, &compatible_, &open_, &connect_, &disconnect_, &portal_, &copy_})
        addChildComponent(c);
    status_.setVisible(true);
    lookAndFeelChanged();
    select(local);
    collectionFile_ = collection;
    loadLibrary(collection, music);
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

void SourcesComponent::loadLibrary(const juce::File& file, const juce::File& music) {
    diskPool_.addJob([safe = SafePointer(this), file, music] {
        auto library = std::make_shared<Library>();
        juce::String error;
        try {
            if (file == juce::File()) throw ServiceError(utf8("No se ha encontrado ninguna colección de Traktor."));
            library->collection = traktor::read(file);
        } catch (const ServiceError& e) {
            error = e.text();
        }
        addFolder(library->collection, music);
        if (!library->collection.tracks.empty()) error.clear();
        std::vector<std::vector<std::string>> paths;
        std::vector<std::string> folderNames;
        for (const auto& t : library->collection.tracks) {
            const auto parent = t.file.getParentDirectory();
            juce::StringArray parts;
            if (music != juce::File() && (parent == music || parent.isAChildOf(music))) {
                if (parent != music) parts.addTokens(parent.getRelativePathFrom(music).replaceCharacter('\\', '/'), "/", "");
            } else {
                parts.add("Otras carpetas");
                parts.add(parent.getFileName());
            }
            std::vector<std::string> path;
            for (const auto& part : parts) path.push_back(part.toStdString());
            folderNames.push_back(parts.joinIntoString(" ").toStdString());
            paths.push_back(std::move(path));
        }
        for (size_t i = 0; i < library->collection.tracks.size(); ++i) library->byPath[library->collection.tracks[i].file.getFullPathName()] = static_cast<int>(i);
        library->folders = vynl::buildFolders(paths);
        std::vector<vynl::TrackInfo> infos;
        for (const auto& t : library->collection.tracks) {
            infos.push_back({t.title.toStdString(), t.artist.toStdString(), t.seconds});
        }
        library->index = std::make_unique<vynl::SearchIndex>(infos, folderNames);
        library->matcher = std::make_unique<vynl::LocalMatcher>(infos);
        juce::MessageManager::callAsync([safe, library, error] {
            if (safe == nullptr) return;
            safe->library_ = library;
            if (safe->current_ != local) return safe->matchRows();
            safe->showFolders();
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
    playlistBox_.setTitle(source == local ? "Carpetas" : "Listas");
    playlistBox_.deselectAllRows();
    showFolders();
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

void SourcesComponent::focusSearch() {
    if (!search_.isVisible()) select(local);
    search_.grabKeyboardFocus();
    search_.selectAll();
}

void SourcesComponent::clearSearch() {
    search_.setText({}, false);
    if (current_ == local) filterLocal();
    else updateButtons();
}

// Del cuadro de búsqueda a la primera canción; Intro la carga entonces en A.
void SourcesComponent::enterList() {
    if (rows_.empty()) return;
    trackBox_.grabKeyboardFocus();
    trackBox_.selectRow(0);
}

bool SourcesComponent::expandable(int f) const {
    if (f < 0) return f == kHistory;
    const auto next = static_cast<size_t>(f) + 1;
    return next < library_->folders.size() && library_->folders[next].parent == f;
}

// Primer nivel siempre a la vista; lo de dentro, solo de las carpetas abiertas.
void SourcesComponent::showFolders() {
    visibleFolders_.clear();
    int selected = 0;
    if (current_ == local && library_ != nullptr) {
        visibleFolders_.push_back(kAll);
        if (history_ != nullptr && !history_->sessions().empty()) {
            const auto add = [&](int f) {
                if (f == folder_) selected = static_cast<int>(visibleFolders_.size());
                visibleFolders_.push_back(f);
            };
            add(kHistory);
            if (openFolders_.count(kHistory) != 0)
                for (int s = 0; s < static_cast<int>(history_->sessions().size()); ++s) add(kSession - s);
        }
        for (int f = 0; f < static_cast<int>(library_->folders.size()); ++f) {
            bool visible = true;
            for (int up = library_->folders[static_cast<size_t>(f)].parent; up >= 0; up = library_->folders[static_cast<size_t>(up)].parent)
                visible = visible && openFolders_.count(up) != 0;
            if (!visible) continue;
            if (f == folder_) selected = static_cast<int>(visibleFolders_.size());
            visibleFolders_.push_back(f);
        }
    }
    playlistBox_.updateContent();
    if (!visibleFolders_.empty()) playlistBox_.selectRow(selected, true);
    playlistBox_.repaint();
}

void SourcesComponent::openFolder(int row) {
    if (!juce::isPositiveAndBelow(row, visibleFolders_.size())) return;
    const int f = visibleFolders_[static_cast<size_t>(row)];
    if (expandable(f)) {
        // El primer toque la abre; el segundo, con ella ya elegida, la cierra.
        if (openFolders_.count(f) == 0) openFolders_.insert(f);
        else if (f == folder_) openFolders_.erase(f);
    }
    chooseFolder(f);
}

void SourcesComponent::drawFolder(int row, juce::Graphics& g, int w, int h, bool on) {
    if (!juce::isPositiveAndBelow(row, visibleFolders_.size()) || library_ == nullptr) return;
    const int f = visibleFolders_[static_cast<size_t>(row)];
    const auto* folder = f >= 0 ? &library_->folders[static_cast<size_t>(f)] : nullptr;
    const auto ink = on ? juce::Colours::black : theme::text, dim = on ? juce::Colours::black : theme::dimText;
    g.fillAll(on ? theme::text : theme::background);
    if (on && marked(true)) {
        g.setColour(theme::cue);
        g.fillRect(0, 0, 6, h);
    }
    const int session = sessionOf(f);
    const int left = 12 + (folder != nullptr ? folder->depth * 18 : f <= kSession ? 18 : 0);
    if (expandable(f)) {
        const float x = static_cast<float>(left) + 4.0f, y = 0.5f * static_cast<float>(h);
        juce::Path arrow;
        if (openFolders_.count(f) != 0) arrow.addTriangle(x - 5.0f, y - 3.0f, x + 5.0f, y - 3.0f, x, y + 4.0f);
        else arrow.addTriangle(x - 3.0f, y - 5.0f, x + 4.0f, y, x - 3.0f, y + 5.0f);
        g.setColour(dim);
        g.fillPath(arrow);
    }
    const int text = left + 16;
    g.setColour(ink);
    g.setFont(f > kSession && (folder == nullptr || folder->depth == 0) ? theme::strong(14.0f) : theme::body(14.0f));
    g.drawText(playlistModel_.name(row), text, 0, w - text - 56, h, juce::Justification::centredLeft);
    g.setColour(dim);
    g.setFont(theme::body(13.0f));
    g.drawText(juce::String(session >= 0 ? history_->sessions()[static_cast<size_t>(session)].entries.size() : folder != nullptr ? folder->tracks.size() : library_->collection.tracks.size()), w - 56, 0, 44, h, juce::Justification::centredRight);
}

juce::var SourcesComponent::dragDescription(int row) const {
    const auto* track = localTrack(row);
    if (track == nullptr) return {};
    // Con el dedo, en vertical se desplaza la lista: solo se coge la canción moviéndola de lado.
    if (const auto* source = juce::Desktop::getInstance().getDraggingMouseSource(0); source != nullptr && source->isTouch()) {
        const auto moved = source->getScreenPosition() - source->getLastMouseDownPosition();
        if (std::abs(moved.x) < 24.0f || std::abs(moved.x) < 1.5f * std::abs(moved.y)) return {};
    }
    return "vynl:" + track->file.getFullPathName();
}

juce::ScaledImage SourcesComponent::TrackList::createSnapshotOfRows(const juce::SparseSet<int>& rows, int& x, int& y) {
    const auto name = rows.isEmpty() ? juce::String() : getListBoxModel()->getNameForRow(rows[0]);
    const auto at = getMouseXYRelative();
    x = at.x + 14; // junto al cursor, sin taparlo
    y = at.y + 10;
    juce::Image image(juce::Image::ARGB, 280 * 2, 34 * 2, true);
    juce::Graphics g(image);
    g.addTransform(juce::AffineTransform::scale(2.0f));
    g.fillAll(theme::text);
    g.setColour(juce::Colours::black);
    g.setFont(theme::strong(14.0f));
    g.drawText(name, 10, 0, 260, 34, juce::Justification::centredLeft);
    return {image, 2.0};
}

void SourcesComponent::filterLocal() {
    if (library_ == nullptr) return;
    const auto field = fields_[1].getToggleState() ? vynl::SearchField::title
                     : fields_[2].getToggleState() ? vynl::SearchField::artist : vynl::SearchField::any;
    const auto typed = search_.getText().trim();
    const auto found = library_->index->find(typed.toStdString(), field);
    rows_.clear();
    const auto& tracks = library_->collection.tracks;
    const auto near = reference && compatible_.getToggleState() ? reference() : Reference{};
    if (compatible_.getToggleState() && near.bpm <= 0.0) {
        compatible_.setToggleState(false, juce::dontSendNotification);
        return status(utf8("Carga antes un track con BPM para buscar compatibles"), true);
    }
    const std::vector<int>* inside = juce::isPositiveAndBelow(folder_, library_->folders.size()) ? &library_->folders[static_cast<size_t>(folder_)].tracks : nullptr;
    int elsewhere = 0;
    const auto fits = [&](const LocalTrack& t) { return near.bpm <= 0.0 || (vynl::compatible(near.key, t.key) && std::abs(bpmOf(t) / near.bpm - 1.0) <= 0.06); };
    const int session = history_ != nullptr && !history_->sessions().empty() ? sessionOf(folder_) : -1;
    if (session >= 0) { // en el orden en que sonaron
        const std::set<int> wanted(found.rows.begin(), found.rows.end());
        for (const auto& e : history_->sessions()[static_cast<size_t>(session)].entries) {
            const auto it = library_->byPath.find(e.file.getFullPathName());
            const int row = it != library_->byPath.end() ? it->second : -1;
            if (row < 0 ? typed.isNotEmpty() || near.bpm > 0.0 : wanted.count(row) == 0 || !fits(tracks[static_cast<size_t>(row)])) continue;
            rows_.push_back({{e.title, e.artist, {}, row >= 0 ? tracks[static_cast<size_t>(row)].seconds : 0.0, true},
                             e.time.formatted("%H:%M"), {row >= 0 ? vynl::MatchLevel::exact : vynl::MatchLevel::none, row}});
        }
    } else for (const int row : found.rows) {
        if (inside != nullptr && !std::binary_search(inside->begin(), inside->end(), row)) {
            ++elsewhere;
            continue;
        }
        const auto i = static_cast<size_t>(row);
        if (!fits(tracks[i])) continue;
        rows_.push_back({{tracks[i].title, tracks[i].artist, {}, tracks[i].seconds, true}, {},
                         {vynl::MatchLevel::exact, row}});
    }
    trackBox_.deselectAllRows();
    trackBox_.updateContent();
    trackBox_.repaint();
    trackBox_.scrollToEnsureRowIsOnscreen(0);
    auto text = songs(rows_.size());
    if (rows_.empty() && typed.isNotEmpty()) text = elsewhere > 0 ? utf8("Nada en esta carpeta; ") + juce::String(elsewhere) + " en las otras" : juce::String("Nada con ese nombre");
    else if (found.approximate) text << (rows_.size() == 1 ? " parecida" : " parecidas");
    if (const int missing = library_->collection.missing; missing > 0 && typed.isEmpty() && inside == nullptr && session < 0 && near.bpm <= 0.0)
        text << utf8(". Otras ") << missing << utf8(" de Traktor ya no están en el disco");
    status(text);
    updateButtons();
}

void SourcesComponent::setRows(std::vector<RemoteTrack> tracks) {
    rows_.clear();
    for (auto& t : tracks) rows_.push_back({std::move(t), {}});
    trackBox_.deselectAllRows();
    trackBox_.updateContent();
    trackBox_.repaint();
    status(songs(rows_.size()));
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
            safe->status(songs(matches.size()) + ": " + juce::String(exact) + " en tu disco, "
                         + juce::String(probable) + utf8(" en otra versión"));
            safe->updateButtons();
        });
    });
}

const LocalTrack* SourcesComponent::localTrack(int index) const {
    if (!juce::isPositiveAndBelow(index, rows_.size()) || library_ == nullptr) return nullptr;
    const auto& match = rows_[static_cast<size_t>(index)].match;
    return match.index >= 0 ? &library_->collection.tracks[static_cast<size_t>(match.index)] : nullptr;
}

void SourcesComponent::loadRow(int index, int deck) {
    if (const auto* track = localTrack(index); track != nullptr && onLoad) onLoad(deck, *track);
}

namespace {
bool step(juce::ListBox& box, int rows) {
    const int count = box.getListBoxModel()->getNumRows(), now = box.getSelectedRow();
    if (!box.isVisible() || count == 0) return false;
    box.selectRow(now < 0 ? 0 : juce::jlimit(0, count - 1, now + rows));
    return true;
}
}

void SourcesComponent::navigate(bool folders) {
    navigating_ = true;
    inFolders_ = folders && playlistBox_.isVisible();
    playlistBox_.repaint();
    trackBox_.repaint();
}

void SourcesComponent::moveSelection(int rows) {
    navigate(inFolders_);
    if (!inFolders_) step(trackBox_, rows);
    else if (current_ != local) step(playlistBox_, rows);
    else if (!visibleFolders_.empty()) {
        const auto now = std::find(visibleFolders_.begin(), visibleFolders_.end(), folder_) - visibleFolders_.begin();
        const int last = static_cast<int>(visibleFolders_.size()) - 1;
        if (const int next = juce::jlimit(0, last, static_cast<int>(now) + rows); visibleFolders_[static_cast<size_t>(next)] != folder_)
            chooseFolder(visibleFolders_[static_cast<size_t>(next)]);
    }
}

void SourcesComponent::folderOut() {
    if (!inFolders_ || current_ != local) return navigate(true);
    if (folder_ == kAll || library_ == nullptr) return;
    if (openFolders_.erase(folder_) != 0) return showFolders();
    chooseFolder(parentOf(folder_)); // -1 = todas
}

void SourcesComponent::folderIn() {
    if (inFolders_ && current_ == local && library_ != nullptr && expandable(folder_) && openFolders_.insert(folder_).second)
        return showFolders();
    navigate(false);
    if (trackBox_.getSelectedRow() < 0) step(trackBox_, 0);
}

void SourcesComponent::chooseFolder(int folder) {
    folder_ = folder;
    showFolders();
    filterLocal();
}

void SourcesComponent::setMusic(const juce::File& music) {
    folder_ = -1;
    openFolders_.clear();
    showFolders();
    loadLibrary(collectionFile_, music);
}

LocalTrack SourcesComponent::describe(const juce::File& file) const {
    if (library_ != nullptr)
        if (const auto it = library_->byPath.find(file.getFullPathName()); it != library_->byPath.end()) return library_->collection.tracks[static_cast<size_t>(it->second)];
    LocalTrack track;
    track.file = file;
    return track;
}

void SourcesComponent::setHistory(const History& history) {
    // Al empezar una sesión nueva, las anteriores bajan un puesto.
    const auto before = history_ != nullptr ? sessionCount_ : history.sessions().size();
    const bool shifted = history.sessions().size() > before && folder_ <= kSession;
    history_ = &history;
    sessionCount_ = history.sessions().size();
    if (shifted) --folder_;
    if (current_ != local || library_ == nullptr) return;
    showFolders();
    if (sessionOf(folder_) == 0) filterLocal();
    trackBox_.repaint();
}

void SourcesComponent::setBpm(const juce::File& file, double bpm) {
    bpms_[file.getFullPathName()] = bpm;
    trackBox_.repaint();
}

double SourcesComponent::bpmOf(const LocalTrack& track) const {
    if (bpms_.empty()) return track.bpm;
    const auto it = bpms_.find(track.file.getFullPathName());
    return it != bpms_.end() ? it->second : track.bpm;
}

void SourcesComponent::setLoaded(const LocalTrack* a, const LocalTrack* b) {
    loaded_ = {a != nullptr ? a->file : juce::File(), b != nullptr ? b->file : juce::File()};
    trackBox_.repaint();
}

// Anchos de las columnas de la derecha, contando desde A y B.
namespace {
struct Columns {
    int title, artist, status, bpm, key, time, genre, end; // posición izquierda de cada una
};
Columns columnsFor(int width, bool remote) {
    Columns c{};
    c.end = width - 2 * kLoadCell - 2;
    c.genre = remote || width < 1100 ? c.end : c.end - 190;
    c.time = c.genre - 62;
    c.key = c.time - 50;
    c.bpm = c.key - 72;
    c.status = remote ? c.bpm - 104 : c.bpm;
    c.title = 14;
    c.artist = c.title + (c.status - c.title) * 58 / 100;
    return c;
}
}

void SourcesComponent::drawTrack(int index, juce::Graphics& g, int w, int h, bool on) {
    if (!juce::isPositiveAndBelow(index, rows_.size())) return;
    const auto& row = rows_[static_cast<size_t>(index)];
    const auto* track = localTrack(index);
    const auto level = row.match.level;
    const auto c = columnsFor(w, current_ != local);
    g.fillAll(on ? theme::control : index % 2 == 0 ? theme::background : theme::cell);
    if (on && marked(false)) {
        g.setColour(theme::cue);
        g.fillRect(0, 0, 6, h);
    }
    const auto text = [&](const juce::String& value, int left, int right, juce::Colour colour, const juce::Font& font) {
        g.setColour(colour);
        g.setFont(font);
        g.drawText(value, left, 0, right - left - 10, h, juce::Justification::centredLeft);
    };
    int left = c.title;
    if (row.when.isNotEmpty()) {
        text(row.when, left, left + 60, theme::dimText, theme::body(14.0f));
        left += 52;
    }
    for (size_t d = 0; d < 2; ++d) {
        if (track == nullptr || loaded_[d] != track->file) continue;
        const juce::Rectangle<int> badge(left, (h - 17) / 2, 17, 17);
        g.setColour(theme::decks[d].main);
        g.fillRect(badge);
        g.setColour(juce::Colours::black);
        g.setFont(theme::strong(12.0f));
        g.drawText(d == 0 ? "A" : "B", badge, juce::Justification::centred);
        left += 23;
    }
    // Lo que ya ha sonado hoy queda apagado, para no repetir.
    const bool played = track != nullptr && row.when.isEmpty() && history_ != nullptr && history_->playedNow(track->file);
    text(row.track.title, left, c.artist, (track != nullptr || current_ == local) && !played ? theme::text : theme::dimText, theme::strong(14.0f));
    text(row.track.artist, c.artist, c.status, theme::dimText, theme::body(14.0f));
    if (current_ != local && library_ != nullptr) {
        const bool found = level == vynl::MatchLevel::exact, maybe = level == vynl::MatchLevel::probable;
        text(found ? "En tu disco" : maybe ? utf8("Otra versión") : "No la tienes", c.status, c.bpm,
             found ? theme::play : maybe ? theme::cue : theme::dimText, theme::body(13.0f));
    }
    if (track != nullptr) {
        const double bpm = bpmOf(*track);
        text(bpm > 0.0 ? juce::String(bpm, 1) : juce::String(), c.bpm, c.key, theme::text, theme::body(14.0f));
        text(juce::String(vynl::camelot(track->key)), c.key, c.time, theme::text, theme::body(14.0f));
        if (c.genre < c.end) text(track->genre, c.genre, c.end, theme::dimText, theme::body(13.0f));
    }
    text(duration(row.track.seconds), c.time, c.genre, theme::dimText, theme::body(14.0f));
    if (track == nullptr) return;
    for (int d = 0; d < 2; ++d) {
        const juce::Rectangle<int> cell(w - (2 - d) * kLoadCell, 0, kLoadCell - 1, h - 1);
        g.setColour(theme::cell);
        g.fillRect(cell);
        g.setColour(theme::decks[static_cast<size_t>(d)].main);
        g.setFont(theme::strong(15.0f));
        g.drawText(d == 0 ? "A" : "B", cell, juce::Justification::centred);
    }
}

void SourcesComponent::updateButtons() {
    const bool remoteView = current_ != local;
    const bool connected = remoteView && remote().session().connected();
    const bool form = remoteView && !connected;
    const int row = trackBox_.getSelectedRow();
    const bool selected = juce::isPositiveAndBelow(row, rows_.size());

    playlistBox_.setVisible(connected || !remoteView);
    trackBox_.setVisible(!form);
    compatible_.setVisible(!remoteView);
    open_.setVisible(connected);
    open_.setButtonText(remoteView ? "Abrir en " + remote().session().config().service : juce::String());
    open_.setEnabled(selected && isServicePage(rows_[static_cast<size_t>(row)].track.url));
    disconnect_.setVisible(connected);
    search_.setVisible(!form && (!remoteView || remote().canSearch()));
    search_.setTextToShowWhenEmpty(remoteView ? "Buscar en SoundCloud"
        : utf8(fields_[1].getToggleState() ? "Buscar un título" : fields_[2].getToggleState() ? "Buscar un artista" : "Buscar título o artista"), theme::dimText);
    search_.repaint();
    clear_.setVisible(search_.isVisible() && !search_.isEmpty());
    for (auto& f : fields_) f.setVisible(!remoteView);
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

void SourcesComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::panel);
    if (search_.isVisible()) {
        const auto c = lens_.toFloat().getCentre();
        g.setColour(theme::dimText);
        g.drawEllipse(c.x - 7.0f, c.y - 7.0f, 10.0f, 10.0f, 1.8f);
        g.drawLine(c.x + 1.8f, c.y + 1.8f, c.x + 7.0f, c.y + 7.0f, 2.2f);
    }
    if (!trackBox_.isVisible()) return;
    g.setColour(theme::background);
    g.fillRect(header_);
    const auto c = columnsFor(trackBox_.getVisibleRowWidth(), current_ != local);
    g.setColour(theme::dimText);
    g.setFont(theme::label(11.5f));
    const auto caption = [&](const char* text, int left) {
        g.drawText(utf8(text), header_.getX() + left, header_.getY(), 120, header_.getHeight(), juce::Justification::centredLeft);
    };
    caption("Título", c.title);
    caption("Artista", c.artist);
    caption("BPM", c.bpm);
    caption("Tono", c.key);
    caption("Dur.", c.time);
    if (c.genre < c.end) caption("Género", c.genre);
}

void SourcesComponent::resized() {
    auto area = getLocalBounds();
    auto top = area.removeFromTop(42);
    for (auto& tab : tabs_) {
        tab.setBounds(top.removeFromLeft(104));
        top.removeFromLeft(1);
    }
    for (auto* button : {&disconnect_, &open_, &compatible_}) {
        if (!button->isVisible()) continue;
        button->setBounds(top.removeFromRight(button == &open_ ? 150 : 110));
        top.removeFromRight(1);
    }
    if (search_.isVisible()) {
        lens_ = top.removeFromLeft(34);
        const int filters = fields_[0].isVisible() ? 3 * 65 : 0;
        search_.setBounds(top.removeFromLeft(juce::jlimit(150, 340, top.getWidth() - filters - 230)).reduced(0, 4));
        clear_.setBounds(top.removeFromLeft(38).reduced(1, 4));
        for (auto& f : fields_)
            if (f.isVisible()) {
                f.setBounds(top.removeFromLeft(64));
                top.removeFromLeft(1);
            }
    }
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
    if (playlistBox_.isVisible()) {
        playlistBox_.setBounds(area.removeFromLeft(std::min(240, area.getWidth() / 3)));
        area.removeFromLeft(1);
    }
    header_ = area.removeFromTop(24);
    trackBox_.setBounds(area);
}
