# Comparativa de stack

> Fase 0. Datos consultados el 2026-12-30. **Pendiente de que Valentino la valide.**
> No es asesoramiento legal. **[sin verificar]**: no confirmado en fuente primaria. **[criterio]**: valoración nuestra, no un dato.

## 1. Recomendación en breve

**C++20 con motor propio y JUCE 9 como capa de plataforma y de interfaz.** El DSP y la lógica se escriben en C++ sin depender de JUCE. JUCE aporta los dispositivos de audio, el MIDI, las ventanas y el táctil.

Motivos decisivos:

1. Es la única opción comparada que trae ya integrados WASAPI (compartido, baja latencia y exclusivo), ASIO, ALSA, JACK, Oboe y MIDI, además de la interfaz.
2. Un solo lenguaje y un solo proceso, sin puente entre motor e interfaz. Para una persona sola es menos superficie que mantener.
3. Las Build Tools de C++ y CMake ya están en el PC.
4. No bloquea ninguna salida: gratis hasta 20 000 $ anuales de ingresos o financiación, incluso con código cerrado.
5. Si JUCE falla en la interfaz o en la licencia, se cambia esa capa y se conserva el motor.

La alternativa más seria es **Rust + Slint** (§9).

## 2. Opciones

| | Opción | Motor y audio | Interfaz |
|---|---|---|---|
| **A** | C++ con JUCE 9 | JUCE | JUCE (2D + OpenGL) |
| **B** | Rust | cpal, midir, fundsp | egui, iced o Slint |
| **C** | Flutter + motor nativo | C++ o Rust por FFI | Flutter |
| **D** | C++ sin JUCE + Qt/QML | miniaudio, PortAudio u Oboe; libremidi | Qt Quick |
| **E** | C++ sin JUCE + Slint | Como D | Slint |
| **F** | Partir de Mixxx | El de Mixxx | Qt Widgets, y QML en desarrollo |

