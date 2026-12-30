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

    StereoSample next(double tempo, bool keyLock, const StemLevels& levels) noexcept;

    const Track* track() const noexcept { return track_; }
    bool uses(const Track* track) const noexcept;
    void dropTails(const Track* track) noexcept;

    bool playing() const noexcept { return playing_; }
    double position() const noexcept { return main_.position; }
    double cuePoint() const noexcept { return cuePoint_; }
    bool looping() const noexcept { return looping_; }
    double loopStart() const noexcept { return loopStart_; }
    double loopEnd() const noexcept { return loopEnd_; }

private:
    struct Voice {
        const Track* track = nullptr;
        double position = 0.0;
        float gain = 0.0f;
        bool originalPitch = false; // sonaba con el tono bloqueado
    };

    static StereoSample read(const Voice& voice, const StemLevels& levels) noexcept;
    static float endFade(const Track& track, double position) noexcept;
    void releaseToTail() noexcept;
    void jump(double frame) noexcept;
    double clampFrame(double frame) const noexcept;
    bool atEnd() const noexcept;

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
};

} // namespace vynl
