#include "SourcesComponent.h"
#include <cmath>
#include "Theme.h"
#include "vynl/Key.h"

namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

int loadCell() { return theme::size(34, 40, 46); } // zona de A y de B en cada fila

float rowText() { return theme::density == theme::Density::compact ? 12.5f : 14.0f; }

juce::String duration(double seconds) {
    const int s = juce::roundToInt(seconds);
    return s > 0 ? juce::String(s / 60) + ":" + juce::String(s % 60).paddedLeft('0', 2) : juce::String();
}

juce::String songs(size_t count) { return juce::String(count) + (count == 1 ? tr(" canción") : tr(" canciones")); }
}

SourcesComponent::SourcesComponent(const juce::File& collection, const juce::File& music) {
    const char* fields[] = {"Todo", "Título", "Artista"};
    for (int i = 0; i < 3; ++i) {
        fields_[i].setButtonText(tr(fields[i]));
        fields_[i].setTitle(tr(i == 0 ? "Buscar en título y artista" : i == 1 ? "Buscar solo en el título" : "Buscar solo en el artista"));
        fields_[i].setTab();
        fields_[i].setToggleState(i == 0, juce::dontSendNotification);
        fields_[i].onClick = [this, i] {
            for (int k = 0; k < 3; ++k) fields_[k].setToggleState(k == i, juce::dontSendNotification);
            filterLocal();
        };
        addAndMakeVisible(fields_[i]);
    }
    clear_.setButtonText(tr("×"));
    clear_.setTitle(tr("Borrar la búsqueda"));
    clear_.onClick = [this] { clearSearch(); };

    folderModel_.count = [this] { return static_cast<int>(visibleFolders_.size()); };
    folderModel_.name = [this](int row) {
        if (!juce::isPositiveAndBelow(row, visibleFolders_.size()) || library_ == nullptr) return juce::String();
        const int f = visibleFolders_[static_cast<size_t>(row)];
        if (f == kHistory) return tr("Historial");
        if (f <= kSession) return history_->sessions()[static_cast<size_t>(sessionOf(f))].entries.front().time.formatted("%d/%m/%Y, %H:%M");
        if (f < 0) return tr("Todas");
        const auto name = utf8(library_->folders[static_cast<size_t>(f)].name.c_str());
        return library_->folders[static_cast<size_t>(f)].parent < 0 ? tr(name) : name;
    };
    folderModel_.selected = [](int) {};
    folderModel_.clicked = [this](int row, const juce::MouseEvent&) { openFolder(row); };
    folderModel_.activated = [](int) {};
    folderModel_.draw = [this](int row, juce::Graphics& g, int w, int h, bool on) { drawFolder(row, g, w, h, on); };

    trackModel_.count = [this] { return static_cast<int>(rows_.size()); };
    trackModel_.name = [this](int row) {
        if (!juce::isPositiveAndBelow(row, rows_.size())) return juce::String();
        const auto& t = rows_[static_cast<size_t>(row)];
        return t.title + ", " + t.artist;
    };
    trackModel_.selected = [](int) {};
    trackModel_.activated = [this](int row) { loadRow(row, 0); };
    trackModel_.draw = [this](int row, juce::Graphics& g, int w, int h, bool on) { drawTrack(row, g, w, h, on); };
    trackModel_.dragged = [this](int row) { return dragDescription(row); };
    trackModel_.clicked = [this](int row, const juce::MouseEvent& e) {
        const int fromRight = trackBox_.getVisibleRowWidth() - e.x;
        if (fromRight < 2 * loadCell()) loadRow(row, fromRight < loadCell() ? 1 : 0);
    };
    folderBox_.setModel(&folderModel_);
    trackBox_.setModel(&trackModel_);
    folderBox_.setTitle(tr("Carpetas"));
    trackBox_.setTitle(tr("Canciones"));
    densityChanged();

    search_.setTitle(tr("Buscar"));
    search_.setFont(theme::body(15.0f));
    search_.setJustification(juce::Justification::centredLeft);
    search_.onTextChange = [this] { filterLocal(); };
    search_.onReturnKey = [this] { enterList(); };
    search_.onEscapeKey = [this] { clearSearch(); trackBox_.grabKeyboardFocus(); };
    searchKeys_.pressed = [this](const juce::KeyPress& key) {
        if (key != juce::KeyPress::downKey) return false;
        enterList();
        return true;
    };
    search_.addKeyListener(&searchKeys_);
    prepare_.setFillWhenOn([] { return theme::play; });
    prepare_.onClick = [this] {
        if (preparing_) return onPrepareStems({});
        std::vector<juce::File> songs;
        for (int row = 0; row < static_cast<int>(rows_.size()); ++row)
            if (const auto* track = localTrack(row); track != nullptr && !stemsReadyFor(track->file)) songs.push_back(track->file);
        if (songs.empty()) return status(tr("Los stems de esta lista ya están listos"));
        // Cada una tarda casi lo que dura y ocupa unos 30 MB.
        if (songs.size() > 100) return status(tr("Son demasiadas: elige una carpeta o busca hasta quedarte con 100 o menos"), true);
        onPrepareStems(std::move(songs));
    };
    addChildComponent(prepare_);
    compatible_.setClickingTogglesState(true);
    compatible_.onClick = [this] { filterLocal(); };
    addChildComponent(clear_);
    for (auto* c : std::initializer_list<juce::Component*>{&folderBox_, &trackBox_, &search_, &status_, &compatible_}) addAndMakeVisible(c);
    lookAndFeelChanged();
    status(tr("Leyendo la colección de Traktor..."));
    collectionFile_ = collection;
    loadLibrary(collection, music);
}

