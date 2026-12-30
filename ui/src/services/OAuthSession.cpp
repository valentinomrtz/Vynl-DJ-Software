#include "OAuthSession.h"
#include <juce_cryptography/juce_cryptography.h>
#include <random>
#include "SecretStore.h"
#include "ServiceError.h"

namespace {
constexpr int kTimeoutMs = 15000;
constexpr int kLoginMs = 5 * 60 * 1000;
constexpr auto kPath = "/callback";

juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

juce::String base64Url(const void* data, size_t size) {
    return juce::Base64::toBase64(data, size).replaceCharacters("+/", "-_").removeCharacters("=");
}

juce::String randomText() {
    std::random_device random; // criptográfico en Windows, Linux y macOS
    juce::uint32 words[12];
    for (auto& w : words) w = random();
    return base64Url(words, sizeof(words));
}

juce::String encode(const juce::String& value) { return juce::URL::addEscapeChars(value, true); }

juce::String form(std::initializer_list<std::pair<const char*, juce::String>> fields) {
    juce::StringArray parts;
    for (const auto& [name, value] : fields) parts.add(juce::String(name) + "=" + encode(value));
    return parts.joinIntoString("&");
}
}

OAuthSession::OAuthSession(OAuthConfig config, juce::File folder)
    : config_(std::move(config)), file_(folder.getChildFile(config_.service.toLowerCase() + ".cred")) {
    const auto stored = juce::JSON::parse(secrets::load(file_));
    clientId_ = stored["client_id"].toString();
    clientSecret_ = stored["client_secret"].toString();
    refreshToken_ = stored["refresh_token"].toString();
    saved_ = refreshToken_.isNotEmpty();
}

juce::String OAuthSession::clientId() const { const juce::ScopedLock l(lock_); return clientId_; }
bool OAuthSession::connected() const { const juce::ScopedLock l(lock_); return refreshToken_.isNotEmpty(); }

void OAuthSession::persist() {
    auto* object = new juce::DynamicObject();
    const juce::var data(object);
    object->setProperty("client_id", clientId_);
    object->setProperty("client_secret", clientSecret_);
    object->setProperty("refresh_token", refreshToken_);
    saved_ = secrets::save(file_, juce::JSON::toString(data, true));
}

void OAuthSession::forget() {
    const juce::ScopedLock l(lock_);
    refreshToken_.clear();
    accessToken_.clear();
    clientSecret_.clear();
    file_.deleteFile();
    saved_ = false;
}

