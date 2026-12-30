#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include "TrackLoader.h"
#include "vynl/Engine.h"

// Lo que se dibuja sobre la onda, en frames del track.
struct WaveMarks {
    double firstBeat = 0.0, framesPerBeat = 0.0; // 0 = sin rejilla
    std::array<double, 8> hotCues{-1, -1, -1, -1, -1, -1, -1, -1};
    bool operator==(const WaveMarks&) const = default;
};

// Forma de onda por bandas. En modo vista general se ve entera y tocar salta a ese punto;
// en modo detalle el cabezal queda centrado, arrastrar es hacer scratch y la rueda amplía.
class WaveformView : public juce::Component {
public:
    enum class Mode { overview, detail };
    WaveformView(Mode mode, int deck);

    std::function<void(double frame)> onSeek;      // vista general
    std::function<void(bool down)> onTouch;        // detalle: la mano en el plato...
    std::function<void(double frames)> onScratch;  // ...y cuánto lo mueve

    std::function<void(double)> onZoom;            // detalle: ha cambiado
    void zoom(double factor);                      // mayor que 1, se ve más canción
    double zoomLevel() const { return zoom_; }
    void setZoom(double framesPerPixel);
    static constexpr double kMinZoom = 64.0, kMaxZoom = 8192.0, kUsualZoom = 256.0;

    void setTrack(std::shared_ptr<const LoadedTrack> track);
    void setMarks(const WaveMarks& marks);
    void setState(const vynl::DeckState& state);
    void setStems(std::shared_ptr<const vynl::StemWaves> stems); // nullptr: sin separar
    void setStemLevels(const vynl::StemLevels& levels);
    void setBandLevels(const std::array<float, 3>& levels); // graves, medios y agudos

    void paint(juce::Graphics& g) override;
    void resized() override { tiles_.clear(); }
    void lookAndFeelChanged() override { tiles_.clear(); }
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify(const juce::MouseEvent& e, float scale) override;

private:
    double framesPerPixel() const;
    double frameAtLeft() const;
    void requestSeek(double frame);
    void drawWave(juce::Graphics& g);
    using Tile = std::array<juce::Image, 3>; // una capa por banda
    Tile drawTile(std::int64_t index) const;
    void drawGrid(juce::Graphics& g);

    const Mode mode_;
    const size_t deck_;
    std::shared_ptr<const LoadedTrack> track_;
    std::shared_ptr<const vynl::StemWaves> stems_;
    vynl::StemLevels stemLevels_{1.0f, 1.0f, 1.0f, 1.0f};
    WaveMarks marks_;
    vynl::DeckState state_;
    double zoom_ = kUsualZoom; // frames por píxel en modo detalle
    float dragX_ = 0.0f;
    int finger_ = -1; // el que mueve la onda; el segundo solo amplía
    // La onda se dibuja una vez por tramos y después solo se desplaza.
    std::map<std::int64_t, Tile> tiles_;
    std::array<float, 3> levels_{1.0f, 1.0f, 1.0f};
    float tileScale_ = 1.0f; // píxeles físicos por píxel lógico
};