void SourcesComponent::loadLibrary(const juce::File& file, const juce::File& music) {
    diskPool_.addJob([safe = SafePointer(this), file, music] {
        auto library = std::make_shared<Library>();
        juce::String error;
        try {
            if (file == juce::File()) throw std::runtime_error("No se ha encontrado ninguna colección de Traktor.");
            library->collection = traktor::read(file);
        } catch (const std::runtime_error& e) {
            error = tr(e.what());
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
        juce::MessageManager::callAsync([safe, library, error] {
            if (safe == nullptr) return;
            safe->library_ = library;
            safe->showFolders();
            safe->filterLocal();
            if (error.isNotEmpty()) safe->status(error, true);
        });
    });
}

void SourcesComponent::focusSearch() {
    search_.grabKeyboardFocus();
    search_.selectAll();
}

void SourcesComponent::clearSearch() {
    search_.setText({}, false);
    filterLocal();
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
    if (library_ != nullptr) {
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
    folderBox_.updateContent();
    if (!visibleFolders_.empty()) folderBox_.selectRow(selected, true);
    folderBox_.repaint();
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
    g.setFont(f > kSession && (folder == nullptr || folder->depth == 0) ? theme::strong(rowText()) : theme::body(rowText()));
    g.drawText(folderModel_.name(row), text, 0, w - text - 56, h, juce::Justification::centredLeft);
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
    g.setFont(theme::strong(rowText()));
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
        return status(tr("Carga antes un track con BPM para buscar compatibles"), true);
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
            rows_.push_back({e.title, e.artist, row >= 0 ? tracks[static_cast<size_t>(row)].seconds : 0.0, e.time.formatted("%H:%M"), row});
        }
    } else for (const int row : found.rows) {
        if (inside != nullptr && !std::binary_search(inside->begin(), inside->end(), row)) {
            ++elsewhere;
            continue;
        }
        const auto i = static_cast<size_t>(row);
        if (!fits(tracks[i])) continue;
        rows_.push_back({tracks[i].title, tracks[i].artist, tracks[i].seconds, {}, row});
    }
    trackBox_.deselectAllRows();
    trackBox_.updateContent();
    trackBox_.repaint();
    trackBox_.scrollToEnsureRowIsOnscreen(0);
    auto text = songs(rows_.size());
    if (rows_.empty() && typed.isNotEmpty()) text = elsewhere > 0 ? tr("Nada en esta carpeta; ") + juce::String(elsewhere) + tr(" en las otras") : tr("Nada con ese nombre");
    else if (found.approximate) text << tr(rows_.size() == 1 ? " parecida" : " parecidas");
    if (const int missing = library_->collection.missing; missing > 0 && typed.isEmpty() && inside == nullptr && session < 0 && near.bpm <= 0.0)
        text << tr(". Otras ") << missing << tr(" de Traktor ya no están en el disco");
    status(text);
    updateSearch();
}

