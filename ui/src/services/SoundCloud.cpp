#include "RemoteSource.h"
#include "ServiceError.h"

// Búsqueda y listas. El audio no se carga en los decks hasta que SoundCloud confirme que
// sus condiciones lo permiten: véase docs/fuentes-streaming.md.
namespace {
constexpr auto kLiked = "liked";
constexpr int kMaxTracks = 1000;

class SoundCloud : public RemoteSource {
public:
    SoundCloud(const juce::File& folder, const juce::String& api, const juce::String& accounts)
        : RemoteSource({"SoundCloud", accounts + "/authorize", accounts + "/oauth/token", api, "OAuth", {}, 8917, true}, folder),
          api_(api) {}

    bool canSearch() const override { return true; }
    juce::String developerPage() const override { return "https://soundcloud.com/you/apps"; }
    juce::String redirectToRegister() const override { return "http://127.0.0.1:8917/callback"; }

    std::vector<RemotePlaylist> playlists() override {
        std::vector<RemotePlaylist> result{{kLiked, "Me gusta", -1}};
        eachPage(api_ + "/me/playlists?show_tracks=false&linked_partitioning=true&limit=200", [&](const juce::var& p) {
            const auto id = p["urn"].toString();
            if (id.isNotEmpty()) result.push_back({id, p["title"].toString(),
                                                   p.hasProperty("track_count") ? static_cast<int>(p["track_count"]) : -1});
            return true;
        });
        return result;
    }

    std::vector<RemoteTrack> tracks(const juce::String& id) override {
        return collect(id == kLiked ? "/me/likes/tracks?" : "/playlists/" + juce::URL::addEscapeChars(id, true) + "/tracks?", kMaxTracks);
    }

    std::vector<RemoteTrack> search(const juce::String& text) override {
        return collect("/tracks?q=" + juce::URL::addEscapeChars(text, true) + "&", 50);
    }

    void disconnect() override {
        // Las condiciones piden retirar también el permiso en su lado. Si falla, se borra igualmente aquí.
        try {
            session_.post(api_ + "/disconnect");
        } catch (const ServiceError&) {
            session_.forget();
            throw ServiceError(juce::String::fromUTF8("Cuenta borrada de VYNL, pero SoundCloud no ha confirmado la retirada del permiso."));
        }
        session_.forget();
    }

private:
    std::vector<RemoteTrack> collect(const juce::String& path, int maximum) {
        std::vector<RemoteTrack> result;
        eachPage(api_ + path + "access=playable,preview,blocked&linked_partitioning=true&limit=" + juce::String(std::min(200, maximum)),
                 [&](const juce::var& t) {
            const auto credited = t["metadata_artist"].toString();
            result.push_back({t["title"].toString(), credited.isNotEmpty() ? credited : t["user"]["username"].toString(),
                              t["permalink_url"].toString(), static_cast<double>(t["duration"]) / 1000.0,
                              t["access"].toString() == "playable"});
            return static_cast<int>(result.size()) < maximum;
        });
        return result;
    }

    template <typename Function>
    void eachPage(juce::String url, Function&& use) {
        while (url.isNotEmpty()) {
            const auto page = session_.get(url); // comprueba que la siguiente página sea de SoundCloud
            const auto* items = page["collection"].getArray();
            if (items == nullptr) throw ServiceError(juce::String::fromUTF8("SoundCloud ha enviado una respuesta que no se entiende."));
            for (const auto& item : *items) if (!use(item)) return;
            url = page["next_href"].toString();
        }
    }

    const juce::String api_;
};
}

std::unique_ptr<RemoteSource> makeSoundCloud(const juce::File& folder, const juce::String& api, const juce::String& accounts) {
    return std::make_unique<SoundCloud>(folder, api, accounts);
}
