#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <optional>

// Hot cues que el usuario ha cambiado en VYNL, por archivo. La colección de Traktor no se toca.
class CueStore {
public:
    using Cues = std::array<double, 8>; // milisegundos; negativo = vacío

    explicit CueStore(juce::File file) : file_(std::move(file)), data_(juce::JSON::parse(file_)) {
        if (data_.getDynamicObject() != nullptr) return;
        // Ilegible: se guarda una copia, porque al guardar se escribe encima.
        if (file_.getSize() > 0) file_.copyFileTo(file_.getSiblingFile(file_.getFileName() + ".copia"));
        data_ = juce::var(new juce::DynamicObject());
    }
    std::optional<Cues> find(const juce::File& track) const {
        const auto* list = data_.getProperty(track.getFullPathName(), {}).getArray();
        if (list == nullptr || list->size() != 8) return {};
        Cues cues;
        for (int i = 0; i < 8; ++i) cues[static_cast<size_t>(i)] = static_cast<double>((*list)[i]);
        return cues;
    }
    bool save(const juce::File& track, const Cues& cues) {
        juce::Array<juce::var> list;
        for (const double c : cues) list.add(c);
        data_.getDynamicObject()->setProperty(track.getFullPathName(), list);
        return file_.getParentDirectory().createDirectory().wasOk() && file_.replaceWithText(juce::JSON::toString(data_, true));
    }

private:
    const juce::File file_;
    juce::var data_;
};