const LocalTrack* SourcesComponent::localTrack(int index) const {
    if (!juce::isPositiveAndBelow(index, rows_.size()) || library_ == nullptr) return nullptr;
    const int found = rows_[static_cast<size_t>(index)].index;
    return found >= 0 ? &library_->collection.tracks[static_cast<size_t>(found)] : nullptr;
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
    inFolders_ = folders && folderBox_.isVisible();
    folderBox_.repaint();
    trackBox_.repaint();
}

void SourcesComponent::moveSelection(int rows) {
    navigate(inFolders_);
    if (!inFolders_) step(trackBox_, rows);
    else if (!visibleFolders_.empty()) {
        const auto now = std::find(visibleFolders_.begin(), visibleFolders_.end(), folder_) - visibleFolders_.begin();
        const int last = static_cast<int>(visibleFolders_.size()) - 1;
        if (const int next = juce::jlimit(0, last, static_cast<int>(now) + rows); visibleFolders_[static_cast<size_t>(next)] != folder_)
            chooseFolder(visibleFolders_[static_cast<size_t>(next)]);
    }
}

void SourcesComponent::folderOut() {
    if (!inFolders_) return navigate(true);
    if (folder_ == kAll || library_ == nullptr) return;
    if (openFolders_.erase(folder_) != 0) return showFolders();
    chooseFolder(parentOf(folder_)); // -1 = todas
}

void SourcesComponent::folderIn() {
    if (inFolders_ && library_ != nullptr && expandable(folder_) && openFolders_.insert(folder_).second)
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
    if (library_ == nullptr) return;
    showFolders();
    if (sessionOf(folder_) == 0) filterLocal();
    trackBox_.repaint();
}

void SourcesComponent::setPreparing(int done, int total) {
    preparing_ = total > 0;
    prepare_.setToggleState(preparing_, juce::dontSendNotification);
    prepare_.setButtonText(preparing_ ? tr("Parar ") + juce::String(done + 1) + "/" + juce::String(total) : tr("Preparar stems"));
}

bool SourcesComponent::stemsReadyFor(const juce::File& file) {
    if (!hasStems) return false;
    const auto [it, added] = stemsKnown_.try_emplace(file.getFullPathName(), false);
    if (added) it->second = hasStems(file);
    return it->second;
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
Columns columnsFor(int width) {
    Columns c{};
    c.end = width - 2 * loadCell() - 2;
    c.genre = width < 960 ? c.end : c.end - 150;
    c.time = c.genre - 58;
    c.key = c.time - 46;
    c.bpm = c.key - 58;
    c.title = 14;
    c.artist = c.title + (c.bpm - c.title) * 58 / 100;
    return c;
}
}

