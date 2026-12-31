#include "Controls.h"
#include <cmath>

namespace {
constexpr float kStart = -2.36f, kEnd = 2.36f; // recorrido del potenciómetro, en radianes
constexpr int kTicks = 13, kSegments = 40;

void drawCap(juce::Graphics& g, juce::Rectangle<float> r, bool vertical, juce::Colour line) {
    g.setColour(theme::gap);
    g.fillRect(r.expanded(1.0f));
    g.setColour(theme::high);
    g.fillRect(r);
    g.setColour(theme::cell);
    for (int i = 1; i < 6; ++i) {
        if (vertical) g.fillRect(r.getX() + 2.0f, r.getY() + r.getHeight() * static_cast<float>(i) / 6.0f, r.getWidth() - 4.0f, 1.0f);
        else g.fillRect(r.getX() + r.getWidth() * static_cast<float>(i) / 6.0f, r.getY() + 2.0f, 1.0f, r.getHeight() - 4.0f);
    }
    g.setColour(line);
    g.fillRect(vertical ? r.withSizeKeepingCentre(r.getWidth(), 2.0f) : r.withSizeKeepingCentre(2.0f, r.getHeight()));
}

// Nivel lineal a posición en una escala de -48 a 0 dB.
float meterPosition(float level) {
    return level <= 0.0f ? 0.0f : juce::jlimit(0.0f, 1.0f, 1.0f + 20.0f * std::log10(level) / 48.0f);
}
}

