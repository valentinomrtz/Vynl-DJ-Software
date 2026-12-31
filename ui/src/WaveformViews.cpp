#include "WaveformViews.h"
#include <cmath>
#include "Language.h"
#include "Theme.h"

namespace {
constexpr int kTileWidth = 512; // píxeles físicos
}

WaveformView::WaveformView(Mode mode, int deck) : mode_(mode), deck_(static_cast<size_t>(deck) % 2) {
    setOpaque(true);
    setTitle(tr(mode == Mode::detail ? "Onda " : "Vista general ") + juce::String::charToString(static_cast<juce::juce_wchar>('A' + deck)));
}

void WaveformView::setTrack(std::shared_ptr<const LoadedTrack> track) {
    track_ = std::move(track);
    stems_ = nullptr;
    tiles_.clear();
    state_ = {};
    repaint();
}

void WaveformView::setMarks(const WaveMarks& marks) {
    if (marks == marks_) return;
    marks_ = marks;
    repaint();
}

void WaveformView::setState(const vynl::DeckState& s) {
    const auto same = [](double a, double b) { return juce::exactlyEqual(a, b); };
    // La vista general solo cambia cuando el cabezal avanza medio píxel.
    const bool moved = mode_ == Mode::detail ? !same(s.position, state_.position)
                                             : std::abs(s.position - state_.position) > 0.5 * framesPerPixel();
    const bool changed = moved || !same(s.cuePoint, state_.cuePoint) || s.looping != state_.looping
        || !same(s.loopStart, state_.loopStart) || !same(s.loopEnd, state_.loopEnd);
    if (!changed) return;
    state_ = s;
    repaint();
}

double WaveformView::framesPerPixel() const {
    if (mode_ == Mode::detail || track_ == nullptr) return zoom_;
    return static_cast<double>(track_->frames) / std::max(1, getWidth());
}

double WaveformView::frameAtLeft() const {
    return mode_ == Mode::detail ? state_.position - 0.5 * getWidth() * framesPerPixel() : 0.0;
}

void WaveformView::setStems(std::shared_ptr<const vynl::StemWaves> stems) {
    stems_ = std::move(stems);
    tiles_.clear();
    repaint();
}

void WaveformView::setStemLevels(const vynl::StemLevels& levels) {
    if (levels == stemLevels_) return;
    stemLevels_ = levels;
    if (stems_ == nullptr) return;
    tiles_.clear();
    repaint();
}

void WaveformView::setBandLevels(const std::array<float, 3>& levels) {
    if (levels == levels_) return;
    levels_ = levels;
    repaint();
}

