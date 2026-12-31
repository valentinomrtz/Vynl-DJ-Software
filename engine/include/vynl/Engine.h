#pragma once
#include "vynl/Fx.h"
#include "vynl/SpscQueue.h"
#include "vynl/Track.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace vynl {

class Deck;

struct DeckState {
    const void* track = nullptr;    // identidad del track cargado; no se debe leer
    unsigned rejectedLoads = 0;     // cargas rechazadas porque el deck sonaba
    bool playing = false;
    double position = 0.0; // en frames del track
    double cuePoint = 0.0; // en frames del track
    bool looping = false;
    double loopStart = 0.0;
    double loopEnd = 0.0;
    float peak = 0.0f;     // pico tras el fader desde la última lectura
    bool reverse = false, slip = false, scratching = false;
    double slipPosition = -1.0; // por dónde sigue la canción mientras el slip la espera
};

enum class EqBand { low, mid, high };

enum class TwoChannelMode {
    masterStereo, // la salida es el máster; no hay preescucha
    splitCue      // máster mono a la izquierda y cue mono a la derecha
};

// Motor de audio, sin dependencias de plataforma ni de interfaz.
//
// Hilos: prepare() con el audio parado; process() solo desde el hilo de audio;
// todo lo demás desde UN único hilo de control.
class Engine {
public:
    explicit Engine(int deckCount);
    ~Engine();
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    int deckCount() const noexcept { return static_cast<int>(channels_.size()); }

    // --- Hilo de control ---
    void prepare(double sampleRate);

    // Devuelven false si la orden no se pudo aceptar (deck o track no válidos, cola llena).
    // Una carga aceptada aún puede rechazarse en el hilo de audio si el deck suena:
    // DeckState dice qué track quedó puesto.
    bool load(int deck, std::unique_ptr<const Track> track);
    bool play(int deck);
    bool pause(int deck);
    bool togglePlay(int deck); // con el cue mantenido, lo deja sonando
    bool cuePress(int deck);
    bool cueRelease(int deck);
    bool seek(int deck, double frame);
    bool setLoop(int deck, double startFrame, double endFrame);
    bool clearLoop(int deck);
    // Rejilla de compases del track puesto. Cargar otro la borra.
    bool setGrid(int deck, double firstBeatFrame, double framesPerBeat);
    // Mueve el deck lo mínimo para que sus golpes caigan con los del otro. Sin rejilla no hace nada.
    bool alignBeats(int deck, int reference);

    // Con quantize y el deck sonando, el salto conserva la posición dentro del golpe.
    // Con el slip puesto, dura hasta release().
    bool jumpTo(int deck, double frame, bool quantize);
    bool release(int deck);
    bool jumpBeats(int deck, double beats);
    // Bucle de esos golpes desde el actual (quantize) o desde aquí. roll: con slip, hasta clearLoop().
    bool loopBeats(int deck, double beats, bool quantize, bool roll = false);
    bool loopIn(int deck, bool quantize);
    bool loopOut(int deck, bool quantize);
    bool scaleLoop(int deck, double factor);
    bool moveLoop(int deck, double beats);

    bool setSlip(int deck, bool on);
    bool setReverse(int deck, bool on);
    bool censor(int deck, bool on); // mientras se mantiene
    // Mano en el plato: touch si el jog tiene sensor o es la pantalla; si no, basta con scratch.
    bool touch(int deck, bool on);
    bool scratch(int deck, double frames);
    bool setPlatter(int deck, double startSeconds, double brakeSeconds); // 0 = al instante

    // Libera los tracks que el audio ya no usa. Llamar periódicamente.
    void collect();
    int tracksAlive() const noexcept { return static_cast<int>(owned_.size()); }