Knob::Knob(const juce::String& label, const juce::String& name, ColourSource colour, double low, double reset, double high)
    : label_(label), colour_(std::move(colour)), reset_(reset) {
    setSliderStyle(juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    setMouseDragSensitivity(170);
    setRange(low, high);
    setValue(reset, juce::dontSendNotification);
    setDoubleClickReturnValue(true, reset);
    setWantsKeyboardFocus(false);
    setTitle(name);
}

void Knob::paint(juce::Graphics& g) {
    auto area = getLocalBounds().toFloat();
    g.setFont(theme::label(10.5f));
    g.setColour(theme::dimText);
    g.drawText(label_, area.removeFromBottom(14.0f), juce::Justification::centred);
    const auto centre = area.getCentre();
    const float outer = 0.5f * std::min(area.getWidth(), area.getHeight()) - 1.0f, inner = outer * 0.68f;
    const auto position = static_cast<float>(valueToProportionOfLength(getValue()));
    const auto origin = static_cast<float>(valueToProportionOfLength(getMinimum() < 0.0 ? reset_ : getMinimum()));
    for (int i = 0; i < kTicks; ++i) {
        const float p = static_cast<float>(i) / (kTicks - 1);
        const bool lit = (p <= position + 0.01f && p >= origin - 0.01f) || (p >= position - 0.01f && p <= origin + 0.01f);
        const float angle = kStart + p * (kEnd - kStart);
        g.setColour(lit ? colour_() : theme::high);
        g.drawLine({centre.getPointOnCircumference(outer - 3.0f, angle), centre.getPointOnCircumference(outer, angle)}, 1.6f);
    }
    g.setColour(theme::high);
    g.fillEllipse(juce::Rectangle<float>(2.0f * inner, 2.0f * inner).withCentre(centre));
    const float angle = kStart + position * (kEnd - kStart);
    g.setColour(theme::text);
    g.drawLine({centre.getPointOnCircumference(inner * 0.35f, angle), centre.getPointOnCircumference(inner, angle)}, 2.0f);
}

Fader::Fader(const juce::String& name, bool vertical, ColourSource colour, double low, double reset, double high)
    : colour_(std::move(colour)) {
    setSliderStyle(vertical ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    setRange(low, high);
    setValue(reset, juce::dontSendNotification);
    setDoubleClickReturnValue(true, reset);
    setSliderSnapsToMousePosition(false); // tocar la pista no debe dar un salto
    setWantsKeyboardFocus(false);
    setTitle(name);
}

void Fader::paint(juce::Graphics& g) {
    const auto area = getLocalBounds().toFloat();
    const auto centre = area.getCentre();
    const auto first = getPositionOfValue(getMinimum()), last = getPositionOfValue(getMaximum());
    const auto at = getPositionOfValue(getValue());
    for (int i = 0; i <= 10; ++i) {
        const float p = first + (last - first) * static_cast<float>(i) / 10.0f;
        const float half = i % 5 == 0 ? 13.0f : 9.0f;
        g.setColour(i % 5 == 0 ? theme::faintText : theme::high);
        if (isVertical()) g.fillRect(centre.x - half, p, 2.0f * half, 1.0f);
        else g.fillRect(p, centre.y - half, 1.0f, 2.0f * half);
    }
    g.setColour(theme::gap);
    if (isVertical()) {
        g.fillRect(centre.x - 2.5f, std::min(first, last), 5.0f, std::abs(last - first));
        drawCap(g, juce::Rectangle<float>(30.0f, 28.0f).withCentre({centre.x, at}), true, colour_());
    } else {
        g.fillRect(std::min(first, last), centre.y - 2.5f, std::abs(last - first), 5.0f);
        drawCap(g, juce::Rectangle<float>(30.0f, 32.0f).withCentre({at, centre.y}), false, colour_());
    }
}

Cell::Cell(const juce::String& text, ColourSource colour) : juce::Button(text), colour_(std::move(colour)) {
    setButtonText(text);
    setWantsKeyboardFocus(false);
}

void Cell::setIcon(Icon icon) {
    if (icon_ == icon) return;
    icon_ = icon;
    repaint();
}

void Cell::setBadge(const juce::String& badge, ColourSource colour) {
    badge_ = badge;
    badgeColour_ = std::move(colour);
    repaint();
}

void Cell::paintButton(juce::Graphics& g, bool over, bool down) {
    if (tab_) {
        const bool lit = getToggleState();
        g.fillAll(lit ? theme::control : down || over ? theme::cell : theme::background);
        g.setColour(!isEnabled() ? theme::faintText : lit ? theme::text : theme::dimText);
        const float width = static_cast<float>(getWidth()) - 4.0f, wanted = juce::GlyphArrangement::getStringWidth(theme::label(11.0f), getButtonText());
        g.setFont(theme::label(wanted > width ? std::max(8.5f, 11.0f * width / wanted) : 11.0f));
        g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
        if (lit) {
            g.setColour(fill_ ? fill_() : theme::text);
            g.fillRect(getLocalBounds().removeFromBottom(2));
        }
        return;
    }
    const bool on = getToggleState();
    const auto area = getLocalBounds();
    auto base = on ? (fill_ ? fill_() : theme::text) : theme::cell;
    if (down) base = base.interpolatedWith(theme::text, on ? 0.35f : 0.18f);
    else if (over) base = base.interpolatedWith(theme::text, 0.05f);
    g.fillAll(base);
    auto ink = on ? juce::Colours::black : colour_ ? colour_() : theme::text;
    if (!isEnabled()) ink = theme::faintText;
    g.setColour(ink);

    auto space = area.toFloat();
    if (icon_ != Icon::none) {
        const bool alone = getButtonText().isEmpty();
        const auto box = juce::Rectangle<float>(16.0f, 16.0f).withCentre({space.getCentreX() - (alone ? 0.0f : 13.0f), space.getCentreY()}).reduced(getHeight() < 36 ? 1.5f : 0.0f);
        juce::Path path;
        if (icon_ == Icon::play) path.addTriangle(box.getX() + 1, box.getY(), box.getRight(), box.getCentreY(), box.getX() + 1, box.getBottom());
        if (icon_ == Icon::pause) {
            path.addRectangle(box.getX() + 2, box.getY(), 4.0f, box.getHeight());
            path.addRectangle(box.getRight() - 6, box.getY(), 4.0f, box.getHeight());
        }
        if (icon_ == Icon::left || icon_ == Icon::right) {
            path.addArrow({box.getX(), box.getCentreY(), box.getRight(), box.getCentreY()}, 1.8f, 8.0f, 6.0f);
            if (icon_ == Icon::left) path.applyTransform(juce::AffineTransform::rotation(juce::MathConstants<float>::pi, box.getCentreX(), box.getCentreY()));
        }
        if (icon_ == Icon::headphones) {
            juce::Path band;
            band.addCentredArc(box.getCentreX(), box.getCentreY() + 1, 7.0f, 7.0f, 0.0f, -1.65f, 1.65f, true);
            juce::PathStrokeType(1.8f).createStrokedPath(path, band);
            path.addRectangle(box.getX(), box.getCentreY(), 4.0f, 7.0f);
            path.addRectangle(box.getRight() - 4, box.getCentreY(), 4.0f, 7.0f);
        }
        g.fillPath(path);
        space.setLeft(box.getRight() + 6.0f);
        if (!alone) {
            g.setFont(theme::strong(getHeight() < 36 ? 12.5f : 14.0f));
            g.drawText(getButtonText(), space, juce::Justification::centredLeft);
        }
        return;
    }
    if (badge_.isNotEmpty()) {
        const bool caption = getButtonText().isNotEmpty() && space.getWidth() >= 54.0f; // si no cabe, basta el número
        const float side = getHeight() < 36 ? 15.0f : 18.0f;
        auto box = juce::Rectangle<float>(side, side).withCentre({!caption ? space.getCentreX() : space.getX() + 14.0f, space.getCentreY()});
        g.setFont(theme::strong(side < 16.0f ? 11.0f : 12.5f));
        if (badgeColour_) {
            g.setColour(badgeColour_());
            g.fillRect(box);
            g.setColour(juce::Colours::black);
        } else {
            g.setColour(theme::faintText);
        }
        g.drawText(badge_, box, juce::Justification::centred);
        if (!caption) return;
        g.setColour(ink);
        g.setFont(theme::label(11.0f));
        g.drawText(getButtonText(), space.withTrimmedLeft(27.0f), juce::Justification::centredLeft);
        return;
    }
    const float height = getHeight() < 36 ? 11.5f : 13.0f;
    g.setFont(theme::strong(height));
    // En dos líneas si no cabe en una, y más estrecho antes que partir una palabra.
    const auto room = static_cast<float>(area.getWidth() - 6);
    float longest = 0.0f;
    for (const auto& word : juce::StringArray::fromTokens(getButtonText(), " ", ""))
        longest = std::max(longest, juce::GlyphArrangement::getStringWidth(theme::strong(height), word));
    if (longest > room) g.setFont(theme::label(juce::jlimit(9.5f, 11.5f, 14.5f * room / longest)));
    g.drawFittedText(getButtonText(), area.reduced(3, 0), juce::Justification::centred, 2, 0.85f);
}

void Cell::buttonStateChanged() {
    if (isDown() == held_) return;
    held_ = isDown();
    if (onHold) onHold(held_);
}

void Cell::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu() && onSecondary) return onSecondary();
    juce::Button::mouseDown(e);
}

