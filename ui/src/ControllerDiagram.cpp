#include "ControllerDiagram.h"

namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
const juce::Rectangle<float> kBody(45.0f, 200.0f, 1305.0f, 915.0f); // medidas tomadas sobre una lámina del aparato
}

const std::vector<ControllerDiagram::Control>& ControllerDiagram::controls() {
    static const auto all = [] {
        std::vector<Control> list;
        const auto add = [&](int id, juce::String name, juce::String legend, float x, float y, float w, float h, Shape shape, int deck) {
            list.push_back({id, name, legend, {x, y, w, h}, shape, deck});
        };
        for (int d = 0; d < 2; ++d) {
            const juce::String letter = d == 0 ? " A" : " B";
            const int note = d * 20, knob = d * 5;
            const float tempo = d * 1053.0f, pads = d * 630.0f, eq = d * 315.0f;
            const auto button = [&](int id, const char* name, const char* legend, float x, float y, float h = 44.0f) {
                add(id + note, utf8(name) + letter, utf8(legend), x, y, 73.0f, h, Shape::button, d);
            };
            button(0x13, "Master Tempo", "Tono", 133.0f + tempo, 268.0f);
            add(0x32 + d, "Pitch" + letter, "Pitch", 129.0f + tempo, 338.0f, 80.0f, 80.0f, Shape::dial, d);
            button(0x0A, "Pitch Bend -", "-", 81.0f + tempo, 452.0f);
            button(0x0B, "Pitch Bend +", "+", 184.0f + tempo, 452.0f);
            button(0x12, "Sync", "Sync", 133.0f + tempo, 530.0f);
            add(-1 - d, "Shift" + letter, "Shift", 345.0f + pads, 268.0f, 73.0f, 44.0f, Shape::fixed, d);
            for (int i = 0; i < 4; ++i) {
                const float x = 293.0f + pads + 103.0f * static_cast<float>(i % 2), y = 340.0f + 90.0f * static_cast<float>(i / 2);
                button(0x01 + i, ("Botón " + std::to_string(i + 1)).c_str(), std::to_string(i + 1).c_str(), x, y, 42.0f);
                button(0x05 + i, ("Shift + " + std::to_string(i + 1)).c_str(), std::to_string(i + 5).c_str(), x, y + 44.0f, 36.0f);
            }
            button(0x0C, "Atrás", "<<", 293.0f + pads, 530.0f);
            button(0x0D, "Adelante", ">>", 396.0f + pads, 530.0f);
            add(0x30 + d, "Jog" + letter, {}, 118.0f + d * 816.0f, 610.0f, 340.0f, 340.0f, Shape::jog, d);
            button(0x0E, "Cue", "Cue", (d == 0 ? 190.0f : 1006.0f), 1010.0f, 62.0f);
            button(0x0F, "Play", "Play", (d == 0 ? 313.0f : 1129.0f), 1010.0f, 62.0f);
            const char* bands[] = {"Agudos", "Medios", "Graves"};
            for (int i = 0; i < 3; ++i)
                add(0x35 + i + knob, utf8(bands[i]) + letter, utf8(bands[i]), 498.0f + eq, 250.0f + 116.0f * static_cast<float>(i), 80.0f, 80.0f, Shape::knob, d);
            button(0x10, "Auriculares", "Cascos", 502.0f + eq, 602.0f);
            add(0x34 + knob, "Volumen" + letter, {}, 502.0f + (d == 0 ? 0.0f : 296.0f), 675.0f, 92.0f, 250.0f, Shape::verticalFader, d);
        }
        const auto centre = [&](int id, const char* name, const char* legend, float x, float y) {
            add(id, utf8(name), utf8(legend), x, y, 73.0f, 44.0f, Shape::button, -1);
        };
        centre(0x2D, "Scratch", "Scratch", 605.0f, 268.0f);
        centre(0x2E, "Automix", "Automix", 714.0f, 268.0f);
        centre(0x29, "Flecha arriba", "Arriba", 660.0f, 356.0f);
        centre(0x2C, "Carpeta", "Carpeta", 594.0f, 434.0f);
        centre(0x2B, "Files", "Files", 725.0f, 434.0f);
        centre(0x2A, "Flecha abajo", "Abajo", 660.0f, 513.0f);
        for (auto& c : list)
            if (c.id == 0x10 || c.id == 0x24) c.name = c.id == 0x10 ? "Listen A" : "Listen B";
        add(0x11, "Load A", "Load A", 605.0f, 602.0f, 73.0f, 44.0f, Shape::button, 0);
        add(0x25, "Load B", "Load B", 714.0f, 602.0f, 73.0f, 44.0f, Shape::button, 1);
        add(0x38, "Crossfader", {}, 565.0f, 1000.0f, 260.0f, 80.0f, Shape::horizontalFader, -1);
        return list;
    }();
    return all;
}

const ControllerDiagram::Control* ControllerDiagram::find(int id) {
    for (const auto& c : controls())
        if (c.id == id) return &c;
    return nullptr;
}

ControllerDiagram::ControllerDiagram(const ControllerMap& map) : map_(map) {
    setOpaque(true);
    setTitle(tr("Diagrama de la controladora"));
}

juce::AffineTransform ControllerDiagram::placement() const {
    return juce::RectanglePlacement(juce::RectanglePlacement::centred).getTransformToFit(kBody.expanded(6.0f), getLocalBounds().toFloat());
}

void ControllerDiagram::refresh(int id) {
    if (const auto* c = find(id)) repaint(placed(*c).expanded(4.0f).getSmallestIntegerContainer());
}

