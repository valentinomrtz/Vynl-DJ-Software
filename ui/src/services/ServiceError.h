#pragma once
#include <juce_core/juce_core.h>
#include <stdexcept>

// Error que se puede enseñar tal cual al usuario.
struct ServiceError : std::runtime_error {
    explicit ServiceError(const juce::String& message) : std::runtime_error(message.toStdString()) {}
    juce::String text() const { return juce::String::fromUTF8(what()); }
};

// El permiso ha caducado o se ha retirado: hay que volver a conectar la cuenta.
struct LoginRequired : ServiceError {
    using ServiceError::ServiceError;
};