    // Los valores se recortan a su rango y los no finitos se ignoran.
    void setTempo(int deck, double ratio); // 0.5 a 2, 1 = velocidad original
    void setVolume(int deck, float level); // 0 a 1
    void setKeyLock(int deck, bool on);    // cambiar el tempo sin cambiar el tono
    void setKeyShift(int deck, int semitones); // -6 a 6, sin cambiar el tempo
    void setAutoGain(int deck, float db);      // la de la canción; se suma a setTrim
    // Pone los stems a un track ya cargado, por su identidad en DeckState.
    bool attachStems(const void* track, std::unique_ptr<const Stems> stems);
    void setStemLevel(int deck, Stem stem, float level); // 0 a 1
    void setPfl(int deck, bool on);
    void setTrim(int deck, float db);               // -24 a 12
    void setEq(int deck, EqBand band, float db);    // -40 a 6
    void setFilter(int deck, float position);       // -1 paso bajo, 0 nada, 1 paso alto
    void setCrossfader(float position);             // 0 = deck 0, 1 = deck 1; en el centro suenan los dos
    // Efectos: dos unidades de tres en cadena, que cada deck usa o no. Van tras el fader y el
    // crossfader, así que los ecos siguen al cerrarlos; la preescucha suena sin ellos.
    void setFxType(int unit, int slot, FxType type);
    void setFxOn(int unit, int slot, bool on);
    void setFxAmount(int unit, int slot, float amount); // 0 a 1
    void setFxMix(int unit, float mix);                 // 0 a 1
    void setFxAssign(int unit, int deck, bool on);

    void setMasterGain(float level);       // 0 a 1
    void setLimiter(bool on) noexcept { limiterOn_.store(on, std::memory_order_relaxed); } // añade 1,3 ms
    void setCueGain(float level);          // 0 a 1
    void setCueMix(float mix);             // 0 = solo cue, 1 = solo máster
    void setTwoChannelMode(TwoChannelMode mode) noexcept;

    DeckState readDeck(int deck);
    // Lo que EQ, filtro y ganancia hacen a graves, medios y agudos (1 = sin cambios).
    // Sirve para que la forma de onda muestre lo que suena.
    std::array<float, 3> bandLevels(int deck) const;

    // --- Hilo de audio ---
    // Canales 1-2: máster. Canales 3-4: auriculares. Los punteros nulos se saltan.
    // recording: dos canales donde copiar el máster tal como suena, o nullptr.
    void process(float* const* outputs, int channelCount, int frames,
                 float* const* recording = nullptr) noexcept;

private:
    enum class CommandType { load, play, pause, togglePlay, cuePress, cueRelease, seek, setLoop, clearLoop,
                             setGrid, alignBeats, jumpTo, release, jumpBeats, loopBeats, loopIn, loopOut,
                             scaleLoop, moveLoop, setSlip, setReverse, censor, touch, scratch, setPlatter };
    struct Command {
        CommandType type = CommandType::play;
        int deck = 0;
        double value = 0.0;
        double second = 0.0;
        const Track* track = nullptr;
    };
    struct Channel;

    static constexpr int kMaxTracksAlive = 32;

    bool validDeck(int deck) const noexcept { return deck >= 0 && deck < deckCount(); }
    bool send(CommandType type, int deck, double value = 0.0, const Track* track = nullptr, double second = 0.0);
    void apply(const Command& command) noexcept;
    void retireUnused(Channel& channel) noexcept;

    std::vector<std::unique_ptr<Channel>> channels_;
    std::vector<std::unique_ptr<const Track>> owned_; // solo hilo de control

    SpscQueue<Command, 256> commands_;
    // Más capacidad que kMaxTracksAlive: nunca puede llenarse.
    SpscQueue<const Track*, 64> retired_;

    struct FxControls {
        std::array<std::atomic<FxType>, kFxSlots> type{};
        std::array<std::atomic<bool>, kFxSlots> on{};
        std::array<std::atomic<float>, kFxSlots> amount{};
        std::atomic<float> mix{0.5f};
    };
    bool validSlot(int unit, int slot) const noexcept {
        return unit >= 0 && unit < kFxUnits && slot >= 0 && slot < kFxSlots;
    }
    std::array<FxControls, kFxUnits> fx_;

    std::atomic<float> masterGain_{1.0f};
    std::atomic<float> cueGain_{1.0f};
    std::atomic<float> cueMix_{0.0f};
    std::atomic<float> crossfader_{0.5f};
    std::atomic<TwoChannelMode> twoChannelMode_{TwoChannelMode::masterStereo};

    std::atomic<bool> limiterOn_{false};
    float limiterMix_ = 0.0f;
    std::unique_ptr<class Limiter> limiter_;

    double outputRate_ = 48000.0;
    float smoothing_ = 1.0f;
    float masterGainNow_ = 1.0f;
    float cueGainNow_ = 1.0f;
    float cueMixNow_ = 0.0f;
    float crossfaderNow_ = 0.5f;
};

} // namespace vynl
