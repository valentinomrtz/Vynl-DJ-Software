#pragma once
#include <set>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Controls.h"
#include "History.h"
#include "services/RemoteSource.h"
#include "services/TraktorCollection.h"
#include "vynl/Folders.h"
#include "vynl/Search.h"

// Navegador de música: biblioteca local, Spotify y SoundCloud.
// De los servicios solo se muestran datos; lo que se carga es siempre el archivo local
// equivalente (docs/fuentes-streaming.md). Nada de lo que devuelven se guarda en disco.
class SourcesComponent : public juce::Component {
public:
    using Services = std::array<std::unique_ptr<RemoteSource>, 2>; // Spotify y SoundCloud
    // music: carpeta cuya organización se muestra; puede no existir.
    SourcesComponent(Services services, const juce::File& traktorCollection, const juce::File& music = {});
    ~SourcesComponent() override;

    struct Reference {
        double bpm = 0.0; // 0 = nada con lo que comparar
        int key = -1;
    };
    std::function<void(int deck, const LocalTrack&)> onLoad;
    std::function<Reference()> reference; // para el filtro de compatibles

    // Lo que se arrastra desde la lista a un deck.
    static bool isTrackDrag(const juce::var& description) { return description.toString().startsWith("vynl:"); }
    static juce::File draggedFile(const juce::var& description) { return juce::File(description.toString().substring(5)); }

    LocalTrack describe(const juce::File& file) const; // con los datos de Traktor si los hay
    void focusSearch();
    // Para las controladoras.
    void moveSelection(int rows); // en las carpetas o en las canciones, donde se esté
    void folderOut();             // de las canciones a las carpetas; en ellas, cierra o sube un nivel
    void folderIn();              // abre la carpeta; si ya lo está o no tiene más dentro, pasa a las canciones
    void setMusic(const juce::File& music);
    void loadSelected(int deck) { loadRow(trackBox_.getSelectedRow(), deck); }
    void setHistory(const History& history); // se puede llamar cada vez que cambie
    void setBpm(const juce::File& file, double bpm); // corregido en VYNL
    void setLoaded(const LocalTrack* a, const LocalTrack* b);

    void resized() override;
    void paint(juce::Graphics& g) override;
    void lookAndFeelChanged() override;

private:
    struct Library {
        LocalCollection collection;
        std::unique_ptr<vynl::SearchIndex> index;
        std::unique_ptr<vynl::LocalMatcher> matcher;
        std::vector<vynl::Folder> folders;
        std::map<juce::String, int> byPath;
    };
    struct Row {
        RemoteTrack track;
        juce::String when; // en el historial
        vynl::Match match; // match.index apunta a la biblioteca local
    };
    struct List : juce::ListBoxModel {
        std::function<int()> count;
        std::function<void(int, juce::Graphics&, int, int, bool)> draw;
        std::function<juce::String(int)> name;
        std::function<void(int)> selected, activated;
        std::function<void(int, const juce::MouseEvent&)> clicked = [](int, const juce::MouseEvent&) {};
        int getNumRows() override { return count(); }
        void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool on) override { draw(row, g, w, h, on); }
        juce::String getNameForRow(int row) override { return name(row); }
        void selectedRowsChanged(int row) override { selected(row); }
        void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { activated(row); }
        void listBoxItemClicked(int row, const juce::MouseEvent& e) override { clicked(row, e); }
        void returnKeyPressed(int row) override { activated(row); }
        std::function<juce::var(int)> dragged = [](int) { return juce::var(); };
        juce::var getDragSourceDescription(const juce::SparseSet<int>& rows) override { return dragged(rows.isEmpty() ? -1 : rows[0]); }
        bool mayDragToExternalWindows() const override { return false; }
    };
    // Al arrastrar enseña el nombre de la canción, no la fila entera.
    struct TrackList : juce::ListBox {
        juce::ScaledImage createSnapshotOfRows(const juce::SparseSet<int>& rows, int& x, int& y) override;
    };
    struct Keys : juce::KeyListener {
        std::function<bool(const juce::KeyPress&)> pressed;
        bool keyPressed(const juce::KeyPress& key, juce::Component*) override { return pressed(key); }
    };
    enum Source { local, spotify, soundcloud };

    RemoteSource& remote() { return *services_[current_ == soundcloud ? 1u : 0u]; }
    void loadLibrary(const juce::File& file, const juce::File& music);
    void showFolders();
    void openFolder(int row);
    void chooseFolder(int folder);
    void navigate(bool folders);
    double bpmOf(const LocalTrack& track) const;
    // El historial va en la misma columna que las carpetas, con números negativos.
    static constexpr int kAll = -1, kHistory = -2, kSession = -10; // kSession - n: la sesión n
    int sessionOf(int folder) const { return folder <= kSession ? kSession - folder : folder == kHistory ? 0 : -1; }
    int parentOf(int folder) const { return folder <= kSession ? kHistory : folder < 0 ? kAll : library_->folders[static_cast<size_t>(folder)].parent; }
    bool marked(bool folders) const { return navigating_ && inFolders_ == folders; }
    void drawFolder(int row, juce::Graphics& g, int width, int height, bool selected);
    bool expandable(int folder) const;
    juce::var dragDescription(int row) const;
    void select(Source source);
    void showConnected();
    void connect();
    void disconnect();
    void openPlaylist(int index);
    void search();
    void filterLocal();
    void clearSearch();
    void enterList();
    void setRows(std::vector<RemoteTrack> tracks);
    void matchRows();
    void loadRow(int row, int deck);
    const LocalTrack* localTrack(int row) const;
    void drawTrack(int row, juce::Graphics& g, int width, int height, bool selected);
    void updateButtons();
    void status(const juce::String& text, bool isError = false);

    // Ejecuta work en el hilo de red y entrega el resultado a done en el de la interfaz.
    // Una petición nueva cancela la anterior y descarta lo que devuelva.
    template <typename Work, typename Done>
    void fetch(Work work, Done done);

    Services services_;
    std::shared_ptr<const Library> library_;
    Source current_ = local;
    std::vector<RemotePlaylist> playlists_;
    std::vector<Row> rows_;
    int request_ = 0;
    bool busy_ = false;
    std::shared_ptr<std::atomic<bool>> cancelLogin_;

    List playlistModel_, trackModel_;
    Keys searchKeys_; // antes que el cuadro que lo usa
    Cell tabs_[3], fields_[3], clear_, compatible_{"Compatibles"}, open_, connect_, disconnect_{"Desconectar"}, portal_, copy_{"Copiar"};
    std::array<juce::File, 2> loaded_;
    juce::Rectangle<int> header_, lens_;
    juce::ListBox playlistBox_; // carpetas o listas, según la fuente
    TrackList trackBox_;
    const History* history_ = nullptr;
    size_t sessionCount_ = 0;
    std::map<juce::String, double> bpms_;
    std::vector<int> visibleFolders_; // -1 = todas
    std::set<int> openFolders_;
    int folder_ = -1; // la elegida
    juce::File collectionFile_;
    bool navigating_ = false, inFolders_ = false; // con la controladora: qué lista se mueve
    juce::TextEditor search_, clientId_, clientSecret_;
    juce::Label status_, help_, redirect_;

    // Al final: se destruyen primero y esperan a su trabajo en curso.
    juce::ThreadPool diskPool_{juce::ThreadPoolOptions{}.withThreadName("Biblioteca").withNumberOfThreads(1)};
    juce::ThreadPool netPool_{juce::ThreadPoolOptions{}.withThreadName("Servicios").withNumberOfThreads(1)};
};
