# 0002 · Stack

Estado: **aceptada por Valentino** (2026-12-30), sujeta a las pruebas de validación

## Decisión

Motor propio en C++20 sin dependencias de JUCE, con JUCE 9 para dispositivos de audio,
MIDI e interfaz, y hidapi para la Traktor S2 MK3.

## Por qué encaja con los requisitos confirmados

- **Todo en uno:** JUCE declara soporte para Linux Arm64 y Windows. Conviene un equipo
  de 64 bits; en ARM de 32 bits no se prueba con regularidad.
- **S2 MK3:** ningún stack comparado resuelve el HID por sí solo, así que no inclina la
  balanza. En Windows, el audio puede ir por ASIO.
- **Uso personal:** sin coste de licencia.

## Condición

Se confirma con las tres pruebas de la
[comparativa](../comparativa-stack.md#prueba-de-validación-primeros-días-de-la-fase-1).
Si falla la interfaz, se cambia esa capa por Slint o Flutter y el motor se conserva.

## Alternativa que conviene conocer

Mixxx es libre, ya incluye un mapeo para la S2 MK3 y funciona en Linux. Si el objetivo
fuera solo tener el equipo todo en uno, partir de él sería lo más rápido. No se propone
porque el encargo es construir una aplicación propia.
