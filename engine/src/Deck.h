#pragma once
#include "KeyLock.h"
#include "vynl/Track.h"
#include <array>
#include <cstdint>

namespace vynl {

// Deck de reproducción. Todos sus métodos se llaman solo desde el hilo de audio.
class Deck {
public:
    void prepare(double outputRate) noexcept;

    void load(const Track* track) noexcept;
    void play() noexcept;
    void pause() noexcept;
    void togglePlay() noexcept;
    void cuePress() noexcept;
    void cueRelease() noexcept;
    void seek(double frame) noexcept;
    void setLoop(double start, double end) noexcept; // se ignora si es demasiado corto
    void clearLoop() noexcept { looping_ = false; }

    // Arranque y frenado del plato, en segundos; 0 = al instante.
    void setPlatter(double start, double brake) noexcept;
    void setReverse(bool on) noexcept;
    // Con slip, la canción sigue corriendo por debajo mientras hay un bucle, un scratch, marcha
    // atrás o un salto mantenido; al terminar se vuelve a donde habría llegado.
    void setSlip(bool on) noexcept { slip_ = on; }
    void censor(bool on) noexcept;                   // marcha atrás con slip mientras se mantiene
    void shiftLoop(double start, double end, double position) noexcept { setLoop(start, end); jump(position); }
    void roll(double start, double end) noexcept;    // bucle con slip; termina con clearLoop
    void hold(double frame) noexcept;                // salto que se deshace al soltar, solo con slip
    void release() noexcept { held_ = false; }
    // Mano en el plato. Sin sensor de tacto basta con mover: se suelta sola al dejar de girar.
    void touch(bool on) noexcept;
    void scratch(double frames) noexcept;

    // tempo: velocidad; pitch: a qué tono se oye. Iguales, como un plato.
    StereoSample next(double tempo, double pitch, const StemLevels& levels) noexcept;

    const Track* track() const noexcept { return track_; }
    bool uses(const Track* track) const noexcept;
    void dropTails(const Track* track) noexcept;

    bool playing() const noexcept { return playing_; }
    double position() const noexcept { return main_.position; }
    double cuePoint() const noexcept { return cuePoint_; }
    bool reverse() const noexcept { return reverse_; }
    bool slip() const noexcept { return slip_; }
    bool scratching() const noexcept { return scratching_; }
    double slipPosition() const noexcept { return away_ ? slipPosition_ : -1.0; }
    bool looping() const noexcept { return looping_; }
    double loopStart() const noexcept { return loopStart_; }
    double loopEnd() const noexcept { return loopEnd_; }

private:
    struct Voice {
        const Track* track = nullptr;
        double position = 0.0;
        float gain = 0.0f;
        double step = 0.0; // frames por muestra; negativo hacia atrás
    };

    static StereoSample read(const Voice& voice, const StemLevels& levels) noexcept;
    static float endFade(const Track& track, double position) noexcept;
    void releaseToTail() noexcept;
    void jump(double frame) noexcept;
    double clampFrame(double frame) const noexcept;
    bool atEnd() const noexcept;
    bool braking() const noexcept { return !playing_ && motor_ > 0.0 && !scratching_; }
    double unit() const noexcept { return track_->sampleRate / outputRate_; }
    double scratchVelocity() noexcept;
    void endScratch() noexcept;
    void followSlip(double tempo) noexcept;

    double outputRate_ = 48000.0;
    float fadeStep_ = 1.0f;

    const Track* track_ = nullptr;
    Voice main_;
    KeyLock keyLock_;
    bool locked_ = false; // main_ suena a través de keyLock_
    // Lo que sonaba antes de un salto o una pausa se funde aquí para evitar chasquidos.
    std::array<Voice, 4> tails_{};
    double cuePoint_ = 0.0;
    double loopStart_ = 0.0;
    double loopEnd_ = 0.0;
    bool looping_ = false;
    bool playing_ = false;
    bool cueHeld_ = false;

    double motor_ = 0.0; // 0 parado, 1 a velocidad
    double startSeconds_ = 0.0, brakeSeconds_ = 0.0;
    double startStep_ = 0.0, brakeStep_ = 0.0;
    float moving_ = 1.0f; // un plato casi parado apenas suena
    double pitch_ = 1.0;
    double velocity_ = 1.0; // la última usada, con signo
    bool reverse_ = false;

    bool scratching_ = false, touched_ = false;
    double scratchTarget_ = 0.0, scratchVelocity_ = 0.0;
    int scratchIdle_ = 0;

    bool slip_ = false, slipOnce_ = false, held_ = false, away_ = false;
    double slipPosition_ = 0.0;
};

} // namespace vynl
