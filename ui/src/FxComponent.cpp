#include "FxComponent.h"

namespace {
constexpr auto kTypesKey = "fxTypes";
constexpr auto kAssignKey = "fxAssign";
constexpr std::array<const char*, 6> kInitial{"Delay", "Reverb", "Filter LFO", "Beatmasher 2", "Gater", "Flanger"};
ColourSource neutral() { return [] { return theme::text; }; }

const vynl::FxInfo& infoOf(vynl::FxType type) { return vynl::fxCatalog()[static_cast<size_t>(type)]; }

const vynl::FxInfo* byName(const juce::String& name) {
    for (const auto& info : vynl::fxCatalog())
        if (name == info.name) return &info;
    return nullptr;
}
}

FxComponent::Slot::Slot(const juce::String& place)
    : amount("", tr("Parámetro del efecto ") + place, neutral(), 0.0, 0.5, 1.0) {
    on.setTitle(tr("Efecto ") + place);
    on.setClickingTogglesState(true);
    list.setTitle(tr("Elegir efecto ") + place);
}

FxComponent::Unit::Unit(int index)
    : mix("FX " + juce::String(index + 1), tr("Mezcla de FX ") + juce::String(index + 1), neutral(), 0.0, 0.5, 1.0) {
    for (size_t d = 0; d < 2; ++d) {
        assign[d].setButtonText(d == 0 ? "A" : "B");
        assign[d].setTitle("FX " + juce::String(index + 1) + tr(" en ") + (d == 0 ? "A" : "B"));
        assign[d].setFillWhenOn([d] { return theme::decks[d].main; });
        assign[d].setClickingTogglesState(true);
    }
    for (int s = 0; s < vynl::kFxSlots; ++s)
        slots[static_cast<size_t>(s)] = std::make_unique<Slot>(juce::String(index + 1) + "." + juce::String(s + 1));
}

FxComponent::FxComponent(vynl::Engine& engine, juce::PropertiesFile& settings) : engine_(engine), settings_(settings) {
    setOpaque(true);
    const auto types = juce::StringArray::fromTokens(settings.getValue(kTypesKey), "|", "");
    const auto assigned = settings.getValue(kAssignKey, "1001"); // la 1 en A y la 2 en B
    for (int u = 0; u < vynl::kFxUnits; ++u) {
        auto& unit = *(units_[static_cast<size_t>(u)] = std::make_unique<Unit>(u));
        for (int d = 0; d < 2; ++d) {
            auto& cell = unit.assign[static_cast<size_t>(d)];
            cell.setToggleState(assigned[2 * u + d] == '1', juce::dontSendNotification);
            engine_.setFxAssign(u, d, cell.getToggleState());
            cell.onClick = [this, &cell, u, d] {
                engine_.setFxAssign(u, d, cell.getToggleState());
                save();
            };
            addAndMakeVisible(cell);
        }
        unit.mix.onValueChange = [this, &unit, u] { engine_.setFxMix(u, static_cast<float>(unit.mix.getValue())); };
        unit.mix.onValueChange();
        addAndMakeVisible(unit.mix);
        for (int s = 0; s < vynl::kFxSlots; ++s) {
            auto& slot = *unit.slots[static_cast<size_t>(s)];
            slot.amount.onValueChange = [this, &slot, u, s] { engine_.setFxAmount(u, s, static_cast<float>(slot.amount.getValue())); };
            slot.on.onClick = [this, &slot, u, s] { engine_.setFxOn(u, s, slot.on.getToggleState()); };
            slot.on.onSecondary = [this, u, s] { showMenu(u, s); };
            slot.list.onClick = [this, u, s] { showMenu(u, s); };
            for (auto* c : std::initializer_list<juce::Component*>{&slot.amount, &slot.on, &slot.list}) addAndMakeVisible(c);
            const auto place = 3 * u + s;
            const auto* saved = byName(types[place]);
            const auto& info = saved != nullptr ? *saved : *byName(kInitial[static_cast<size_t>(place)]);
            slot.type = info.type;
        }
    }
    for (int u = 0; u < vynl::kFxUnits; ++u)
        for (int s = 0; s < vynl::kFxSlots; ++s)
            choose(u, s, units_[static_cast<size_t>(u)]->slots[static_cast<size_t>(s)]->type);
}

void FxComponent::choose(int u, int s, vynl::FxType type) {
    auto& slot = *units_[static_cast<size_t>(u)]->slots[static_cast<size_t>(s)];
    const auto& info = infoOf(type);
    const bool changed = slot.type != type;
    slot.type = type;
    engine_.setFxType(u, s, type);
    slot.on.setButtonText(info.name);
    slot.amount.setLabel(tr(info.knob));
    slot.amount.setDoubleClickReturnValue(true, info.initial);
    slot.amount.setValue(info.initial, juce::dontSendNotification);
    slot.amount.onValueChange();
    if (changed) save();
}

