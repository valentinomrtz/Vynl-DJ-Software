#pragma once
#include <set>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Controls.h"
#include "History.h"
#include "TraktorCollection.h"
#include "vynl/Folders.h"
#include "vynl/Search.h"

// Navegador de música: carpetas, colección de Traktor e historial.
class SourcesComponent : public juce::Component {
public:
    // music: carpeta cuya organización se muestra; puede no existir.
    SourcesComponent(const juce::File& traktorCollection, const juce::File& music = {});
    ~SourcesComponent() override { diskPool_.removeAllJobs(true, -1); }

    struct Reference {
        double bpm = 0.0; // 0 = nada con lo que comparar
        int key = -1;
    };
    std::function<void(int deck, const LocalTrack&)> onLoad;
    std::function<Reference()> reference; // para el filtro de compatibles

    // Lo que se arrastra desde la lista a un deck.
    static bool isTrackDrag(const juce::var& description) { return description.toString().startsWith("vynl:"); }
    static juce::File draggedFile(const juce::var& description) { return juce::File(description.toString().substring(5)); }

    // Preparar los stems de lo que se ve en la lista. La lista vacía cancela.
    std::function<void(std::vector<juce::File>)> onPrepareStems;
    std::function<bool(const juce::File&)> hasStems;
    void setPreparing(int done, int total); // total 0: nada en marcha
    void stemsChanged() { stemsKnown_.clear(); trackBox_.repaint(); }
    void say(const juce::String& text, bool isError) { status(text, isError); }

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

    void setDimPlayed(bool on) { dimPlayed_ = on; trackBox_.repaint(); }
    void languageChanged();
    void densityChanged();

    void resized() override;
    void paint(juce::Graphics& g) override;
    void lookAndFeelChanged() override;

private:
    struct Library {
        LocalCollection collection;
        std::unique_ptr<vynl::SearchIndex> index;
        std::vector<vynl::Folder> folders;
        std::map<juce::String, int> byPath;
    };
    struct Row {
        juce::String title, artist;
        double seconds = 0.0;
        juce::String when; // en el historial
        int index = -1;    // en la biblioteca; -1 si el archivo ya no está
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
    void filterLocal();
    void clearSearch();
    void enterList();
    void loadRow(int row, int deck);
    const LocalTrack* localTrack(int row) const;
    void drawTrack(int row, juce::Graphics& g, int width, int height, bool selected);
    void updateSearch();
    void status(const juce::String& text, bool isError = false);

    std::shared_ptr<const Library> library_;
    std::vector<Row> rows_;

    List folderModel_, trackModel_;
    Keys searchKeys_; // antes que el cuadro que lo usa
    Cell fields_[3], clear_, compatible_{tr("Compatibles")}, prepare_{tr("Preparar stems")};
    bool preparing_ = false, dimPlayed_ = true;
    std::map<juce::String, bool> stemsKnown_; // preguntar al disco una vez por canción
    bool stemsReadyFor(const juce::File& file);
    std::array<juce::File, 2> loaded_;
    juce::Rectangle<int> header_, lens_;
    juce::ListBox folderBox_;
    TrackList trackBox_;
    const History* history_ = nullptr;
    size_t sessionCount_ = 0;
    std::map<juce::String, double> bpms_;
    std::vector<int> visibleFolders_; // -1 = todas
    std::set<int> openFolders_;
    int folder_ = -1; // la elegida
    juce::File collectionFile_;
    bool navigating_ = false, inFolders_ = false; // con la controladora: qué lista se mueve
    juce::TextEditor search_;
    juce::Label status_;

    // Al final: se destruye primero y espera a su trabajo en curso.
    juce::ThreadPool diskPool_{juce::ThreadPoolOptions{}.withThreadName("Biblioteca").withNumberOfThreads(1)};
};
