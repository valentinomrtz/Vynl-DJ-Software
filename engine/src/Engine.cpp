#include "vynl/Engine.h"
#include "Deck.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace vynl {

namespace {
constexpr double kSmoothingSeconds = 0.005;

template <typename T>
void storeClamped(std::atomic<T>& target, T value, T low, T high) {
    if (std::isfinite(value)) target.store(std::clamp(value, low, high), std::memory_order_relaxed);
}

template <typename T>
void approach(T& current, T target, float amount) noexcept {
    const T difference = target - current;
    // Cerrar el tramo final evita denormales y da el valor exacto.
    current = std::abs(difference) < static_cast<T>(1.0e-6)
                  ? target
                  : current + difference * static_cast<T>(amount);
}

float limit(float x) noexcept { return std::clamp(x, -1.0f, 1.0f); }
} // namespace

struct Engine::Channel {
    // Solo hilo de audio
    Deck deck;
    double tempoNow = 1.0;
    float volumeNow = 1.0f;
    float pflNow = 0.0f;
    std::array<const Track*, kMaxTracksAlive> pending{};
    int pendingCount = 0;

    // Control -> audio
    std::atomic<double> tempo{1.0};
    std::atomic<float> volume{1.0f};
    std::atomic<bool> pfl{false};

    // Audio -> control
    std::atomic<const Track*> track{nullptr};
    std::atomic<unsigned> rejectedLoads{0};
    std::atomic<bool> playing{false};
    std::atomic<double> position{0.0};
    std::atomic<double> cuePoint{0.0};
    std::atomic<float> peak{0.0f};
};

Engine::Engine(int deckCount) {
    if (deckCount < 1) throw std::invalid_argument("El motor necesita al menos un deck");
    for (int i = 0; i < deckCount; ++i) channels_.push_back(std::make_unique<Channel>());
    owned_.reserve(kMaxTracksAlive);
    prepare(48000.0);
}

Engine::~Engine() = default;

void Engine::prepare(double sampleRate) {
    if (!(sampleRate > 0.0) || !std::isfinite(sampleRate))
        throw std::invalid_argument("Frecuencia de muestreo no válida");
    smoothing_ = static_cast<float>(1.0 - std::exp(-1.0 / (kSmoothingSeconds * sampleRate)));
    for (auto& channel : channels_) channel->deck.prepare(sampleRate);
}

bool Engine::send(CommandType type, int deck, double value, const Track* track) {
    return validDeck(deck) && commands_.push(Command{type, deck, value, track});
}

bool Engine::load(int deck, std::unique_ptr<const Track> track) {
    if (track == nullptr || !track->valid()) return false;
    collect();
    if (tracksAlive() >= kMaxTracksAlive) return false;
    if (!send(CommandType::load, deck, 0.0, track.get())) return false;
    owned_.push_back(std::move(track));
    return true;
}

bool Engine::play(int deck) { return send(CommandType::play, deck); }
bool Engine::pause(int deck) { return send(CommandType::pause, deck); }
bool Engine::togglePlay(int deck) { return send(CommandType::togglePlay, deck); }
bool Engine::cuePress(int deck) { return send(CommandType::cuePress, deck); }
bool Engine::cueRelease(int deck) { return send(CommandType::cueRelease, deck); }
bool Engine::seek(int deck, double frame) {
    return std::isfinite(frame) && send(CommandType::seek, deck, frame);
}

void Engine::collect() {
    const Track* track = nullptr;
    while (retired_.pop(track))
        std::erase_if(owned_, [track](const auto& owned) { return owned.get() == track; });
}

void Engine::setTempo(int deck, double ratio) {
    if (validDeck(deck)) storeClamped(channels_[static_cast<std::size_t>(deck)]->tempo, ratio, 0.5, 2.0);
}
void Engine::setVolume(int deck, float level) {
    if (validDeck(deck)) storeClamped(channels_[static_cast<std::size_t>(deck)]->volume, level, 0.0f, 1.0f);
}
void Engine::setPfl(int deck, bool on) {
    if (validDeck(deck)) channels_[static_cast<std::size_t>(deck)]->pfl.store(on, std::memory_order_relaxed);
}
void Engine::setMasterGain(float level) { storeClamped(masterGain_, level, 0.0f, 1.0f); }
void Engine::setCueGain(float level) { storeClamped(cueGain_, level, 0.0f, 1.0f); }
void Engine::setCueMix(float mix) { storeClamped(cueMix_, mix, 0.0f, 1.0f); }
void Engine::setTwoChannelMode(TwoChannelMode mode) noexcept {
    twoChannelMode_.store(mode, std::memory_order_relaxed);
}

DeckState Engine::readDeck(int deck) {
    if (!validDeck(deck)) return {};
    auto& c = *channels_[static_cast<std::size_t>(deck)];
    return {c.track.load(std::memory_order_relaxed), c.rejectedLoads.load(std::memory_order_relaxed),
            c.playing.load(std::memory_order_relaxed),
            c.position.load(std::memory_order_relaxed), c.cuePoint.load(std::memory_order_relaxed),
            c.peak.exchange(0.0f, std::memory_order_relaxed)};
}