void SourcesComponent::drawTrack(int index, juce::Graphics& g, int w, int h, bool on) {
    if (!juce::isPositiveAndBelow(index, rows_.size())) return;
    const auto& row = rows_[static_cast<size_t>(index)];
    const auto* track = localTrack(index);
    const auto c = columnsFor(w);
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
        text(row.when, left, left + 60, theme::dimText, theme::body(rowText()));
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
    const bool played = track != nullptr && row.when.isEmpty() && dimPlayed_ && history_ != nullptr && history_->playedNow(track->file);
    text(row.title, left, c.artist, !played && track != nullptr ? theme::text : theme::dimText, theme::strong(rowText()));
    text(row.artist, c.artist, c.bpm - 24, theme::dimText, theme::body(rowText()));
    if (track != nullptr && stemsReadyFor(track->file)) {
        const juce::Rectangle<int> badge(c.bpm - 28, (h - 15) / 2, 15, 15);
        g.setColour(theme::high);
        g.fillRect(badge);
        g.setColour(theme::text);
        g.setFont(theme::label(10.5f));
        g.drawText("S", badge, juce::Justification::centred);
    }
    if (track != nullptr) {
        const double bpm = bpmOf(*track);
        text(bpm > 0.0 ? juce::String(bpm, 1) : juce::String(), c.bpm, c.key, theme::text, theme::body(rowText()));
        text(juce::String(vynl::camelot(track->key)), c.key, c.time, theme::text, theme::body(rowText()));
        if (c.genre < c.end) text(track->genre, c.genre, c.end, theme::dimText, theme::body(13.0f));
    }
    text(duration(row.seconds), c.time, c.genre, theme::dimText, theme::body(rowText()));
    if (track == nullptr) return;
    for (int d = 0; d < 2; ++d) {
        const juce::Rectangle<int> cell(w - (2 - d) * loadCell(), 0, loadCell() - 1, h - 1);
        g.setColour(theme::cell);
        g.fillRect(cell);
        g.setColour(theme::decks[static_cast<size_t>(d)].main);
        g.setFont(theme::strong(12.5f));
        g.drawText(d == 0 ? "A" : "B", cell, juce::Justification::centred);
    }
}

void SourcesComponent::densityChanged() {
    for (auto* box : std::initializer_list<juce::ListBox*>{&folderBox_, &trackBox_}) box->setRowHeight(theme::size(26, 32, 40));
    resized();
}

void SourcesComponent::languageChanged() {
    updateSearch();
    filterLocal();
    folderBox_.repaint();
    repaint();
}

void SourcesComponent::updateSearch() {
    search_.setTextToShowWhenEmpty(tr(fields_[1].getToggleState() ? "Buscar un título" : fields_[2].getToggleState() ? "Buscar un artista" : "Buscar título o artista"), theme::dimText);
    search_.repaint();
    clear_.setVisible(!search_.isEmpty());
}

void SourcesComponent::status(const juce::String& text, bool isError) {
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, isError ? theme::error : theme::dimText);
}

void SourcesComponent::lookAndFeelChanged() {
    search_.applyColourToAllText(theme::text);
    status(status_.getText());
    updateSearch();
}

void SourcesComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::panel);
    const auto lens = lens_.toFloat().getCentre();
    g.setColour(theme::dimText);
    g.drawEllipse(lens.x - 7.0f, lens.y - 7.0f, 10.0f, 10.0f, 1.8f);
    g.drawLine(lens.x + 1.8f, lens.y + 1.8f, lens.x + 7.0f, lens.y + 7.0f, 2.2f);
    g.setColour(theme::background);
    g.fillRect(header_);
    const auto c = columnsFor(trackBox_.getVisibleRowWidth());
    g.setColour(theme::dimText);
    g.setFont(theme::label(11.5f));
    const auto caption = [&](const char* text, int left) {
        g.drawText(tr(text), header_.getX() + left, header_.getY(), 120, header_.getHeight(), juce::Justification::centredLeft);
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
    auto top = area.removeFromTop(theme::size(32, 36, 42));
    compatible_.setBounds(top.removeFromRight(110));
    top.removeFromRight(1);
    prepare_.setVisible(onPrepareStems != nullptr);
    if (prepare_.isVisible()) {
        prepare_.setBounds(top.removeFromRight(110));
        top.removeFromRight(1);
    }
    lens_ = top.removeFromLeft(34);
    search_.setBounds(top.removeFromLeft(juce::jlimit(150, 420, top.getWidth() - 3 * 65 - 230)).reduced(0, theme::size(2, 3, 4)));
    clear_.setBounds(top.removeFromLeft(38).reduced(1, 4));
    for (auto& f : fields_) {
        f.setBounds(top.removeFromLeft(64));
        top.removeFromLeft(1);
    }
    status_.setBounds(top.reduced(8, 0));
    area.removeFromTop(1);
    folderBox_.setBounds(area.removeFromLeft(std::min(240, area.getWidth() / 3)));
    area.removeFromLeft(1);
    header_ = area.removeFromTop(theme::size(20, 22, 24));
    trackBox_.setBounds(area);
}
