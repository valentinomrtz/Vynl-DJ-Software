#include "vynl/Engine.h"
#include "ChannelStrip.h"
#include "Deck.h"
#include "FxRack.h"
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
    ChannelStrip strip;
    double firstBeat = 0.0;
    double framesPerBeat = 0.0; // 0 = sin rejilla
    double tempoNow = 1.0;
    float volumeNow = 1.0f;
    float pflNow = 0.0f;
    bool lockNow = false;
    FxRack fx;
    bool fxBusy = false;
    double freeBeat = 0.0;                // tiempo musical cuando no hay rejilla o está parado
    double beatsPerSample = 1.0 / 24000.0; // 120 BPM hasta saber otra cosa
    std::array<std::atomic<bool>, kFxUnits> fxAssign{};
    std::atomic<bool> keyLock{false};
    std::array<std::atomic<float>, kStems> stems{1.0f, 1.0f, 1.0f, 1.0f};
    StemLevels stemsNow{1.0f, 1.0f, 1.0f, 1.0f};
    StripSettings settings;
    std::array<const Track*, kMaxTracksAlive> pending{};
    int pendingCount = 0;

    // Control -> audio
    std::atomic<double> tempo{1.0};
    std::atomic<float> volume{1.0f};
    std::atomic<bool> pfl{false};
    std::atomic<float> trim{0.0f};
    std::array<std::atomic<float>, 3> eq{};
    std::atomic<float> filter{0.0f};

    // Audio -> control
    std::atomic<const Track*> track{nullptr};
    std::atomic<unsigned> rejectedLoads{0};
    std::atomic<bool> playing{false};
    std::atomic<double> position{0.0};
    std::atomic<double> cuePoint{0.0};
    std::atomic<bool> looping{false};
    std::atomic<double> loopStart{0.0};
    std::atomic<double> loopEnd{0.0};
    std::atomic<float> peak{0.0f};

    fx::Clock advanceClock(double outputRate) noexcept {
        if (deck.track() != nullptr && framesPerBeat > 0.0 && deck.playing()) {
            beatsPerSample = tempoNow * deck.track()->sampleRate / (outputRate * framesPerBeat);
            freeBeat = (deck.position() - firstBeat) / framesPerBeat;
        } else {
            freeBeat += beatsPerSample;
        }
        return {freeBeat, beatsPerSample, static_cast<float>(outputRate)};
    }
};

Engine::Engine(int deckCount) {
    for (auto& unit : fx_)
        for (auto& amount : unit.amount) amount.store(0.5f, std::memory_order_relaxed);
    if (deckCount < 1) throw std::invalid_argument("El motor necesita al menos un deck");
    for (int i = 0; i < deckCount; ++i) channels_.push_back(std::make_unique<Channel>());
    owned_.reserve(kMaxTracksAlive);
    prepare(48000.0);
}

Engine::~Engine() = default;

void Engine::prepare(double sampleRate) {
    if (!(sampleRate > 0.0) || !std::isfinite(sampleRate))
        throw std::invalid_argument("Frecuencia de muestreo no válida");
    outputRate_ = sampleRate;
    smoothing_ = static_cast<float>(1.0 - std::exp(-1.0 / (kSmoothingSeconds * sampleRate)));
    for (auto& channel : channels_) {
        channel->deck.prepare(sampleRate);
        channel->strip.prepare(sampleRate);
        channel->fx.prepare(sampleRate);
        channel->beatsPerSample = 2.0 / sampleRate;
    }
}

