#include "Theme.h"
#include <BinaryData.h>

namespace {
const juce::var& data() {
    static const auto json = juce::JSON::parse(
        juce::String::fromUTF8(BinaryData::perfiles_json, BinaryData::perfiles_jsonSize));
    return json;
}
}

const std::vector<theme::Profile>& theme::profiles() {
    static const auto list = [] {
        std::vector<Profile> result;
        for (int i = 0; i < data().size(); ++i)
            result.push_back({data()[i]["id"].toString(), data()[i]["nombre"].toString()});
        return result;
    }();
    return list;
}

namespace {
juce::Font embedded(const char* data, int size, float height) {
    // createSystemTypefaceFor reutiliza la fuente ya cargada.
    return juce::Font(juce::FontOptions(juce::Typeface::createSystemTypefaceFor(data, static_cast<size_t>(size))).withPointHeight(height));
}
}
#define VYNL_FONT(function, file) \
    juce::Font theme::function(float height) { \
        static const auto font = embedded(BinaryData::file##_ttf, BinaryData::file##_ttfSize, 14.0f); \
        return font.withPointHeight(height); \
    }
VYNL_FONT(body, Texto)
VYNL_FONT(strong, Fuerte)
VYNL_FONT(label, Rotulo)
VYNL_FONT(display, Deck)
#undef VYNL_FONT

juce::String theme::apply(const juce::String& id, juce::LookAndFeel& look) {
    int index = 0;
    for (int i = 0; i < data().size(); ++i)
        if (data()[i]["id"].toString() == id) index = i;
    const auto profile = data()[index];
    const auto colour = [&profile](const char* key) {
        return juce::Colour::fromString("ff" + profile[key].toString().substring(1));
    };
    gap = colour("k");
    background = colour("ch");
    panel = background.interpolatedWith(juce::Colours::black, 0.55f);
    cell = colour("ch2");
    control = colour("ch3");
    high = colour("hi");
    text = colour("t");
    dimText = colour("t2");
    faintText = colour("t3");
    decks = {DeckColours{colour("a"), colour("a0"), colour("a2")}, DeckColours{colour("b"), colour("b0"), colour("b2")}};
    for (int i = 0; i < 6; ++i)
        heat[static_cast<size_t>(i)] = juce::Colour::fromString("ff" + profile["termica"][i].toString().substring(1));
    static const char* const standardCues[] = {"#ff7a1a", "#4aa8ff", "#ffe046", "#ff4fa0", "#22c55e", "#b48cff", "#ff3b30", "#e9e9e6"};
    for (int i = 0; i < 8; ++i)
        hotCues[static_cast<size_t>(i)] = juce::Colour::fromString(
            "ff" + (profile["cues"].isArray() ? profile["cues"][i].toString() : juce::String(standardCues[i])).substring(1));
    play = colour("go");
    cue = colour("cue");
    error = colour("al");

    const auto black = juce::Colours::black;
    for (const auto& [role, value] : std::initializer_list<std::pair<int, juce::Colour>>{
             {juce::ResizableWindow::backgroundColourId, background},
             {juce::TextButton::buttonColourId, control}, {juce::TextButton::buttonOnColourId, text},
             {juce::TextButton::textColourOffId, text}, {juce::TextButton::textColourOnId, black},
             {juce::ToggleButton::textColourId, text}, {juce::ToggleButton::tickColourId, text},
             {juce::Label::textColourId, text},
             {juce::Slider::thumbColourId, text}, {juce::Slider::trackColourId, dimText},
             {juce::Slider::backgroundColourId, control},
             {juce::ListBox::backgroundColourId, panel}, {juce::ListBox::textColourId, text},
             {juce::ScrollBar::thumbColourId, dimText},
             {juce::TextEditor::backgroundColourId, panel}, {juce::TextEditor::textColourId, text},
             {juce::TextEditor::outlineColourId, control}, {juce::TextEditor::focusedOutlineColourId, text},
             {juce::TextEditor::highlightColourId, control}, {juce::TextEditor::highlightedTextColourId, text},
             {juce::CaretComponent::caretColourId, text},
             {juce::ComboBox::backgroundColourId, control}, {juce::ComboBox::textColourId, text},
             {juce::ComboBox::arrowColourId, dimText},
             {juce::PopupMenu::backgroundColourId, cell}, {juce::PopupMenu::textColourId, text},
             {juce::PopupMenu::highlightedBackgroundColourId, text}, {juce::PopupMenu::highlightedTextColourId, black}})
        look.setColour(role, value);
    return profile["id"].toString();
}

void theme::Look::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& base,
                                       bool over, bool down) {
    const auto colour = down ? base.brighter(0.35f) : over ? base.brighter(0.12f) : base;
    g.setColour(button.isEnabled() ? colour : colour.withMultipliedAlpha(0.45f));
    g.fillRect(button.getLocalBounds());
}

void theme::Look::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) {
    g.fillAll(box.findColour(juce::ComboBox::backgroundColourId));
    const auto x = static_cast<float>(width) - 18.0f, y = 0.5f * static_cast<float>(height);
    juce::Path arrow;
    arrow.addTriangle(x - 5.0f, y - 3.0f, x + 5.0f, y - 3.0f, x, y + 4.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.fillPath(arrow);
}