WaveformView::Tile WaveformView::drawTile(std::int64_t index) const {
    const bool detail = mode_ == Mode::detail;
    const auto& wave = detail ? track_->detail : track_->overview;
    const auto size = static_cast<std::int64_t>(wave.points.size());
    const double perColumn = framesPerPixel() / tileScale_ / wave.framesPerPoint;
    const int height = std::max(2, juce::roundToInt(static_cast<float>(getHeight()) * tileScale_));
    const float middle = 0.5f * static_cast<float>(height);
    const float reach = middle - (detail ? 4.0f : 2.0f) * tileScale_;
    // Cada banda ocupa su tramo de altura: graves detrás, medios en medio y agudos delante.
    // No se amplía más de 8 veces, para no inflar el ruido de una banda vacía.
    const auto gain = [reach](float share, float usual) { return share * reach / std::max(usual, share / 8.0f); };
    const std::array<float, 3> gains{gain(0.92f, wave.lowPeak), gain(0.6f, wave.midPeak), gain(0.32f, wave.highPeak)};

    std::array<juce::RectangleList<float>, 3> bars, edges;
    std::array<juce::Colour, kTileWidth> mixed; // solo para el espectro
    const bool spectrum = theme::waveStyle == theme::WaveStyle::spectrum;
    const bool parts = detail && stems_ != nullptr && stemLevels_ != vynl::StemLevels{1.0f, 1.0f, 1.0f, 1.0f};
    const float edge = detail ? 1.5f * tileScale_ : 0.0f;
    for (int x = 0; x < kTileWidth; ++x) {
        const auto column = static_cast<double>(index * kTileWidth + x);
        const auto start = static_cast<std::int64_t>(column * perColumn);
        const auto end = std::min(size, std::max(start + 1, static_cast<std::int64_t>((column + 1.0) * perColumn)));
        if (start < 0 || start >= size) continue;
        std::array<float, 3> peak{};
        for (auto i = start; i < end; ++i) {
            const auto n = static_cast<size_t>(i);
            const auto point = parts ? vynl::mixStems(wave.points[n], *stems_, n, stemLevels_) : wave.points[n];
            peak = {std::max(peak[0], point.low), std::max(peak[1], point.mid), std::max(peak[2], point.high)};
        }
        if (spectrum) {
            // Al cuadrado, para que el color lo ponga la banda que domina.
            const std::array<float, 3> usual{wave.lowPeak, wave.midPeak, wave.highPeak};
            std::array<float, 3> rgb{};
            for (size_t band = 0; band < 3; ++band) {
                const float share = peak[band] / std::max(1.0e-6f, usual[band]), weight = share * share;
                const auto c = theme::waveSpectrum[band];
                rgb = {rgb[0] + weight * c.getFloatRed(), rgb[1] + weight * c.getFloatGreen(), rgb[2] + weight * c.getFloatBlue()};
            }
            const float top = std::max({rgb[0], rgb[1], rgb[2], 1.0e-6f});
            mixed[static_cast<size_t>(x)] = juce::Colour::fromFloatRGBA(rgb[0] / top, rgb[1] / top, rgb[2] / top, 1.0f);
        }
        for (size_t band = 0; band < 3; ++band) {
            const float half = std::min(reach, peak[band] * gains[band]);
            if (half < 0.5f) continue;
            const auto left = static_cast<float>(x);
            bars[band].addWithoutMerging({left, middle - half, 1.0f, 2.0f * half});
            // Un filo oscuro separa cada banda de la que tiene detrás.
            if (band > 0 && edge > 0.0f && half > 2.0f * edge)
                edges[band].addWithoutMerging({left, middle - half - edge, 1.0f, 2.0f * (half + edge)});
        }
    }
    const auto& deck = theme::decks[deck_];
    const auto colours = theme::waveStyle == theme::WaveStyle::bands ? theme::waveBands : std::array<juce::Colour, 3>{deck.dark, deck.main, deck.light};
    const auto shown = [detail](juce::Colour c) { return detail ? c : theme::panel.interpolatedWith(c, 0.8f); };
    Tile tile;
    for (size_t band = 0; band < 3; ++band) {
        tile[band] = juce::Image(juce::Image::ARGB, kTileWidth, height, true);
        juce::Graphics g(tile[band]);
        g.setColour(theme::panel);
        g.fillRectList(edges[band]);
        if (spectrum) { // mismo tono en las tres bandas; cambia la luz, para que se sigan distinguiendo
            for (const auto& bar : bars[band]) {
                const auto c = mixed[static_cast<size_t>(bar.getX())];
                g.setColour(shown(band == 0 ? c.darker(0.7f) : band == 1 ? c : c.interpolatedWith(juce::Colours::white, 0.65f)));
                g.fillRect(bar);
            }
            continue;
        }
        g.setColour(shown(colours[band]));
        g.fillRectList(bars[band]);
    }
    return tile;
}

void WaveformView::drawWave(juce::Graphics& g) {
    if (const float scale = g.getInternalContext().getPhysicalPixelScaleFactor(); !juce::approximatelyEqual(scale, tileScale_)) {
        tileScale_ = scale;
        tiles_.clear();
    }
    // En píxeles físicos enteros: cada tramo se copia tal cual, sin remuestrear.
    const auto left = static_cast<std::int64_t>(std::llround(frameAtLeft() / framesPerPixel() * tileScale_));
    const auto width = static_cast<std::int64_t>(std::ceil(static_cast<float>(getWidth()) * tileScale_));
    const auto tileOf = [](std::int64_t column) { return (column - (column < 0 ? kTileWidth - 1 : 0)) / kTileWidth; };
    const auto first = std::max<std::int64_t>(0, tileOf(left)), last = tileOf(left + width);
    std::erase_if(tiles_, [&](const auto& tile) { return tile.first < first - 2 || tile.first > last + 2; });
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    for (auto i = first; i <= last; ++i)
        if (!tiles_.contains(i)) tiles_[i] = drawTile(i);
    const float middle = 0.5f * static_cast<float>(getHeight());
    for (size_t band = 0; band < 3; ++band) {
        const float level = levels_[band];
        if (level < 0.02f) continue;
        for (auto i = first; i <= last; ++i)
            g.drawImageTransformed(tiles_[i][band], juce::AffineTransform::scale(1.0f / tileScale_)
                .translated(static_cast<float>(i * kTileWidth - left) / tileScale_, 0.0f)
                .scaled(1.0f, level, 0.0f, middle));
    }
}

