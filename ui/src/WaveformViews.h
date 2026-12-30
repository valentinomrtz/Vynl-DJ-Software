#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "TrackLoader.h"

// Forma de onda del track. En modo vista general se ve entera y tocar salta a ese punto;
// en modo detalle el cabezal queda centrado y arrastrar mueve el track.
class WaveformView : public juce::Component {
public:
    enum class Mode { overview, detail };
    explicit WaveformView(Mode mode);

    std::function<void(double frame)> onSeek;

    void setTrack(std::shared_ptr<const LoadedTrack> track);
    void setPosition(double frame, double cueFrame);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    double framesPerPixel() const;
    double frameAtLeft() const;
    void requestSeek(double frame);

    const Mode mode_;
    std::shared_ptr<const LoadedTrack> track_;
    double position_ = 0.0;
    double cue_ = 0.0;
    double dragStart_ = 0.0;
};