OAuthSession::Response OAuthSession::request(const juce::String& url, const juce::String& body,
                                             const juce::String& headers, bool post) const {
    auto target = juce::URL(url);
    if (post) target = target.withPOSTData(body);
    Response response;
    juce::StringPairArray received;
    // Sin redirecciones: el permiso no debe acabar en otro servidor.
    const auto stream = target.createInputStream(
        juce::URL::InputStreamOptions(post ? juce::URL::ParameterHandling::inPostData
                                           : juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders("Accept: application/json\r\n" + headers)
            .withConnectionTimeoutMs(kTimeoutMs).withNumRedirectsToFollow(0)
            .withStatusCode(&response.status).withResponseHeaders(&received)
            .withHttpRequestCmd(post ? "POST" : "GET"));
    if (stream == nullptr || response.status == 0)
        throw ServiceError(utf8("No se puede conectar con ") + config_.service + utf8(". Revisa la conexión a Internet."));
    response.body = stream->readEntireStreamAsString();
    received.setIgnoresCase(true);
    response.retryAfter = received["Retry-After"].getIntValue();
    return response;
}

void OAuthSession::requestToken(const juce::String& fields) {
    const auto response = request(config_.tokenUrl, fields,
                                  "Content-Type: application/x-www-form-urlencoded\r\n", true);
    const auto json = juce::JSON::parse(response.body);
    if (response.status != 200 || json["access_token"].toString().isEmpty()) {
        const auto reason = json["error"].toString();
        if (reason == "invalid_grant") {
            const juce::ScopedLock l(lock_);
            refreshToken_.clear();
            accessToken_.clear();
            persist();
            throw LoginRequired(utf8("El permiso de ") + config_.service + utf8(" ha caducado. Vuelve a conectar la cuenta."));
        }
        if (reason == "invalid_client")
            throw ServiceError(config_.service + utf8(" no reconoce el Client ID") + (config_.needsSecret ? " o el Client Secret." : "."));
        throw ServiceError(config_.service + utf8(" ha rechazado la conexión (código ") + juce::String(response.status) + ").");
    }
    const juce::ScopedLock l(lock_);
    accessToken_ = json["access_token"].toString();
    expiresAt_ = juce::Time::currentTimeMillis() + static_cast<juce::int64>(json["expires_in"]) * 1000;
    // Algunos servicios cambian el refresh token en cada uso; otros no lo devuelven.
    if (const auto renewed = json["refresh_token"].toString(); renewed.isNotEmpty()) refreshToken_ = renewed;
    persist();
}

void OAuthSession::refresh() {
    if (refreshToken_.isEmpty()) throw LoginRequired(utf8("Conecta tu cuenta de ") + config_.service + ".");
    auto fields = form({{"grant_type", "refresh_token"}, {"client_id", clientId_}, {"refresh_token", refreshToken_}});
    if (config_.needsSecret) fields << "&" << form({{"client_secret", clientSecret_}});
    requestToken(fields);
}

void OAuthSession::login(const juce::String& id, const juce::String& secret,
                         const std::function<void(const juce::URL&)>& openBrowser,
                         const std::atomic<bool>& cancelled) {
    if (id.isEmpty() || (config_.needsSecret && secret.isEmpty()))
        throw ServiceError(config_.needsSecret ? "Faltan el Client ID o el Client Secret." : "Falta el Client ID.");

    juce::StreamingSocket server;
    if (!server.createListener(config_.port, "127.0.0.1"))
        throw ServiceError(utf8("No se puede abrir el puerto local ") + juce::String(config_.port)
                           + utf8(". Cierra el programa que lo esté usando y vuelve a probar."));
    const auto redirect = "http://127.0.0.1:" + juce::String(server.getBoundPort()) + kPath;
    const auto verifier = randomText(), state = randomText();
    const auto ascii = verifier.toStdString();
    const auto hash = juce::SHA256(ascii.data(), ascii.size()).getRawData();
    auto query = form({{"client_id", id}, {"response_type", "code"}, {"redirect_uri", redirect},
                       {"code_challenge_method", "S256"},
                       {"code_challenge", base64Url(hash.getData(), hash.getSize())}, {"state", state}});
    if (config_.scope.isNotEmpty()) query << "&" << form({{"scope", config_.scope}});
    openBrowser(juce::URL::createWithoutParsing(config_.authorizeUrl + "?" + query));

    const auto code = waitForCode(server, state, cancelled);
    {
        const juce::ScopedLock l(lock_);
        clientId_ = id;
        clientSecret_ = config_.needsSecret ? secret : juce::String();
    }
    auto fields = form({{"grant_type", "authorization_code"}, {"client_id", id}, {"code", code},
                        {"redirect_uri", redirect}, {"code_verifier", verifier}});
    if (config_.needsSecret) fields << "&" << form({{"client_secret", secret}});
    requestToken(fields);
    if (!connected()) throw ServiceError(config_.service + utf8(" no ha devuelto un permiso duradero."));
}

juce::String OAuthSession::waitForCode(juce::StreamingSocket& server, const juce::String& state,
                                       const std::atomic<bool>& cancelled) const {
    const auto deadline = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(kLoginMs);
    while (juce::Time::getMillisecondCounter() < deadline) {
        if (cancelled) throw ServiceError(utf8("Conexión cancelada."));
        if (server.waitUntilReady(true, 200) != 1) continue;
        const std::unique_ptr<juce::StreamingSocket> client(server.waitForNextConnection());
        if (client == nullptr) continue;

        juce::String received;
        char buffer[2048];
        while (received.length() < 16384 && !received.contains("\r\n\r\n") && client->waitUntilReady(true, 1000) == 1) {
            const int count = client->read(buffer, sizeof(buffer), false);
            if (count <= 0) break;
            received += juce::String::fromUTF8(buffer, count);
        }
        const auto target = received.fromFirstOccurrenceOf("GET ", false, false).upToFirstOccurrenceOf(" ", false, false);
        const auto reply = [&](const char* status, const juce::String& text) {
            const auto page = "<!doctype html><meta charset=utf-8><title>VYNL</title><body style=\"background:#141414;"
                              "color:#e9e9e6;font:20px sans-serif;padding:48px\">" + text;
            const auto out = ("HTTP/1.1 " + juce::String(status)
                + "\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: "
                + juce::String(page.getNumBytesAsUTF8()) + "\r\n\r\n" + page).toStdString();
            client->write(out.data(), static_cast<int>(out.size()));
        };
        const juce::URL url("http://127.0.0.1" + target);
        const auto value = [&url](const char* name) {
            const int i = url.getParameterNames().indexOf(name);
            return i < 0 ? juce::String() : url.getParameterValues()[i];
        };
        // Otra página del navegador también puede llamar aquí: sin el state correcto, se ignora.
        if (!target.startsWith(juce::String(kPath) + "?") || value("state") != state) {
            reply("404 Not Found", "");
            continue;
        }
        if (const auto code = value("code"); code.isNotEmpty()) {
            reply("200 OK", utf8("Cuenta conectada. Ya puedes volver a VYNL."));
            return code;
        }
        reply("200 OK", utf8("No se ha conectado la cuenta. Vuelve a VYNL."));
        throw ServiceError(value("error") == "access_denied" ? utf8("Has rechazado el permiso en el navegador.")
                                                              : config_.service + utf8(" no ha aceptado la conexión."));
    }
    throw ServiceError(utf8("Se ha agotado el tiempo para aceptar en el navegador."));
}

OAuthSession::Response OAuthSession::authorised(const juce::String& url, bool post) {
    // Una lista larga son muchas peticiones: entre una y otra se puede cancelar.
    if (const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob(); job != nullptr && job->shouldExit())
        throw ServiceError("Cancelado.");
    if (!url.startsWith(config_.apiBase + "/")) throw ServiceError(utf8("Dirección no válida."));
    if (accessToken_.isEmpty() || juce::Time::currentTimeMillis() > expiresAt_ - 60000) refresh();
    const auto send = [&] {
        return request(url, {}, "Authorization: " + config_.authScheme + " " + accessToken_ + "\r\n", post);
    };
    auto response = send();
    if (response.status == 401) {
        refresh();
        response = send();
    }
    if (response.status == 429)
        throw ServiceError(config_.service + utf8(" pide esperar ")
                           + (response.retryAfter > 0 ? juce::String(response.retryAfter) + " segundos" : juce::String("un momento"))
                           + utf8(" antes de seguir."));
    if (response.status == 403)
        throw ServiceError(config_.service + utf8(" no permite esta consulta con tu cuenta."));
    if (response.status == 404) throw ServiceError(config_.service + utf8(" no da acceso a esta lista."));
    if (response.status < 200 || response.status >= 300)
        throw ServiceError(config_.service + " ha fallado (error " + juce::String(response.status) + ").");
    return response;
}

juce::var OAuthSession::get(const juce::String& url) {
    juce::var json;
    if (juce::JSON::parse(authorised(url, false).body, json).failed())
        throw ServiceError(config_.service + utf8(" ha enviado una respuesta que no se entiende."));
    return json;
}

void OAuthSession::post(const juce::String& url) { authorised(url, true); }
