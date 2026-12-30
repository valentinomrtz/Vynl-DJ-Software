#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>

struct OAuthConfig {
    juce::String service;      // nombre visible, también para el archivo de credenciales
    juce::String authorizeUrl;
    juce::String tokenUrl;
    juce::String apiBase;      // las peticiones solo pueden ir a esta dirección
    juce::String authScheme;   // "Bearer" u "OAuth"
    juce::String scope;
    int port = 0;              // puerto local de retorno; 0 = cualquiera libre
    bool needsSecret = false;
};

// Sesión OAuth con PKCE y retorno a 127.0.0.1. Sus métodos bloquean: se llaman desde un
// único hilo de trabajo, nunca desde el de la interfaz.
class OAuthSession {
public:
    OAuthSession(OAuthConfig config, juce::File folder);

    const OAuthConfig& config() const { return config_; }
    juce::String clientId() const;
    bool connected() const;
    bool remembered() const { return saved_; } // si la sesión sobrevivirá al cierre

    // Abre el navegador y espera a que el usuario acepte. Lanza ServiceError.
    void login(const juce::String& clientId, const juce::String& clientSecret,
               const std::function<void(const juce::URL&)>& openBrowser, const std::atomic<bool>& cancelled);
    void forget(); // borra las credenciales guardadas

    // GET autenticado que devuelve JSON. Renueva el permiso si hace falta.
    juce::var get(const juce::String& url);
    void post(const juce::String& url);

private:
    struct Response { int status = 0; juce::String body; int retryAfter = 0; };
    Response request(const juce::String& url, const juce::String& form, const juce::String& headers, bool post) const;
    Response authorised(const juce::String& url, bool post);
    void requestToken(const juce::String& form);
    void refresh();
    juce::String waitForCode(juce::StreamingSocket& server, const juce::String& state,
                             const std::atomic<bool>& cancelled) const;
    void persist();

    const OAuthConfig config_;
    const juce::File file_;
    mutable juce::CriticalSection lock_; // protege los campos que lee la interfaz
    juce::String clientId_, clientSecret_, refreshToken_, accessToken_;
    juce::int64 expiresAt_ = 0;
    std::atomic<bool> saved_{false};
};