void Engine::apply(const Command& command) noexcept {
    auto& channel = *channels_[static_cast<std::size_t>(command.deck)];
    auto& deck = channel.deck;
    switch (command.type) {
        case CommandType::load:
            // Hay como mucho kMaxTracksAlive tracks vivos, así que siempre cabe en pending.
            if (deck.playing()) {
                channel.pending[static_cast<std::size_t>(channel.pendingCount++)] = command.track;
                channel.rejectedLoads.fetch_add(1, std::memory_order_relaxed);
                break;
            }
            if (const auto* old = deck.track())
                channel.pending[static_cast<std::size_t>(channel.pendingCount++)] = old;
            deck.load(command.track);
            break;
        case CommandType::play: deck.play(); break;
        case CommandType::pause: deck.pause(); break;
        case CommandType::togglePlay: deck.togglePlay(); break;
        case CommandType::cuePress: deck.cuePress(); break;
        case CommandType::cueRelease: deck.cueRelease(); break;
        case CommandType::seek: deck.seek(command.value); break;
    }
}

void Engine::retireUnused(Channel& channel) noexcept {
    int kept = 0;
    for (int i = 0; i < channel.pendingCount; ++i) {
        const auto* track = channel.pending[static_cast<std::size_t>(i)];
        if (channel.deck.uses(track)) {
            channel.pending[static_cast<std::size_t>(kept++)] = track;
            continue;
        }
        channel.deck.dropTails(track); // que no quede ninguna referencia
        retired_.push(track);
    }
    channel.pendingCount = kept;
}

void Engine::process(float* const* outputs, int channelCount, int frames) noexcept {
    Command command;
    while (commands_.pop(command)) apply(command);

    const float masterGain = masterGain_.load(std::memory_order_relaxed);
    const float cueGain = cueGain_.load(std::memory_order_relaxed);
    const float cueMix = cueMix_.load(std::memory_order_relaxed);
    const bool split = channelCount == 2
        && twoChannelMode_.load(std::memory_order_relaxed) == TwoChannelMode::splitCue;

    const auto write = [&](int channel, int frame, float value) noexcept {
        if (channel < channelCount && outputs[channel] != nullptr) outputs[channel][frame] = value;
    };

    for (int i = 0; i < frames; ++i) {
        StereoSample master, cue;

        for (auto& pointer : channels_) {
            auto& c = *pointer;
            approach(c.tempoNow, c.tempo.load(std::memory_order_relaxed), smoothing_);
            approach(c.volumeNow, c.volume.load(std::memory_order_relaxed), smoothing_);
            approach(c.pflNow, c.pfl.load(std::memory_order_relaxed) ? 1.0f : 0.0f, smoothing_);

            const auto s = c.deck.next(c.tempoNow);
            const float left = s.left * c.volumeNow;
            const float right = s.right * c.volumeNow;
            master.left += left;
            master.right += right;
            cue.left += s.left * c.pflNow; // antes del fader
            cue.right += s.right * c.pflNow;

            const float peak = std::max(std::abs(left), std::abs(right));
            if (peak > c.peak.load(std::memory_order_relaxed))
                c.peak.store(peak, std::memory_order_relaxed);
        }

        approach(masterGainNow_, masterGain, smoothing_);
        approach(cueGainNow_, cueGain, smoothing_);
        approach(cueMixNow_, cueMix, smoothing_);

        const auto phones = [&](float cueSample, float masterSample) noexcept {
            return limit((cueSample * (1.0f - cueMixNow_) + masterSample * cueMixNow_) * cueGainNow_);
        };
        const float phonesLeft = phones(cue.left, master.left);
        const float phonesRight = phones(cue.right, master.right);
        const float masterLeft = limit(master.left * masterGainNow_);
        const float masterRight = limit(master.right * masterGainNow_);

        if (split) {
            write(0, i, 0.5f * (masterLeft + masterRight));
            write(1, i, 0.5f * (phonesLeft + phonesRight));
        } else if (channelCount == 1) {
            write(0, i, 0.5f * (masterLeft + masterRight));
        } else {
            write(0, i, masterLeft);
            write(1, i, masterRight);
            write(2, i, phonesLeft);
            write(3, i, phonesRight);
            for (int extra = 4; extra < channelCount; ++extra) write(extra, i, 0.0f);
        }
    }

    for (auto& pointer : channels_) {
        auto& c = *pointer;
        retireUnused(c);
        c.track.store(c.deck.track(), std::memory_order_relaxed);
        c.playing.store(c.deck.playing(), std::memory_order_relaxed);
        c.position.store(c.deck.position(), std::memory_order_relaxed);
        c.cuePoint.store(c.deck.cuePoint(), std::memory_order_relaxed);
    }
}

} // namespace vynl