Versiones vigentes: [JUCE 9.0.7](https://github.com/juce-framework/JUCE/releases) (07-12-2026), [cpal 0.18.2](https://github.com/RustAudio/cpal/releases) (16-08-2026), [miniaudio 0.11.26](https://github.com/mackron/miniaudio/releases) (31-10-2026), [Oboe 1.11.2](https://github.com/google/oboe/releases) (23-11-2026), [Slint 1.19.1](https://github.com/slint-ui/slint/releases) (24-11-2026), [egui 0.38.1](https://github.com/emilk/egui/releases) (15-12-2026), [iced 0.14](https://github.com/iced-rs/iced/releases) (12-2025), [Flutter 3.50](https://docs.flutter.dev/reference/supported-platforms), [Mixxx 2.6.1](https://github.com/mixxxdj/mixxx/releases) (22-12-2026).

## 3. Comparación técnica

### 3.1 Audio

| | JUCE 9 | cpal 0.18 | miniaudio 0.11 |
|---|---|---|---|
| WASAPI compartido | Sí, con modo de baja latencia | Sí | Sí, con baja latencia |
| WASAPI exclusivo | **Sí** | **No**: previsto para 0.19 | **Sí** |
| ASIO | **Sí**, cabeceras incluidas; se activa con `JUCE_ASIO` | Sí, opcional; requiere LLVM/Clang | **No figura** entre sus backends |
| ALSA / JACK | Sí / sí (JACK opcional) | Sí / sí; también PipeWire | Sí / sí |
| Android | Oboe | AAudio | AAudio y OpenSL ES |

Fuentes: [módulo de JUCE](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/juce_audio_devices.h), [WASAPI en JUCE](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/native/juce_WASAPI_windows.cpp), [cpal](https://github.com/RustAudio/cpal), [versiones de cpal](https://github.com/RustAudio/cpal/releases), [miniaudio](https://github.com/mackron/miniaudio).

- **La latencia la deciden el driver y el tamaño de buffer, no el lenguaje.** C++ y Rust sirven igual para el hilo de audio. Flutter no debe tocarlo.
- En la [prueba de este PC](rendimiento.md) la Realtek no baja de 10 ms en compartido y el exclusivo por eventos llega a ráfagas. Las tres librerías trabajan por eventos, así que no desempata.
- ASIO pesa mucho: es la vía habitual de las controladoras con tarjeta en Windows. A miniaudio habría que añadírselo a mano.
- Microsoft anunció un driver USB Audio 2 con ASIO incluido en Windows ([anuncio](https://devblogs.microsoft.com/windows-music-dev/making-music-on-windows/)). Su disponibilidad actual está **[sin verificar]**.

### 3.2 Máster y auriculares

| Vía | Dificultad | Qué cambia entre opciones |
|---|---|---|
| Una tarjeta de 4 canales (1-2 máster, 3-4 cue) | Baja: un solo reloj | Nada. **Es la vía recomendada** |
| Dos tarjetas distintas | Alta: dos relojes que derivan; exige remuestreo adaptativo | Hay que hacerlo a mano en todas. No se ha encontrado una solución lista en Windows **[sin verificar]** |
| Android con dos salidas | Dudosa | AAudio abre un dispositivo por flujo; el uso simultáneo depende del equipo **[sin verificar]** |

Para Android conviene exigir una interfaz USB de 4 canales y probarla en el dispositivo real.

### 3.3 MIDI y HID

- **MIDI:** JUCE lo incluye en todas las plataformas. En Rust está midir. En C++ sin JUCE, [libremidi](https://github.com/celtera/libremidi) o [RtMidi](https://github.com/thestk/rtmidi).
- **HID:** ninguna opción lo resuelve sola. [hidapi](https://github.com/libusb/hidapi) cubre Windows y Linux y se puede usar con licencia BSD. En Android haría falta la API USB del sistema.
- Las controladoras Traktor (en el PC hay drivers de S2/S4 MK2, S5, S8, Z1 y Z2) usan en buena parte HID con protocolo propio. La de Valentino, la S2 MK3, es HID ([manual de Mixxx](https://manual.mixxx.org/2.5/en/hardware/controllers/native_instruments_traktor_kontrol_s2_mk3)): el trabajo de protocolo es igual en cualquier stack.

### 3.4 Interfaz, táctil, Android y Raspberry Pi

| | JUCE | Slint | egui / iced | Flutter | Qt Quick |
|---|---|---|---|---|---|
| Táctil **[criterio]** | Correcto; JUCE 9 mejora el multitáctil en Windows y Linux | Bueno | Justo: pensados para escritorio | **Excelente** | Muy bueno |
| Waveforms a 60 fps **[criterio]** | Sí, con OpenGL y shaders propios | Posible; exige integrar una textura o render propio | Sí, con wgpu | Posible; exige textura nativa o shader | Sí, con nodo de escena propio |
| Android | Sí | Sí | Menos maduro **[criterio]** | **El mejor** | Sí |
| Linux ARM64 | Sí; OpenGL ES en Linux desde JUCE 9 | Sí, con demos en Raspberry Pi | Sí **[sin verificar]** | Debian y Ubuntu ARM64 soportados; no cita Raspberry Pi OS | Sí |
| Peso **[criterio]** | Bajo | Bajo | Bajo | Medio | Medio-alto |

Fuentes: [novedades de JUCE 9](https://github.com/juce-framework/JUCE/releases/tag/9.0.0), [Slint](https://github.com/slint-ui/slint), [Flutter](https://docs.flutter.dev/reference/supported-platforms).

**Nadie ha medido aquí 60 fps en ninguna.** La técnica es común a todas: precalcular la waveform en varios niveles de zoom, subirla a la GPU y desplazarla con el reloj del audio.

### 3.5 Velocidad con una persona y ayuda de IA **[criterio]**

| Opción | A favor | En contra |
|---|---|---|
| A · JUCE | Mucho código de audio de referencia; todo integrado; el README trae indicaciones para asistentes de IA | JUCE 9 es de julio de 2026: la IA mezclará API antiguas. C++ permite errores de memoria y carreras |
| B · Rust | El compilador detecta muchos errores de la IA, sobre todo carreras | Más piezas que unir; API que cambian; falta WASAPI exclusivo; hay que instalar Rust |
| C · Flutter | La interfaz más rápida de construir | Dos lenguajes, dos compilaciones y un puente FFI; hay que instalar Flutter |
| D · Qt | Maduro; es el camino de Mixxx | Qt pesa y sus licencias exigen atención |
| E · C++ y Slint | Interfaz declarativa y ligera | ASIO, exclusivo, MIDI y Android por piezas separadas |
| F · Mixxx | Ya mezcla, con biblioteca y mapeos | Base grande y ajena; obliga a GPL |

## 4. Licencias y costes de los frameworks

| Componente | Licencia | Coste |
|---|---|---|
| **JUCE 9** | AGPLv3 o comercial | Starter **0 $** hasta 20 000 $/año. Indie **40 $/mes u 800 $** por usuario hasta 300 000 $/año. Pro **175 $/mes** (mínimo 12 meses) **o 3500 $**, sin límite. La compra única vale para la versión mayor 9 y sus menores, no para JUCE 10 ([precios](https://juce.com/get-juce/), [EULA](https://juce.com/legal/juce-9-licence/)) |
| **ASIO SDK** | Propietaria o GPLv3 (desde octubre de 2025) | **0 €** en ambas. Para distribuir con la propietaria hay que firmar un acuerdo antes, incluso para betas públicas; un particular puede firmarlo ([FAQ de Steinberg](https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024), [doble licencia](https://github.com/juce-framework/JUCE/blob/master/JUCE.spdx.json)) |
| **Qt 6** | LGPLv3 en la mayoría de módulos, GPLv3 en algunos, o comercial | Abierta: 0 €. Small Business: **546 €/año** (aplicaciones) o **1090 €/año** (dispositivos), con ingresos de hasta 1 M€ ([Qt](https://www.qt.io/pricing/qt-for-small-business), [módulos](https://doc.qt.io/qt-6/licensing.html)) |
| **Slint** | GPLv3, libre de regalías o comercial | Libre de regalías: 0 €, con atribución y **sin sistemas embebidos**. Plan Individual: 0 €, código cerrado y embebido hasta 100 dispositivos/año. Precios de empresa no publicados en la página leída ([precios](https://slint.dev/pricing), [licencias](https://github.com/slint-ui/slint/blob/master/LICENSE.md)) |
| **Flutter** | BSD-3 | 0 € ([repo](https://github.com/flutter/flutter)) |
| **cpal, fundsp, egui, iced** | Permisivas (MIT / Apache-2.0) | 0 € |
| **miniaudio** | Dominio público o MIT-0 | 0 € ([repo](https://github.com/mackron/miniaudio)) |
| **Oboe** | Apache-2.0 | 0 € ([repo](https://github.com/google/oboe)) |

El límite de JUCE se calcula sobre los ingresos **o la financiación** de los últimos 12 meses de quien licencia, no sobre las ventas de VYNL. Cómo computa el sueldo de un particular está **[sin verificar]**: hay que preguntarlo a JUCE antes de distribuir.

## 5. Librerías de audio

### 5.1 Key lock (time-stretch)

| Librería | Licencia | Si se publica con código cerrado | Nota |
|---|---|---|---|
| **[Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch)** | MIT | Libre | Va mejor entre 0,75x y 1,5x, rango suficiente para DJ. Tiene opción para repartir el cálculo entre bloques |
| **[Rubber Band](https://breakfastquay.com/technology/license.html)** | GPLv2 o posterior, o comercial | **590 £** con atribución visible; **1490 £** sin ella y con menos de 10 empleados. Pago único, sin IVA | La que usa Mixxx, junto a SoundTouch |
| **[SoundTouch](https://www.surina.net/soundtouch/license.html)** | LGPL 2.1; también ofrece comercial | Posible cumpliendo la LGPL | Ligera; candidata para hardware reducido **[criterio]** |

Elección: **Signalsmith** por licencia, detrás de una interfaz. Calidad y CPU se deben comparar con música real; aquí no se han medido.

### 5.2 Análisis de BPM y tonalidad

| Librería | Licencia | Estado |
|---|---|---|
| [aubio](https://github.com/aubio/aubio) | GPLv3 | Última versión de 2019, con cambios en 2026 |
| [Essentia](https://essentia.upf.edu/licensing_information.html) | AGPLv3 o comercial a consultar; modelos CC BY-NC-SA | Activa, muy completa y pesada |
| [libKeyFinder](https://github.com/mixxxdj/libkeyfinder) | GPLv3 | 2.2.8 (2023), mantenida por Mixxx |
| [qm-dsp](https://github.com/c4dm/qm-dsp) | GPL | Sin cambios desde 2022 |
| [Beat This!](https://github.com/CPJKU/beat_this) | MIT, código y pesos | Red neuronal en PyTorch; modelo pequeño de unos 8 MB. Avisa de que parte del material de entrenamiento tiene derechos |

**Aquí está el hueco si se quiere vender con código cerrado:** las cuatro librerías clásicas son GPL o AGPL. Salidas: algoritmo propio (en música de tempo constante es abordable; la tonalidad, mediante cromagrama y perfiles), Beat This! exportado a un formato portable **[sin verificar]** o licencia comercial de Essentia.

### 5.3 Decodificación

| Librería | Licencia | Formatos |
|---|---|---|
| [dr_libs](https://github.com/mackron/dr_libs) | Dominio público | WAV, FLAC, MP3 |
| JUCE | La de JUCE | WAV, AIFF, FLAC, Vorbis, Opus y MP3 por software |
| [Symphonia](https://github.com/pdeljanov/Symphonia) (Rust) | MPL-2.0 | Los anteriores salvo Opus, más ALAC y AAC-LC; no HE-AAC |
| [FFmpeg](https://ffmpeg.org/legal.html) | LGPL 2.1+, o GPL según compilación | Casi todo. Con código cerrado: enlace dinámico y sin `--enable-gpl` |

- **MP3:** Fraunhofer cerró su programa de licencias el [23-04-2017](https://www.iis.fraunhofer.de/en/ff/amm/prod/audiocodec/audiocodecs/mp3.html). En la práctica se trata como libre.
- **AAC:** sigue habiendo licencia de patentes de Via LA: [0,98 $ por unidad](https://www.via-la.com/aac-license-fees-structures/) en el primer tramo de la tarifa estándar. Las condiciones para software de PC y el mínimo están **[sin verificar]**. Para no distribuir un decodificador propio conviene usar el del sistema (Media Foundation, MediaCodec); en Linux queda abierto.

## 6. Efecto de la licencia según el destino

| | **Uso personal, sin distribuir** | **Publicar como software libre** | **Vender o publicar cerrado** |
|---|---|---|---|
| A · JUCE | 0 €. Vale cualquier librería GPL | 0 € con AGPLv3; compatible con ASIO GPLv3 y Rubber Band | 0 € hasta 20 000 $/año; después Indie o Pro. Acuerdo ASIO gratuito |
| B · Rust + Slint | 0 € | 0 € | 0 € como Individual o con atribución |
| C · Flutter + C++ | 0 € | 0 € | 0 € |
| D · Qt | 0 € | 0 € | 0 € cumpliendo la LGPL (enlace dinámico, relinkado); o 546 €/año |
| F · Mixxx | 0 € | 0 €, siempre GPL | Se puede cobrar, pero entregando el código bajo GPL |
| **Librerías GPL** (aubio, Essentia, KeyFinder, qm-dsp, Rubber Band) | **Sin efecto** | Sin efecto, con licencia compatible | **Vetadas**, o pagar donde haya licencia comercial |

- La GPL y la AGPL obligan al distribuir (la AGPL, también al ofrecer uso por red). Usarlas en privado no obliga a publicar nada.
- **La trampa es meter GPL «porque es personal» y querer vender después.** Regla propuesta: en el motor, solo licencias permisivas; lo GPL, únicamente como componente opcional y sustituible.
- Un SDK cerrado de un servicio de música (véase [fuentes-streaming.md](fuentes-streaming.md)) chocaría con distribuir la aplicación bajo GPL/AGPL. Otro motivo para mantener esa regla.

## 7. Qué se aprende de Mixxx

[Mixxx](https://github.com/mixxxdj/mixxx) es C++ con Qt 6 y licencia [GPLv2 o posterior](https://github.com/mixxxdj/mixxx/blob/main/LICENSE). La versión 2.6 (diciembre de 2026) añade stems a partir de archivos ya separados.

**Ideas que conviene adoptar** (las ideas, no el código):

- El callback de audio pide un bloque y el motor lo produce; ahí se desaconsejan la E/S y los bloqueos ([guía del motor](https://github.com/mixxxdj/mixxx/wiki/Developer-Guide-Engine)).
- Un hilo aparte decodifica por trozos y los guarda en caché. El motor da pistas de lo que necesitará: posición actual, hot cues y loops ([`cachingreader.h`](https://github.com/mixxxdj/mixxx/blob/main/src/engine/cachingreader/cachingreader.h)).
- Todo es un control con nombre (`[Main],headMix`, `pfl`). Interfaz, MIDI y automatización hablan con los mismos controles.
- Time-stretch y análisis intercambiables.

**Lo que conviene evitar:** mapeos que dependan casi siempre de scripts, y una interfaz tan acoplada que migrarla lleve años. Mixxx mantiene a la vez la interfaz clásica y la nueva en QML; su CMake ya contempla Android ([CMakeLists](https://github.com/mixxxdj/mixxx/blob/main/CMakeLists.txt)).

**¿Partir de Mixxx?** Es lo más rápido para tener algo que mezcle, pero ata el proyecto a la GPL y a una base ajena enorme. Solo compensa si el fin fuera usar un programa de DJ y no construir uno. Sirve muy bien como referencia de comportamiento. **No se debe copiar código suyo**, tampoco a través de la IA, si se quiere conservar la opción de cerrar el producto.

## 8. Recomendación razonada

**Opción A con frontera estricta:**

| Parte | Tecnología |
|---|---|
| `engine/` (DSP, decks, mezclador, análisis) | C++20 sin JUCE; prohibido incluir sus cabeceras |
| Dispositivos, MIDI | JUCE 9 tras una interfaz propia |
| HID | hidapi |
| Interfaz | JUCE con waveforms en OpenGL |
| Key lock | Signalsmith Stretch |
| Decodificación | dr_libs o JUCE; AAC con el decodificador del sistema |
| Datos | SQLite (dominio público) |

**Por qué no las otras.** Rust es una base excelente y más segura, pero hoy le falta WASAPI exclusivo en cpal y obliga a unir más piezas antes de oír nada. Flutter tiene la mejor interfaz táctil, pero añade un puente y un segundo lenguaje sin quitar trabajo al motor. Qt es sólido, aunque más pesado, y no aporta ASIO ni MIDI.

**El punto débil de JUCE es la interfaz táctil**, sobre todo en Android. Por eso la frontera es una condición de la recomendación, no un adorno: si esa capa no convence, Flutter o Slint pueden ocupar su sitio.

### Prueba de validación (primeros días de la fase 1)

Se da por buena la elección si se cumplen las tres:

1. Un MP3 suena por ASIO en la controladora con 128 frames, máster en 1-2 y cue en 3-4, 30 minutos sin cortes.
2. Dos waveforms se desplazan a 60 fps estables en este portátil mientras suena.
3. La misma base compila y suena en una tablet Android o una Raspberry Pi, según el equipo que se elija para el «todo en uno». Con el destino confirmado, esta prueba es **obligatoria**.

## 9. Qué la haría cambiar

| Si ocurre esto | Se iría a |
|---|---|
| Android o tablet pasa a ser el destino **principal** | Flutter + el mismo motor C++ |
| Falla la prueba 2 o el táctil de JUCE no convence | Slint o Flutter sobre el mismo motor |
| Valentino prefiere Rust o prioriza la seguridad de memoria, y cpal publica WASAPI exclusivo | Rust + Slint |
| Se quiere licencia permisiva de principio a fin | C++ con miniaudio/Oboe o Rust, sin JUCE |
| Los ingresos superan 20 000 $/año | Se mantiene JUCE, pagando Indie |
| Basta con adaptar un programa libre | Mixxx |
| JUCE endurece sus condiciones | Seguir en JUCE 9 y sustituir la capa de plataforma |

## 10. Riesgos

| Riesgo | Mitigación |
|---|---|
| La controladora (Traktor S2 MK3) usa HID con protocolo propio | hidapi y un decodificador propio, comprobado con el aparato conectado |
| La tarjeta integrada no baja de 10 ms en compartido | ASIO con la controladora; WASAPI como respaldo |
| JUCE 9 es reciente y la IA conoce peor sus API | Fijar versión, leer cabeceras y [`BREAKING_CHANGES.md`](https://github.com/juce-framework/JUCE/blob/master/BREAKING_CHANGES.md) |
| Errores de memoria y carreras en C++ | Tests del motor sin tarjeta, sanitizers, detector de asignaciones en el hilo de audio |
| Análisis de BPM y key sin librería permisiva lista | Interfaz común; empezar por BPM constante y corrección manual |
| Android con máster y cue simultáneos | Exigir interfaz de 4 canales y probar en hardware real |
| La frontera con JUCE se erosiona | Compilar `engine/` y sus tests sin JUCE en integración continua |

## 11. Sin verificar

- Cómo computa JUCE los ingresos de un particular.
- Condiciones de AAC para software de PC y caducidad de sus patentes.
- Precios de empresa de Slint.
- Beat This! fuera de PyTorch, y su coste en una Raspberry Pi.
- Rendimiento gráfico, consumo y tamaño de binario de cada opción: no se ha construido ningún prototipo.
- Doble salida simultánea en Android.
- Disponibilidad del driver USB Audio 2 con ASIO de Microsoft.
