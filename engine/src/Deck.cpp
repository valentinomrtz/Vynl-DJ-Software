#include "Deck.h"
#include <algorithm>
#include <cmath>

namespace vynl {

namespace {
constexpr double kFadeSeconds = 0.004;
// Margen, en frames, para considerar que el cabezal está sobre el punto de cue.
constexpr double kCueTolerance = 1.0;
// Un bucle más corto que el fundido de cada vuelta sonaría a zumbido.
constexpr double kMinLoopSeconds = 0.01;
// El plato sigue a la mano con un muelle amortiguado: absorbe los escalones del jog.
constexpr double kScratchFollow = 0.012, kScratchSmooth = 0.003;
constexpr double kMaxScratch = 12.0;
constexpr double kScratchRelease = 0.08; // sin sensor, el tiempo sin girar que equivale a soltar
} // namespace

void Deck::prepare(double outputRate) noexcept {
    outputRate_ = outputRate;
    keyLock_.prepare(outputRate);
    fadeStep_ = static_cast<float>(1.0 / (kFadeSeconds * outputRate));
    setPlatter(startSeconds_, brakeSeconds_);
}

double Deck::clampFrame(double frame) const noexcept {
    if (track_ == nullptr || !std::isfinite(frame)) return 0.0;
    return std::clamp(frame, 0.0, static_cast<double>(track_->frames()));
}

void Deck::load(const Track* track) noexcept {
    releaseToTail();
    track_ = track;
    main_ = Voice{track, 0.0, 0.0f, 0.0};
    keyLock_.reset(0.0);
    cuePoint_ = 0.0;
    looping_ = false;
    playing_ = false;
    cueHeld_ = false;
    motor_ = 0.0;
    reverse_ = scratching_ = touched_ = false;
    slipOnce_ = held_ = away_ = false;
    slipPosition_ = 0.0;
}

void Deck::setPlatter(double start, double brake) noexcept {
    startSeconds_ = start;
    brakeSeconds_ = brake;
    startStep_ = start > 0.0 ? 1.0 / (start * outputRate_) : 0.0;
    brakeStep_ = brake > 0.0 ? 1.0 / (brake * outputRate_) : 0.0;
}

void Deck::setReverse(bool on) noexcept {
    if (track_ == nullptr || on == reverse_) return;
    if (playing_) releaseToTail(); // funde un sentido con el otro
    reverse_ = on;
}

void Deck::censor(bool on) noexcept {
    if (on && playing_) slipOnce_ = true;
    setReverse(on);
}

void Deck::roll(double start, double end) noexcept {
    if (playing_) slipOnce_ = true;
    setLoop(start, end);
}

void Deck::hold(double frame) noexcept {
    if (track_ == nullptr) return;
    if (!slip_ || !playing_) return seek(frame);
    held_ = true;
    jump(clampFrame(frame));
}

void Deck::touch(bool on) noexcept {
    if (track_ == nullptr) return;
    touched_ = on;
    if (on) scratch(0.0);
    else if (scratching_) scratchIdle_ = 0;
}

void Deck::scratch(double frames) noexcept {
    if (track_ == nullptr || !std::isfinite(frames)) return;
    if (!scratching_) {
        scratching_ = true;
        scratchTarget_ = main_.position;
        scratchVelocity_ = playing_ || motor_ > 0.0 ? velocity_ : 0.0;
        if (!playing_) motor_ = 0.0; // la mano también para el frenado
    }
    scratchTarget_ = clampFrame(scratchTarget_ + frames);
    scratchIdle_ = static_cast<int>(kScratchRelease * outputRate_);
}

double Deck::scratchVelocity() noexcept {
    const double wanted = std::clamp((scratchTarget_ - main_.position) / (kScratchFollow * track_->sampleRate), -kMaxScratch, kMaxScratch);
    scratchVelocity_ += (wanted - scratchVelocity_) / std::max(1.0, kScratchSmooth * outputRate_);
    return scratchVelocity_;
}

void Deck::endScratch() noexcept {
    releaseToTail();
    scratching_ = false;
    if (atEnd()) playing_ = false;
    if (!playing_) motor_ = 0.0;
}

void Deck::setLoop(double start, double end) noexcept {
    if (track_ == nullptr) return;
    start = clampFrame(start);
    end = clampFrame(end);
    if (end - start < kMinLoopSeconds * track_->sampleRate) return;
    loopStart_ = start;
    loopEnd_ = end;
    looping_ = true;
}

bool Deck::atEnd() const noexcept {
    return track_ != nullptr && main_.position >= static_cast<double>(track_->frames());
}

void Deck::play() noexcept {
    if (track_ == nullptr || (reverse_ ? main_.position <= 0.0 : atEnd())) return;
    // Pulsar play con el cue mantenido deja el track sonando al soltarlo.
    cueHeld_ = false;
    if (!playing_) keyLock_.reset(main_.position);
    playing_ = true;
    if (startStep_ == 0.0) motor_ = 1.0;
}

void Deck::pause() noexcept {
    if (!playing_) return;
    playing_ = false;
    cueHeld_ = false;
    slipOnce_ = held_ = away_ = false;
    if (scratching_) return; // sigue en la mano
    if (brakeStep_ > 0.0) return; // next() lo va frenando
    releaseToTail();
    motor_ = 0.0;
}

void Deck::togglePlay() noexcept {
    if (playing_ && !cueHeld_) pause();
    else play();
}

void Deck::cuePress() noexcept {
    if (track_ == nullptr || cueHeld_) return;
    if (playing_ || braking()) {
        jump(cuePoint_);
        playing_ = false;
        motor_ = 0.0;
    } else if (atEnd()) {
        jump(cuePoint_); // al acabar el track, cue vuelve; no mueve el punto
    } else if (std::abs(main_.position - cuePoint_) <= kCueTolerance) {
        play();
        motor_ = playing_ ? 1.0 : 0.0; // la preescucha arranca al instante
        cueHeld_ = playing_;
    } else {
        cuePoint_ = main_.position;
    }
}

void Deck::cueRelease() noexcept {
    if (!cueHeld_) return;
    cueHeld_ = false;
    jump(cuePoint_);
    playing_ = false;
    motor_ = 0.0;
}

void Deck::seek(double frame) noexcept {
    if (track_ == nullptr) return;
    jump(clampFrame(frame));
    slipPosition_ = main_.position; // un salto a propósito también mueve lo que corre por debajo
}

void Deck::jump(double frame) noexcept {
    releaseToTail();
    if (scratching_) scratchTarget_ += frame - main_.position;
    main_.position = frame;
    keyLock_.reset(frame);
    if (frame < loopStart_ || frame >= loopEnd_) looping_ = false; // saltar fuera del bucle lo quita
}

void Deck::releaseToTail() noexcept {
    if (main_.track != nullptr && main_.gain > 0.0f) {
        auto quietest = std::min_element(tails_.begin(), tails_.end(),
            [](const Voice& a, const Voice& b) { return a.gain < b.gain; });
        *quietest = main_;
        quietest->step = velocity_ * unit();
        quietest->gain *= moving_;
        if (locked_) {
            quietest->position = keyLock_.audiblePosition();
            quietest->step = pitch_ * unit();
        }
    }
    main_.gain = 0.0f;
}

bool Deck::uses(const Track* track) const noexcept {
    if (track_ == track) return true;
    return std::any_of(tails_.begin(), tails_.end(), [track](const Voice& v) {
        return v.track == track && v.gain > 0.0f;
    });
}

void Deck::dropTails(const Track* track) noexcept {
    for (auto& tail : tails_)
        if (tail.track == track) tail = Voice{};
}

// Fundido en los últimos milisegundos: el archivo puede acabar sin silencio.
float Deck::endFade(const Track& track, double position) noexcept {
    const double left = static_cast<double>(track.frames()) - position;
    return static_cast<float>(std::clamp(left / (kFadeSeconds * track.sampleRate), 0.0, 1.0));
}

StereoSample Deck::read(const Voice& voice, const StemLevels& levels) noexcept {
    const auto s = readTrack(*voice.track, voice.position, levels);
    float fade = endFade(*voice.track, voice.position);
    if (voice.step < 0.0) // hacia atrás, el final es el principio
        fade *= static_cast<float>(std::clamp(voice.position / (kFadeSeconds * voice.track->sampleRate), 0.0, 1.0));
    return {s.left * fade, s.right * fade};
}

// Lleva la cuenta de por dónde iría la canción y vuelve a ella cuando acaba lo que la desviaba.
void Deck::followSlip(double tempo) noexcept {
    const bool slipping = slip_ || slipOnce_;
    const bool away = slipping && playing_ && (looping_ || scratching_ || reverse_ || held_);
    if (away) {
        slipPosition_ = clampFrame(slipPosition_ + tempo * unit());
    } else {
        if (away_ && slipping && playing_) jump(clampFrame(slipPosition_ + tempo * unit()));
        slipPosition_ = main_.position;
        slipOnce_ = false;
    }
    away_ = away;
}

StereoSample Deck::next(double tempo, double pitch, const StemLevels& levels) noexcept {
    StereoSample out;
    if (track_ != nullptr && scratching_ && !touched_ && --scratchIdle_ <= 0) endScratch();
    // Si tempo y tono coinciden no hay nada que corregir; y un plato frenado o en la mano suena a plato.
    const bool steady = !scratching_ && !reverse_ && !braking() && (motor_ >= 1.0 || !playing_);
    if (const bool lock = steady && std::abs(tempo - pitch) > 1.0e-5; lock != locked_) {
        releaseToTail(); // funde lo que sonaba con lo nuevo
        locked_ = lock;
        keyLock_.reset(main_.position);
    }

    pitch_ = pitch;

    for (auto& tail : tails_) {
        if (tail.gain <= 0.0f) continue;
        const auto s = read(tail, levels);
        out.left += s.left * tail.gain;
        out.right += s.right * tail.gain;
        tail.position += tail.step;
        tail.gain = std::max(0.0f, tail.gain - fadeStep_);
    }

    if (track_ != nullptr && (playing_ || scratching_ || motor_ > 0.0)) {
        if (playing_) motor_ = startStep_ > 0.0 ? std::min(1.0, motor_ + startStep_) : 1.0;
        else if (!scratching_) motor_ = brakeStep_ > 0.0 ? std::max(0.0, motor_ - brakeStep_) : 0.0;
        velocity_ = scratching_ ? scratchVelocity() : tempo * motor_ * (reverse_ ? -1.0 : 1.0);
        main_.step = velocity_ * unit();
        main_.gain = std::min(1.0f, main_.gain + fadeStep_);
        auto s = StereoSample{};
        if (locked_) {
            s = keyLock_.next(*track_, main_.position, tempo, pitch, levels);
            const float fade = endFade(*track_, main_.position);
            s = {s.left * fade, s.right * fade};
        } else {
            s = read(main_, levels);
        }
        // Un plato casi parado no suena; sin esto quedaría un valor fijo en la salida.
        moving_ = steady ? 1.0f : static_cast<float>(std::min(1.0, std::abs(velocity_) * 10.0));
        out.left += s.left * main_.gain * moving_;
        out.right += s.right * main_.gain * moving_;
        main_.position += main_.step;

        if (looping_) {
            const double length = loopEnd_ - loopStart_;
            if (main_.position >= loopEnd_) jump(loopStart_ + std::fmod(main_.position - loopStart_, length));
            else if (velocity_ < 0.0 && main_.position < loopStart_)
                jump(loopEnd_ - std::clamp(std::fmod(loopStart_ - main_.position, length), 1.0e-6, length));
        }

        const auto end = static_cast<double>(track_->frames());
        if (scratching_ || away_) {
            main_.position = std::clamp(main_.position, 0.0, end);
        } else if (main_.position >= end || (reverse_ && main_.position <= 0.0)) {
            main_.position = std::clamp(main_.position, 0.0, end);
            main_.gain = 0.0f;
            motor_ = 0.0;
            playing_ = false; // cueHeld_ se conserva: al soltar se vuelve al cue
        }
        if (!playing_ && !scratching_ && motor_ <= 0.0) main_.gain = 0.0f; // acabó de frenar
    }
    if (track_ != nullptr) followSlip(tempo);
    return out;
}

} // namespace vynl
