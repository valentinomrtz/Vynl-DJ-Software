#include "WaveformViews.h"
#include "Theme.h"

namespace {
constexpr double kDetailFramesPerPixel = 256.0;
}

WaveformView::WaveformView(Mode mode) : mode_(mode) { setOpaque(true); }

void WaveformView::setTrack(std::shared_ptr<const LoadedTrack> track) {
    track_ = std::move(track);
    position_ = cue_ = 0.0;
    repaint();
}

void WaveformView::setPosition(double frame, double cueFrame) {
    if (juce::exactlyEqual(frame, position_) && juce::exactlyEqual(cueFrame, cue_)) return;
    position_ = frame;
    cue_ = cueFrame;
    repaint();
}

double WaveformView::framesPerPixel() const {
    if (mode_ == Mode::detail || track_ == nullptr) return kDetailFramesPerPixel;
    return static_cast<double>(track_->frames) / std::max(1, getWidth());
}

double WaveformView::frameAtLeft() const {
    return mode_ == Mode::detail ? position_ - 0.5 * getWidth() * framesPerPixel() : 0.0;
}

void WaveformView::paint(juce::Graphics& g) {
    g.fillAll(theme::panel);
    if (track_ == nullptr) return;

    const auto& wave = mode_ == Mode::detail ? track_->detail : track_->overview;
    const auto size = static_cast<std::int64_t>(wave.points.size());
    const double perPixel = framesPerPixel();
    const double left = frameAtLeft();
    const float middle = 0.5f * static_cast<float>(getHeight());

    juce::RectangleList<float> bars;
    bars.ensureStorageAllocated(getWidth());
    for (int x = 0; x < getWidth(); ++x) {
        const auto first = static_cast<std::int64_t>(std::floor((left + x * perPixel) / wave.framesPerPoint));
        const auto last = std::max(first + 1, static_cast<std::int64_t>(
            std::floor((left + (x + 1) * perPixel) / wave.framesPerPoint)));
        float low = 0.0f, high = 0.0f;
        bool inside = false;
        for (auto i = std::max<std::int64_t>(0, first); i < std::min(last, size); ++i) {
            low = std::min(low, wave.points[static_cast<std::size_t>(i)].min);
            high = std::max(high, wave.points[static_cast<std::size_t>(i)].max);
            inside = true;
        }
        if (inside)
            bars.addWithoutMerging({static_cast<float>(x), middle - high * middle, 1.0f,
                                    std::max(1.0f, (high - low) * middle)});
    }
    g.setColour(theme::wave);
    g.fillRectList(bars);

    const auto marker = [&](double frame, juce::Colour colour) {
        g.setColour(colour);
        g.fillRect(static_cast<float>((frame - left) / perPixel) - 1.0f, 0.0f, 2.0f,
                   static_cast<float>(getHeight()));
    };
    marker(cue_, theme::cue);
    marker(position_, juce::Colours::white);
}

void WaveformView::requestSeek(double frame) {
    if (track_ != nullptr && onSeek)
        onSeek(juce::jlimit(0.0, static_cast<double>(track_->frames), frame));
}

void WaveformView::mouseDown(const juce::MouseEvent& e) {
    dragStart_ = position_;
    if (mode_ == Mode::overview) requestSeek(e.position.x * framesPerPixel());
}

void WaveformView::mouseDrag(const juce::MouseEvent& e) {
    if (mode_ == Mode::overview)
        requestSeek(e.position.x * framesPerPixel());
    else
        requestSeek(dragStart_ - e.getOffsetFromDragStart().x * framesPerPixel());
}