void ControllerDiagram::select(int id) {
    refresh(selected_);
    selected_ = id;
    refresh(id);
    if (onSelect) onSelect(id);
}

void ControllerDiagram::button(int id, bool down) {
    held_[id] = down;
    if (down && find(id) != nullptr) select(id);
    refresh(id);
}

void ControllerDiagram::knob(int id, float position) {
    positions_[id] = position;
    if (isVisible()) turned(id);
}

void ControllerDiagram::turned(int id) {
    turnedAt_[id] = juce::Time::getMillisecondCounter();
    if (selected_ != id) select(id);
    refresh(id);
    juce::Timer::callAfterDelay(300, [safe = SafePointer(this), id] { if (safe != nullptr) safe->refresh(id); });
}

void ControllerDiagram::mouseDown(const juce::MouseEvent& e) {
    // El más pequeño que quede bajo el dedo, con algo de margen.
    const Control* best = nullptr;
    for (const auto& c : controls()) {
        const auto area = placed(c);
        if (area.expanded(4.0f).contains(e.position) && (best == nullptr || area.getWidth() * area.getHeight() < placed(*best).getWidth() * placed(*best).getHeight()
                                                         || (area.contains(e.position) && !placed(*best).contains(e.position)))) best = &c;
    }
    if (best != nullptr) select(best->id);
}

void ControllerDiagram::paint(juce::Graphics& g) {
    g.fillAll(theme::background);
    const auto transform = placement();
    const float scale = transform.mat00;
    const auto body = kBody.transformedBy(transform);
    g.setColour(theme::cell);
    g.fillRect(body);
    g.setColour(theme::gap);
    for (const float x : {483.0f, 909.0f}) g.fillRect(juce::Rectangle<float>(x, 200.0f, 2.0f, 915.0f).transformedBy(transform));
    for (size_t d = 0; d < 2; ++d) {
        g.setColour(theme::decks[d].main);
        g.setFont(theme::display(46.0f * scale));
        g.drawText(d == 0 ? "A" : "B", juce::Rectangle<float>(d == 0 ? 70.0f : 1265.0f, 610.0f, 60.0f, 60.0f).transformedBy(transform), juce::Justification::centred);
    }
    const auto now = juce::Time::getMillisecondCounter();
    for (const auto& c : controls()) {
        const auto area = placed(c);
        const auto accent = c.deck >= 0 ? theme::decks[static_cast<size_t>(c.deck)].main : theme::text;
        const bool chosen = c.id == selected_;
        const auto held = held_.find(c.id);
        const auto turned = turnedAt_.find(c.id);
        const bool active = (held != held_.end() && held->second) || (turned != turnedAt_.end() && now - turned->second < 280);
        const auto fill = active ? accent : c.shape == Shape::fixed ? theme::cell : theme::high;
        const auto ink = active ? juce::Colours::black : c.shape == Shape::fixed ? theme::dimText : theme::text;
        const auto position = positions_.find(c.id);
        const float at = position != positions_.end() ? position->second : 0.5f;
        const bool round = c.shape == Shape::knob || c.shape == Shape::dial || c.shape == Shape::jog;
        g.setColour(fill);
        if (round) {
            g.fillEllipse(area);
            if (c.shape == Shape::jog) {
                g.setColour(theme::cell);
                g.fillEllipse(area.reduced(area.getWidth() * 0.09f));
            }
        } else if (c.shape == Shape::button || c.shape == Shape::fixed) {
            g.fillRect(area);
        } else {
            const bool vertical = c.shape == Shape::verticalFader;
            g.setColour(theme::gap);
            g.fillRect(vertical ? area.withSizeKeepingCentre(5.0f, area.getHeight()) : area.withSizeKeepingCentre(area.getWidth(), 5.0f));
            g.setColour(active ? accent : theme::dimText);
            const float cap = 34.0f * scale;
            g.fillRect(vertical ? juce::Rectangle<float>(area.getX(), area.getY() + (1.0f - at) * (area.getHeight() - cap), area.getWidth(), cap)
                                : juce::Rectangle<float>(area.getX() + at * (area.getWidth() - cap), area.getY(), cap, area.getHeight()));
        }
        if (c.shape == Shape::knob) {
            const float angle = juce::degreesToRadians(-135.0f + 270.0f * at);
            g.setColour(ink);
            g.drawLine({area.getCentre().getPointOnCircumference(area.getWidth() * 0.2f, angle), area.getCentre().getPointOnCircumference(area.getWidth() * 0.48f, angle)}, 2.5f);
        }
        if (c.legend.isNotEmpty()) {
            g.setColour(c.shape == Shape::knob ? theme::dimText : ink);
            g.setFont(theme::label(juce::jlimit(10.0f, 15.0f, 22.0f * scale)));
            const auto text = c.shape == Shape::knob ? area.translated(0.0f, area.getHeight() * 0.68f).expanded(12.0f, 0.0f) : area;
            g.drawText(tr(c.legend), text, juce::Justification::centred, false);
        }
        if (c.mappable() && map_.changed(c.id)) { // cambiado por el usuario
            g.setColour(theme::cue);
            g.fillRect(juce::Rectangle<float>(8.0f, 8.0f).withPosition(area.getTopLeft()));
        }
        if (chosen) {
            g.setColour(theme::text);
            if (round) g.drawEllipse(area.expanded(2.0f), 2.5f);
            else g.drawRect(area.expanded(2.0f), 2.5f);
        }
    }
}