bool Engine::send(CommandType type, int deck, double value, const Track* track, double second) {
    return validDeck(deck) && commands_.push(Command{type, deck, value, second, track});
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
bool Engine::setLoop(int deck, double start, double end) {
    return std::isfinite(start) && std::isfinite(end) && end > start
        && send(CommandType::setLoop, deck, start, nullptr, end);
}
bool Engine::clearLoop(int deck) { return send(CommandType::clearLoop, deck); }
bool Engine::setGrid(int deck, double firstBeat, double framesPerBeat) {
    return std::isfinite(firstBeat) && std::isfinite(framesPerBeat) && framesPerBeat > 0.0
        && send(CommandType::setGrid, deck, firstBeat, nullptr, framesPerBeat);
}
bool Engine::alignBeats(int deck, int reference) {
    return validDeck(reference) && reference != deck && send(CommandType::alignBeats, deck, reference);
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
bool Engine::attachStems(const void* track, std::unique_ptr<const Stems> stems) {
    const auto found = std::find_if(owned_.begin(), owned_.end(), [track](const auto& t) { return t.get() == track; });
    return found != owned_.end() && (*found)->attach(std::move(stems));
}
void Engine::setStemLevel(int deck, Stem stem, float level) {
    if (validDeck(deck)) storeClamped(channels_[static_cast<std::size_t>(deck)]->stems[static_cast<std::size_t>(stem)], level, 0.0f, 1.0f);
}
void Engine::setPfl(int deck, bool on) {
    if (validDeck(deck)) channels_[static_cast<std::size_t>(deck)]->pfl.store(on, std::memory_order_relaxed);
}
void Engine::setTrim(int deck, float db) {
    if (validDeck(deck)) storeClamped(channels_[static_cast<std::size_t>(deck)]->trim, db, -24.0f, 12.0f);
}
void Engine::setEq(int deck, EqBand band, float db) {
    if (validDeck(deck))
        storeClamped(channels_[static_cast<std::size_t>(deck)]->eq[static_cast<std::size_t>(band)], db, -40.0f, 6.0f);
}
void Engine::setFilter(int deck, float position) {
    if (validDeck(deck)) storeClamped(channels_[static_cast<std::size_t>(deck)]->filter, position, -1.0f, 1.0f);
}
void Engine::setCrossfader(float position) { storeClamped(crossfader_, position, 0.0f, 1.0f); }
void Engine::setKeyLock(int deck, bool on) {
    if (validDeck(deck)) channels_[static_cast<std::size_t>(deck)]->keyLock.store(on, std::memory_order_relaxed);
}
void Engine::setFxType(int unit, int slot, FxType type) {
    if (validSlot(unit, slot) && type >= FxType{} && type < FxType::count)
        fx_[static_cast<std::size_t>(unit)].type[static_cast<std::size_t>(slot)].store(type, std::memory_order_relaxed);
}
void Engine::setFxOn(int unit, int slot, bool on) {
    if (validSlot(unit, slot))
        fx_[static_cast<std::size_t>(unit)].on[static_cast<std::size_t>(slot)].store(on, std::memory_order_relaxed);
}
void Engine::setFxAmount(int unit, int slot, float amount) {
    if (validSlot(unit, slot))
        storeClamped(fx_[static_cast<std::size_t>(unit)].amount[static_cast<std::size_t>(slot)], amount, 0.0f, 1.0f);
}
void Engine::setFxMix(int unit, float mix) {
    if (validSlot(unit, 0)) storeClamped(fx_[static_cast<std::size_t>(unit)].mix, mix, 0.0f, 1.0f);
}
void Engine::setFxAssign(int unit, int deck, bool on) {
    if (validSlot(unit, 0) && validDeck(deck))
        channels_[static_cast<std::size_t>(deck)]->fxAssign[static_cast<std::size_t>(unit)].store(on, std::memory_order_relaxed);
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
            c.looping.load(std::memory_order_relaxed), c.loopStart.load(std::memory_order_relaxed),
            c.loopEnd.load(std::memory_order_relaxed),
            c.peak.exchange(0.0f, std::memory_order_relaxed)};
}

std::array<float, 3> Engine::bandLevels(int deck) const {
    if (!validDeck(deck)) return {1.0f, 1.0f, 1.0f};
    const auto& c = *channels_[static_cast<std::size_t>(deck)];
    StripSettings settings;
    settings.trim = c.trim.load(std::memory_order_relaxed);
    for (std::size_t b = 0; b < 3; ++b) settings.eq[b] = c.eq[b].load(std::memory_order_relaxed);
    settings.filter = c.filter.load(std::memory_order_relaxed);
    // Frecuencias representativas de cada banda; la de salida apenas influye en el resultado.
    constexpr double rate = 48000.0;
    return {ChannelStrip::response(settings, 80.0, rate), ChannelStrip::response(settings, 900.0, rate),
            ChannelStrip::response(settings, 8000.0, rate)};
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
            channel.framesPerBeat = 0.0;
            break;
        case CommandType::play: deck.play(); break;
        case CommandType::pause: deck.pause(); break;
        case CommandType::togglePlay: deck.togglePlay(); break;
        case CommandType::cuePress: deck.cuePress(); break;
        case CommandType::cueRelease: deck.cueRelease(); break;
        case CommandType::seek: deck.seek(command.value); break;
        case CommandType::setLoop: deck.setLoop(command.value, command.second); break;
        case CommandType::clearLoop: deck.clearLoop(); break;
        case CommandType::setGrid:
            channel.firstBeat = command.value;
            channel.framesPerBeat = command.second;
            break;
        case CommandType::alignBeats: {
            const auto& other = *channels_[static_cast<std::size_t>(command.value)];
            if (channel.framesPerBeat <= 0.0 || other.framesPerBeat <= 0.0 || other.deck.track() == nullptr) break;
            const double mine = (deck.position() - channel.firstBeat) / channel.framesPerBeat;
            const double theirs = (other.deck.position() - other.firstBeat) / other.framesPerBeat;
            const double difference = theirs - mine;
            channel.tempoNow = channel.tempo.load(std::memory_order_relaxed);
            deck.seek(deck.position() + (difference - std::round(difference)) * channel.framesPerBeat);
            break;
        }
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

void Engine::process(float* const* outputs, int channelCount, int frames, float* const* recording) noexcept {
    Command command;
    while (commands_.pop(command)) apply(command);

    const float masterGain = masterGain_.load(std::memory_order_relaxed);
    const float cueGain = cueGain_.load(std::memory_order_relaxed);
    const float cueMix = cueMix_.load(std::memory_order_relaxed);
    const float crossfader = crossfader_.load(std::memory_order_relaxed);
    for (auto& pointer : channels_) {
        auto& c = *pointer;
        c.settings.trim = c.trim.load(std::memory_order_relaxed);
        for (std::size_t b = 0; b < 3; ++b) c.settings.eq[b] = c.eq[b].load(std::memory_order_relaxed);
        c.settings.filter = c.filter.load(std::memory_order_relaxed);
        for (std::size_t u = 0; u < kFxUnits; ++u) {
            const bool assigned = c.fxAssign[u].load(std::memory_order_relaxed);
            FxUnitSettings unit;
            unit.mix = fx_[u].mix.load(std::memory_order_relaxed);
            for (std::size_t s = 0; s < kFxSlots; ++s)
                unit.slots[s] = {fx_[u].type[s].load(std::memory_order_relaxed),
                                 assigned && fx_[u].on[s].load(std::memory_order_relaxed),
                                 fx_[u].amount[s].load(std::memory_order_relaxed)};
            c.fx.configure(static_cast<int>(u), unit);
        }
        c.fxBusy = !c.fx.idle();
        c.lockNow = c.keyLock.load(std::memory_order_relaxed);
    }
    const bool split = channelCount == 2
        && twoChannelMode_.load(std::memory_order_relaxed) == TwoChannelMode::splitCue;

    const auto write = [&](int channel, int frame, float value) noexcept {
        if (channel < channelCount && outputs[channel] != nullptr) outputs[channel][frame] = value;
    };

    for (int i = 0; i < frames; ++i) {
        StereoSample master, cue;

        approach(crossfaderNow_, crossfader, smoothing_);

        for (std::size_t index = 0; index < channels_.size(); ++index) {
            auto& c = *channels_[index];
            approach(c.tempoNow, c.tempo.load(std::memory_order_relaxed), smoothing_);
            approach(c.volumeNow, c.volume.load(std::memory_order_relaxed), smoothing_);
            approach(c.pflNow, c.pfl.load(std::memory_order_relaxed) ? 1.0f : 0.0f, smoothing_);

            for (std::size_t k = 0; k < c.stemsNow.size(); ++k)
                approach(c.stemsNow[k], c.stems[k].load(std::memory_order_relaxed), smoothing_);
            const auto s = c.strip.process(c.deck.next(c.tempoNow, c.lockNow, c.stemsNow), c.settings);
            const float left = s.left * c.volumeNow;
            const float right = s.right * c.volumeNow;
            const float side = index == 0 ? 1.0f - crossfaderNow_ : index == 1 ? crossfaderNow_ : 1.0f;
            const float fade = std::min(1.0f, 2.0f * side);
            StereoSample sent{left * fade, right * fade};
            if (c.fxBusy) sent = c.fx.process(sent, c.advanceClock(outputRate_));
            master.left += sent.left;
            master.right += sent.right;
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

        if (recording != nullptr) {
            recording[0][i] = masterLeft;
            recording[1][i] = masterRight;
        }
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
        c.looping.store(c.deck.looping(), std::memory_order_relaxed);
        c.loopStart.store(c.deck.loopStart(), std::memory_order_relaxed);
        c.loopEnd.store(c.deck.loopEnd(), std::memory_order_relaxed);
    }
}

} // namespace vynl
