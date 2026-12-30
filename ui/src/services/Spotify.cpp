#include "RemoteSource.h"
#include "ServiceError.h"

// Solo metadatos. Las condiciones de Spotify no permiten mezclar su audio y ninguna API
// lo entrega: véase docs/fuentes-streaming.md. Tampoco se guarda nada de esto en disco.
namespace {
constexpr auto kLiked = "liked";

class Spotify : public RemoteSource {
public:
    Spotify(const juce::File& folder, const juce::String& api, const juce::String& accounts)
        : RemoteSource({"Spotify", accounts + "/authorize", accounts + "/api/token", api, "Bearer",
                        "playlist-read-private playlist-read-collaborative user-library-read", 0, false}, folder),
          api_(api + "/v1") {}

    bool canSearch() const override { return false; }
    juce::String developerPage() const override { return "https://developer.spotify.com/dashboard"; }
    // Con PKCE, Spotify acepta cualquier puerto si la ruta coincide.
    juce::String redirectToRegister() const override { return "http://127.0.0.1:8000/callback"; }

    std::vector<RemotePlaylist> playlists() override {
        std::vector<RemotePlaylist> result{{kLiked, "Canciones que te gustan", -1}};
        eachPage(api_ + "/me/playlists", 50, [&](const juce::var& p) {
            if (p["id"].toString().isNotEmpty())
                result.push_back({p["id"].toString(), p["name"].toString(),
                                  p["items"].isObject() ? static_cast<int>(p["items"]["total"]) : -1});
        });
        return result;
    }

    std::vector<RemoteTrack> tracks(const juce::String& id) override {
        std::vector<RemoteTrack> result;
        const bool liked = id == kLiked;
        if (!liked && !id.containsOnly("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"))
            throw ServiceError(juce::String::fromUTF8("Lista no válida."));
        eachPage(liked ? api_ + "/me/tracks" : api_ + "/playlists/" + id + "/items", liked ? 50 : 100,
                 [&](const juce::var& entry) {
            const auto item = liked ? entry["track"] : entry["item"];
            if (item["type"].toString() != "track") return; // episodios y canciones retiradas
            juce::StringArray artists;
            if (const auto* list = item["artists"].getArray())
                for (const auto& a : *list) artists.add(a["name"].toString());
            result.push_back({item["name"].toString(), artists.joinIntoString(", "),
                              item["external_urls"]["spotify"].toString(),
                              static_cast<double>(item["duration_ms"]) / 1000.0, true});
        });
        return result;
    }

    std::vector<RemoteTrack> search(const juce::String&) override { return {}; }

private:
    template <typename Function>
    void eachPage(const juce::String& url, int limit, Function&& use) {
        for (int offset = 0;; offset += limit) {
            const auto page = session_.get(url + "?limit=" + juce::String(limit) + "&offset=" + juce::String(offset));
            const auto* items = page["items"].getArray();
            if (items == nullptr) throw ServiceError(juce::String::fromUTF8("Spotify ha enviado una respuesta que no se entiende."));
            for (const auto& item : *items) use(item);
            if (items->isEmpty() || page["next"].toString().isEmpty()) return;
        }
    }

    const juce::String api_;
};
}

std::unique_ptr<RemoteSource> makeSpotify(const juce::File& folder, const juce::String& api, const juce::String& accounts) {
    return std::make_unique<Spotify>(folder, api, accounts);
}