void Cell::mouseUp(const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu() && onSecondary) return;
    juce::Button::mouseUp(e);
}

StemCell::StemCell(const juce::String& label, const juce::String& name, ColourSource colour) : label_(label), colour_(std::move(colour)) {
    setSliderStyle(juce::Slider::LinearBar);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    setRange(0.0, 1.0);
    setValue(1.0, juce::dontSendNotification);
    setScrollWheelEnabled(false);
    setWantsKeyboardFocus(false);
    setTitle(name);
}

void StemCell::mouseDown(const juce::MouseEvent&) {
    before_ = getValue();
    dragging_ = false;
}

void StemCell::mouseDrag(const juce::MouseEvent& e) {
    if (!isEnabled() || (!dragging_ && std::abs(e.getDistanceFromDragStartX()) < 8)) return;
    dragging_ = true;
    setValue(before_ + static_cast<double>(e.getDistanceFromDragStartX()) / std::max(1, getWidth()), juce::sendNotificationSync);
}

void StemCell::mouseUp(const juce::MouseEvent&) {
    if (!isEnabled()) return;
    if (!dragging_) {
        if (before_ > 0.0) last_ = before_;
        setValue(before_ > 0.0 ? 0.0 : last_, juce::sendNotificationSync);
    } else if (getValue() > 0.0) {
        last_ = getValue();
    }
}

void StemCell::paint(juce::Graphics& g) {
    const bool on = getValue() > 0.0;
    g.fillAll(on ? theme::control : theme::cell);
    auto area = getLocalBounds();
    const auto bar = area.removeFromBottom(3);
    g.setColour(theme::gap);
    g.fillRect(bar);
    g.setColour(colour_());
    g.fillRect(bar.withWidth(juce::roundToInt(getValue() * bar.getWidth())));
    g.setColour(on ? theme::text : theme::faintText);
    g.setFont(theme::label(getHeight() < 36 ? 11.0f : 12.5f));
    g.drawText(label_, area, juce::Justification::centred);
}