void FxComponent::showMenu(int u, int s) {
    auto& slot = *units_[static_cast<size_t>(u)]->slots[static_cast<size_t>(s)];
    juce::PopupMenu menu;
    std::vector<const char*> families;
    for (const auto& info : vynl::fxCatalog())
        if (std::find_if(families.begin(), families.end(), [&](auto* f) { return juce::String::fromUTF8(f) == juce::String::fromUTF8(info.family); }) == families.end())
            families.push_back(info.family);
    int inColumn = 0;
    for (const auto* family : families) {
        std::vector<const vynl::FxInfo*> members;
        for (const auto& info : vynl::fxCatalog())
            if (juce::String::fromUTF8(info.family) == juce::String::fromUTF8(family)) members.push_back(&info);
        const int height = static_cast<int>(members.size()) + 1;
        if (inColumn > 0 && inColumn + height > 15) {
            menu.addColumnBreak();
            inColumn = 0;
        }
        inColumn += height;
        menu.addSectionHeader(tr(family));
        for (const auto* info : members) menu.addItem(static_cast<int>(info->type) + 1, info->name, true, info->type == slot.type);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(slot.list).withStandardItemHeight(34),
        [safe = SafePointer(this), u, s](int chosen) {
            if (safe != nullptr && chosen > 0) safe->choose(u, s, static_cast<vynl::FxType>(chosen - 1));
        });
}

void FxComponent::setTwoLines(bool on) {
    if (twoLines_ == on) return;
    twoLines_ = on;
    resized();
    repaint();
}

int FxComponent::activeCount() const {
    int count = 0;
    for (const auto& unit : units_)
        if (unit->assign[0].getToggleState() || unit->assign[1].getToggleState())
            for (const auto& slot : unit->slots) count += slot->on.getToggleState();
    return count;
}

void FxComponent::rename() {
    for (auto& unit : units_)
        for (auto& slot : unit->slots) {
            slot->on.setButtonText(infoOf(slot->type).name);
            slot->amount.setLabel(tr(infoOf(slot->type).knob));
        }
}

void FxComponent::save() {
    juce::StringArray types;
    juce::String assigned;
    for (const auto& unit : units_) {
        for (const auto& slot : unit->slots) types.add(infoOf(slot->type).name);
        for (const auto& cell : unit->assign) assigned << (cell.getToggleState() ? "1" : "0");
    }
    settings_.setValue(kTypesKey, types.joinIntoString("|"));
    settings_.setValue(kAssignKey, assigned);
}

void FxComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::gap);
    g.setColour(theme::background);
    for (const auto& unit : units_) {
        g.fillRect(unit->mix.getBounds().expanded(0, 2));
        for (const auto& slot : unit->slots) g.fillRect(slot->amount.getBounds().expanded(0, 2));
    }
}

void FxComponent::resized() {
    auto area = getLocalBounds();
    for (size_t u = 0; u < units_.size(); ++u) {
        auto row = u == 0 ? area.removeFromLeft((area.getWidth() - 3) / 2) : area.withTrimmedLeft(3);
        auto& unit = *units_[u];
        if (twoLines_) {
            auto column = row.removeFromLeft(44);
            unit.assign[0].setBounds(column.removeFromTop((column.getHeight() - 1) / 2));
            unit.assign[1].setBounds(column.withTrimmedTop(1));
            row.removeFromLeft(1);
        } else for (auto& cell : unit.assign) {
            cell.setBounds(row.removeFromLeft(38));
            row.removeFromLeft(1);
        }
        unit.mix.setBounds(row.removeFromLeft(48).reduced(0, 2));
        row.removeFromLeft(1);
        for (int s = 0; s < vynl::kFxSlots; ++s) {
            auto& slot = *unit.slots[static_cast<size_t>(s)];
            auto box = row.removeFromLeft((row.getWidth() - (vynl::kFxSlots - 1 - s)) / (vynl::kFxSlots - s));
            row.removeFromLeft(1);
            slot.amount.setBounds(box.removeFromLeft(46).reduced(0, 2));
            if (twoLines_) {
                slot.list.setBounds(box.removeFromBottom((box.getHeight() - 1) / 2));
                box.removeFromBottom(1);
            } else {
                slot.list.setBounds(box.removeFromRight(28));
                box.removeFromRight(1);
            }
            slot.on.setBounds(box);
        }
    }
}
