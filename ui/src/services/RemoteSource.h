#pragma once
#include <memory>
#include <vector>
#include "OAuthSession.h"

struct RemoteTrack {
    juce::String title, artist, url;
    double seconds = 0.0;
    bool playable = true; // el servicio permite escucharla entera
};

struct RemotePlaylist {
    juce::String id, name;
    int count = -1; // -1 = no se sabe
};

// Servicio de música conectado. Los métodos bloquean y lanzan ServiceError.
class RemoteSource {
public:
    virtual ~RemoteSource() = default;
    OAuthSession& session() { return session_; }

    virtual bool canSearch() const = 0;
    virtual juce::String developerPage() const = 0; // donde se consigue el Client ID
    virtual juce::String redirectToRegister() const = 0;
    virtual std::vector<RemotePlaylist> playlists() = 0;
    virtual std::vector<RemoteTrack> tracks(const juce::String& playlistId) = 0;
    virtual std::vector<RemoteTrack> search(const juce::String& text) = 0;
    virtual void disconnect() { session_.forget(); }

protected:
    RemoteSource(OAuthConfig config, juce::File folder) : session_(std::move(config), std::move(folder)) {}
    OAuthSession session_;
};

// apiRoot y accountsRoot solo se cambian en las pruebas.
std::unique_ptr<RemoteSource> makeSpotify(const juce::File& folder,
    const juce::String& apiRoot = "https://api.spotify.com", const juce::String& accountsRoot = "https://accounts.spotify.com");
std::unique_ptr<RemoteSource> makeSoundCloud(const juce::File& folder,
    const juce::String& apiRoot = "https://api.soundcloud.com", const juce::String& accountsRoot = "https://secure.soundcloud.com");