void ViewButton::paintButton(juce::Graphics& g, bool over, bool) {
    const bool on = getToggleState();
    g.fillAll(on ? theme::control : over ? theme::cell : theme::background);
    const auto box = getLocalBounds().toFloat().withSizeKeepingCentre(22.0f, 18.0f);
    const auto a = on ? theme::decks[0].main : theme::dimText, b = on ? theme::decks[1].main : theme::dimText;
    const auto rest = on ? theme::text : theme::faintText;
    const auto block = [&](float x, float y, float w, float h, juce::Colour colour) {
        g.setColour(colour);
        g.fillRect(box.getX() + x, box.getY() + y, w, h);
    };
    if (view_ == 0) { // decks a los lados del mezclador
        block(0, 0, 8, 10, a);
        block(9, 0, 4, 10, rest);
        block(14, 0, 8, 10, b);
    } else if (view_ == 1 || view_ == 2) { // las ondas, una sobre otra
        const float h = view_ == 1 ? 3.0f : 5.0f;
        block(0, 0, 22, h, a);
        block(0, h + 1, 22, h, b);
        if (view_ == 1) {
            block(0, 8, 8, 4, rest);
            block(9, 8, 4, 4, rest);
            block(14, 8, 8, 4, rest);
        }
    } else {
        block(0, 0, 10.5f, 3, a);
        block(11.5f, 0, 10.5f, 3, b);
    }
    for (float y = view_ == 0 ? 12.0f : view_ == 3 ? 5.0f : view_ == 1 ? 14.0f : 13.0f; y < 18.0f; y += 3.0f) block(0, y, 22, 1.5f, rest);
}

void retranslate(juce::Component& root, bool wasEnglish) {
    const auto change = [wasEnglish](const juce::String& text) { return tr(wasEnglish ? lang::change(text, lang::toSpanish()) : text); };
    for (auto* child : root.getChildren()) {
        if (const auto title = child->getTitle(); title.isNotEmpty()) child->setTitle(change(title));
        if (auto* button = dynamic_cast<juce::Button*>(child)) button->setButtonText(change(button->getButtonText()));
        if (auto* knob = dynamic_cast<Knob*>(child)) knob->setLabel(change(knob->label()));
        if (auto* stem = dynamic_cast<StemCell*>(child)) stem->setLabel(change(stem->label()));
        retranslate(*child, wasEnglish);
    }
    root.repaint();
}

void Meter::push(float peak) {
    const float p = meterPosition(peak);
    level_ = std::max(p, level_ - 0.018f);
    if (p >= hold_) {
        hold_ = p;
        holdFrames_ = 50;
    } else if (--holdFrames_ < 0) {
        hold_ = std::max(level_, hold_ - 0.01f);
    }
    const int now = juce::roundToInt(level_ * kSegments), top = juce::roundToInt(hold_ * kSegments);
    if (now == drawn_ && top == drawnHold_) return;
    drawn_ = now;
    drawnHold_ = top;
    repaint();
}

void Meter::paint(juce::Graphics& g) {
    g.fillAll(theme::gap);
    const float step = static_cast<float>(getHeight()) / kSegments;
    for (int i = 0; i < kSegments; ++i) {
        const float p = static_cast<float>(i) / (kSegments - 1);
        const bool lit = i < drawn_ || (i == drawnHold_ - 1 && drawnHold_ > 0);
        const float scaled = (0.15f + 0.65f * p) * 5.0f;
        const auto index = static_cast<size_t>(std::min(4.0f, scaled));
        auto colour = theme::heat[index].interpolatedWith(theme::heat[index + 1], scaled - static_cast<float>(index));
        if (i == kSegments - 1) colour = theme::error;
        g.setColour(lit ? colour : theme::cell);
        g.fillRect(1.0f, static_cast<float>(getHeight()) - static_cast<float>(i + 1) * step, static_cast<float>(getWidth()) - 2.0f, step - 1.0f);
    }
}