void WaveformView::drawGrid(juce::Graphics& g) {
    const double spacing = marks_.framesPerBeat / framesPerPixel();
    if (marks_.framesPerBeat <= 0.0 || spacing <= 0.0) return;
    // De lejos, solo los compases, o uno de cada cuatro; y los números que quepan.
    std::int64_t step = 1, numbered = 4;
    while (spacing * static_cast<double>(step) < 6.0) step *= 4;
    while (spacing * static_cast<double>(numbered) < 34.0) numbered *= 4;
    const auto height = static_cast<float>(getHeight());
    auto beat = static_cast<std::int64_t>(std::ceil((frameAtLeft() - marks_.firstBeat) / marks_.framesPerBeat / static_cast<double>(step))) * step;
    g.setFont(theme::label(10.5f));
    for (;; beat += step) {
        const double frame = marks_.firstBeat + static_cast<double>(beat) * marks_.framesPerBeat;
        const auto x = static_cast<float>((frame - frameAtLeft()) / framesPerPixel());
        if (x > static_cast<float>(getWidth())) return;
        const bool bar = beat % (4 * step) == 0;
        g.setColour(theme::text.withAlpha(bar ? 0.45f : 0.16f));
        g.fillRect(x, 0.0f, 1.0f, height);
        if (beat % numbered == 0 && beat >= 0) g.drawText(juce::String(beat / 4 + 1), juce::Rectangle<float>(x + 4.0f, height - 15.0f, 40.0f, 13.0f), juce::Justification::centredLeft);
    }
}

void WaveformView::paint(juce::Graphics& g) {
    g.fillAll(theme::panel);
    if (track_ == nullptr) return;
    const bool detail = mode_ == Mode::detail;
    const auto height = static_cast<float>(getHeight());
    const auto toX = [&](double frame) { return static_cast<float>((frame - frameAtLeft()) / framesPerPixel()); };

    drawWave(g);
    if (state_.looping) {
        g.setColour(theme::play.withAlpha(0.2f));
        g.fillRect(toX(state_.loopStart), 0.0f, std::max(1.0f, toX(state_.loopEnd) - toX(state_.loopStart)), height);
    }
    if (detail) drawGrid(g);
    else { // lo ya sonado, apagado
        g.setColour(theme::panel.withAlpha(0.6f));
        g.fillRect(0.0f, 0.0f, toX(state_.position), height);
    }

    g.setColour(theme::cue);
    g.fillRect(toX(state_.cuePoint) - 0.5f, 0.0f, detail ? 2.0f : 1.0f, height);
    for (size_t i = 0; i < 8; ++i) {
        if (marks_.hotCues[i] < 0.0) continue;
        const float x = toX(marks_.hotCues[i]);
        g.setColour(theme::hotCues[i]);
        if (!detail) {
            g.fillRect(x - 1.0f, 0.0f, 3.0f, 7.0f);
            continue;
        }
        g.fillRect(x, 0.0f, 1.0f, height);
        const juce::Rectangle<float> flag(x, 0.0f, 14.0f, 14.0f);
        g.fillRect(flag);
        g.setColour(juce::Colours::black);
        g.setFont(theme::strong(11.0f));
        g.drawText(juce::String(i + 1), flag, juce::Justification::centred);
    }
    if (state_.slipPosition >= 0.0) { // por dónde sigue la canción mientras tanto
        g.setColour(theme::play);
        g.fillRect(toX(state_.slipPosition) - 1.0f, 0.0f, 2.0f, height);
    }
    const float head = toX(state_.position);
    g.setColour(theme::gap);
    g.fillRect(head - 2.0f, 0.0f, 4.0f, height);
    g.setColour(theme::text);
    g.fillRect(head - 1.0f, 0.0f, 2.0f, height);
}

void WaveformView::requestSeek(double frame) {
    if (track_ != nullptr && onSeek)
        onSeek(juce::jlimit(0.0, static_cast<double>(track_->frames), frame));
}

void WaveformView::zoom(double factor) {
    if (mode_ == Mode::overview) return;
    const double before = zoom_;
    setZoom(zoom_ * factor);
    if (onZoom && !juce::exactlyEqual(before, zoom_)) onZoom(zoom_);
}

void WaveformView::setZoom(double framesPerPixel) {
    framesPerPixel = juce::jlimit(kMinZoom, kMaxZoom, framesPerPixel);
    if (juce::exactlyEqual(framesPerPixel, zoom_)) return;
    zoom_ = framesPerPixel;
    tiles_.clear();
    repaint();
}

void WaveformView::mouseDown(const juce::MouseEvent& e) {
    if (mode_ == Mode::overview) return requestSeek(e.position.x * framesPerPixel());
    if (track_ == nullptr || finger_ >= 0) return;
    finger_ = e.source.getIndex();
    dragX_ = e.position.x;
    if (onTouch) onTouch(true);
}

void WaveformView::mouseDrag(const juce::MouseEvent& e) {
    if (mode_ == Mode::overview) return requestSeek(e.position.x * framesPerPixel());
    if (e.source.getIndex() != finger_) return;
    if (onScratch) onScratch((dragX_ - e.position.x) * framesPerPixel());
    dragX_ = e.position.x;
}

void WaveformView::mouseUp(const juce::MouseEvent& e) {
    if (e.source.getIndex() != finger_) return;
    finger_ = -1;
    if (onTouch) onTouch(false);
}

void WaveformView::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) {
    zoom(std::pow(2.0, -1.5 * wheel.deltaY));
}

void WaveformView::mouseMagnify(const juce::MouseEvent&, float scale) { if (scale > 0.0f) zoom(1.0 / scale); }
