#pragma once
#include "vynl/Track.h"
#include <cstdint>

namespace vynl {

struct StereoSample {
    float left = 0.0f;
    float right = 0.0f;
};

StereoSample readTrack(const Track& track, double position) noexcept;
// Con cada stem a su nivel. Sin stems, o con todos a 1, es la lectura normal.
StereoSample readTrack(const Track& track, double position, const StemLevels& levels) noexcept;

// Separa velocidad y tono: lee el track a la velocidad del tono pedido y, cuando se
// aleja de la posición nominal, salta a un punto cercano cuya onda encaje (WSOLA). Antes de
// cada golpe se vuelve a la posición exacta, para que los ataques suenen enteros y a tiempo.
class KeyLock {
public:
    void prepare(double outputRate) noexcept { outputRate_ = outputRate; }
    void reset(double position) noexcept;
    // pitch: 1 = tono original. nominal: posición que marca el tempo; se devuelve lo que debe sonar en ella.
    StereoSample next(const Track& track, double nominal, double tempo, double pitch, const StemLevels& levels) noexcept;
    double audiblePosition() const noexcept { return current_; }

private:
    void plan(const Track& track, double nominal, double tempo, double pitch) noexcept;
    double bestMatch(const Track& track, double centre) const noexcept;
    void fadeTo(double position, double seconds) noexcept;

    double outputRate_ = 48000.0;
    double current_ = 0.0, incoming_ = 0.0;
    int fade_ = 0, fadeLength_ = 1; // frames que quedan del fundido en curso
    int wait_ = 0;                  // frames hasta la próxima revisión
};

} // namespace vynl
