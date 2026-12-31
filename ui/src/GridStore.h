#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <optional>

// Rejillas corregidas en VYNL, por archivo. La colección de Traktor no se toca.
class GridStore {
public:
    struct Saved {
        double firstMs = 0.0, bpm = 0.0;
    };

    explicit GridStore(juce::File file) : file_(std::move(file)) {
        const auto data = juce::JSON::parse(file_);
        if (const auto* object = data.getDynamicObject())
            for (const auto& entry : object->getProperties()) {
                const Saved saved{entry.value.getProperty("primero", -1.0), entry.value.getProperty("bpm", 0.0)};
                if (saved.firstMs >= 0.0 && saved.bpm > 0.0) grids_[entry.name.toString()] = saved;
            }
        else if (file_.getSize() > 0) // ilegible: se guarda una copia, porque al guardar se escribe encima
            file_.copyFileTo(file_.getSiblingFile(file_.getFileName() + ".copia"));
    }
    std::optional<Saved> find(const juce::File& track) const {
        const auto it = grids_.find(track.getFullPathName());
        return it != grids_.end() ? std::optional(it->second) : std::nullopt;
    }
    bool save(const juce::File& track, Saved saved) {
        grids_[track.getFullPathName()] = saved;
        return write();
    }
    bool remove(const juce::File& track) { return grids_.erase(track.getFullPathName()) == 0 || write(); }
    const std::map<juce::String, Saved>& all() const { return grids_; }

private:
    bool write() const {
        auto* object = new juce::DynamicObject();
        const juce::var data(object);
        for (const auto& [path, saved] : grids_) {
            auto* one = new juce::DynamicObject();
            one->setProperty("primero", saved.firstMs);
            one->setProperty("bpm", saved.bpm);
            object->setProperty(path, juce::var(one));
        }
        return file_.getParentDirectory().createDirectory().wasOk() && file_.replaceWithText(juce::JSON::toString(data));
    }

    const juce::File file_;
    std::map<juce::String, Saved> grids_;
};
