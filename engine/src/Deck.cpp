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
} // namespace

void Deck::prepare(double outputRate) noexcept {
    outputRate_ = outputRate;
    keyLock_.prepare(outputRate);
    fadeStep_ = static_cast<float>(1.0 / (kFadeSeconds * outputRate));
}

double Deck::clampFrame(double frame) const noexcept {
    if (track_ == nullptr || !std::isfinite(frame)) return 0.0;
    return std::clamp(frame, 0.0, static_cast<double>(track_->frames()));
}

void Deck::load(const Track* track) noexcept {
    releaseToTail();
    track_ = track;
    main_ = Voice{track, 0.0, 0.0f, false};
    keyLock_.reset(0.0);
    cuePoint_ = 0.0;
    looping_ = false;
    playing_ = false;
    cueHeld_ = false;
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
    if (track_ == nullptr || atEnd()) return;
    // Pulsar play con el cue mantenido deja el track sonando al soltarlo.
    cueHeld_ = false;
    if (!playing_) keyLock_.reset(main_.position);
    playing_ = true;
}

void Deck::pause() noexcept {
    if (!playing_) return;
    releaseToTail();
    playing_ = false;
    cueHeld_ = false;
}

void Deck::togglePlay() noexcept {
    if (playing_ && !cueHeld_) pause();
    else play();
}

void Deck::cuePress() noexcept {
    if (track_ == nullptr || cueHeld_) return;
    if (playing_) {
        jump(cuePoint_);
        playing_ = false;
    } else if (atEnd()) {
        jump(cuePoint_); // al acabar el track, cue vuelve; no mueve el punto
    } else if (std::abs(main_.position - cuePoint_) <= kCueTolerance) {
        play();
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
}

void Deck::seek(double frame) noexcept {
    if (track_ != nullptr) jump(clampFrame(frame));
}

void Deck::jump(double frame) noexcept {
    releaseToTail();
    main_.position = frame;
    keyLock_.reset(frame);
    if (frame < loopStart_ || frame >= loopEnd_) looping_ = false; // saltar fuera del bucle lo quita
}

void Deck::releaseToTail() noexcept {
    if (main_.track != nullptr && main_.gain > 0.0f) {
        auto quietest = std::min_element(tails_.begin(), tails_.end(),
            [](const Voice& a, const Voice& b) { return a.gain < b.gain; });
        *quietest = main_;
        if (locked_) {
            quietest->position = keyLock_.audiblePosition();
            quietest->originalPitch = true;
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
    const float fade = endFade(*voice.track, voice.position);
    return {s.left * fade, s.right * fade};
}

StereoSample Deck::next(double tempo, bool keyLock, const StemLevels& levels) noexcept {
    StereoSample out;
    // Con el tempo original no hay nada que corregir.
    if (const bool lock = keyLock && std::abs(tempo - 1.0) > 1.0e-5; lock != locked_) {
        if (playing_) releaseToTail(); // funde lo que sonaba con lo nuevo
        locked_ = lock;
        keyLock_.reset(main_.position);
    }

    for (auto& tail : tails_) {
        if (tail.gain <= 0.0f) continue;
        const auto s = read(tail, levels);
        out.left += s.left * tail.gain;
        out.right += s.right * tail.gain;
        tail.position += (tail.originalPitch ? 1.0 : tempo) * tail.track->sampleRate / outputRate_;
        tail.gain = std::max(0.0f, tail.gain - fadeStep_);
    }

    if (playing_) {
        main_.gain = std::min(1.0f, main_.gain + fadeStep_);
        auto s = StereoSample{};
        if (locked_) {
            s = keyLock_.next(*track_, main_.position, tempo, levels);
            const float fade = endFade(*track_, main_.position);
            s = {s.left * fade, s.right * fade};
        } else {
            s = read(main_, levels);
        }
        out.left += s.left * main_.gain;
        out.right += s.right * main_.gain;
        main_.position += tempo * track_->sampleRate / outputRate_;

        if (looping_ && main_.position >= loopEnd_)
            jump(loopStart_ + std::fmod(main_.position - loopStart_, loopEnd_ - loopStart_));

        const auto end = static_cast<double>(track_->frames());
        if (main_.position >= end) {
            main_.position = end;
            main_.gain = 0.0f;
            playing_ = false; // cueHeld_ se conserva: al soltar se vuelve al cue
        }
    }
    return out;
}

} // namespace vynl
