# Brief para Claude Code — Nueva aplicación de DJ

> Documento de arranque del proyecto. Léelo entero antes de escribir código.
> Autor del encargo: Valentino Martínez Linares. Fecha: 2026-12-30.
> Objetivo de la primera sesión: investigación + arquitectura + prototipo mínimo
> que suene, no la aplicación completa.

---

## 1. Qué queremos construir

Una aplicación de DJ propia, pensada para usarse con una **controladora DJ**
(MIDI/HID) y también con **pantalla táctil**, con el máximo de funcionalidades
de un programa de DJ profesional:

- Decks (2 al principio, arquitectura preparada para 4)
- Mezclador completo (EQ, filtro, crossfader, gain, cue/PFL)
- Efectos (FX) por deck y/o máster
- Hot cues, loops, beatjump, slip, sync, key lock / key shift
- Biblioteca/buscador de tracks (local + streaming)
- Waveforms, BPM y tonalidad (key) detectados automáticamente
- Grabación de la sesión
- Mapeo de controladoras (MIDI learn)
- **Integración con Spotify y SoundCloud**: conectar ambas cuentas, buscar
  tracks/playlists desde el buscador de la app y cargarlas en los decks
  (ver §5)

Referencias de funcionalidad: **Traktor Pro** y **VirtualDJ**, que Valentino
ya tiene instalados en su PC, y en segundo plano Serato DJ, rekordbox y djay.

### Restricción clave de rendimiento

Debe ser **eficiente**: puede acabar corriendo en hardware reducido
(mini-PC / placa tipo Raspberry Pi o similar) o incluso como **app de
Android**. Todavía no está decidido el destino final, así que:

- Nada de frameworks pesados sin justificarlo.
- El motor de audio debe ser nativo y de baja latencia.
- La UI debe funcionar bien con pantalla táctil (botones grandes, gestos)
  y también con ratón/teclado.
- Separar motor de audio / lógica / UI para poder portar la UI sin reescribir
  el motor.

---

## 2. Referencia: Traktor y VirtualDJ

Valentino tiene Traktor y VirtualDJ instalados en su PC. Son la referencia
de funcionalidades y efectos que la aplicación debe igualar o superar:
estudiar cómo funcionan, qué efectos tienen y qué funcionalidades ofrecen,
y usar eso como base sólida de requisitos para el desarrollo.

Entregable de esta parte: una tabla de funcionalidades de Traktor y
VirtualDJ (efecto a efecto, función a función) marcada como
*imprescindible / deseable / descartada*, que servirá de checklist del
producto.

---

## 3. Funcionalidades objetivo (checklist)

### Núcleo (MVP)

- [ ] 2 decks con play/pause, cue, jog/scratch básico, pitch/tempo
- [ ] Crossfader + faders de canal, gain, EQ de 3 bandas, filtro
- [ ] PFL/cue en auriculares (salida separada)
- [ ] Waveform por deck (overview + zoom) con beatgrid
- [ ] Detección de BPM y beatgrid, sync entre decks
- [ ] Key lock (time-stretch sin cambiar tono)
- [ ] Hot cues (8 por deck) y loops (auto-loop 1/2/4/8/16 + manual)
- [ ] Biblioteca local: importar carpetas, metadatos, búsqueda, playlists
- [ ] Buscador unificado (local + fuentes de streaming disponibles)
- [ ] Soporte de controladora MIDI con mapeo (MIDI learn) y LEDs
- [ ] UI táctil usable sin controladora
- [ ] Grabación de la mezcla (solo fuentes que lo permitan, ver §5)

### Segunda oleada

- [ ] 4 decks / decks de samples (remix decks)
- [ ] FX: echo, reverb, flanger, phaser, gate, beatmasher, freeze…
      (cada uno reimplementado, con parámetros y dry/wet)
- [ ] Key detection y key shift, mezcla armónica (rueda Camelot)
- [ ] Slip mode, beatjump, quantize
- [ ] Stems (separación voz/batería/bajo/melodía en tiempo real)
- [ ] Automix
- [ ] Importar colecciones/cues de Traktor, VirtualDJ, rekordbox, Serato
- [ ] Salida de vídeo / visuales (si se decide)
- [ ] Modo standalone en hardware reducido / build de Android

---

## 4. Arquitectura propuesta (a validar en la fase 0)

Opciones a comparar con pros/contras antes de decidir:

| Opción | Pros | Contras |
|---|---|---|
| **C++ con JUCE** | Estándar de facto en audio/DJ, baja latencia, multiplataforma (Win/Mac/Linux/Android/iOS), MIDI y audio integrados | Curva de aprendizaje, UI hay que trabajarla |
| **Rust** (cpal, fundsp, egui/iced) | Seguridad, rendimiento, ecosistema audio creciendo | Menos librerías DJ listas, más trabajo propio |
| **Flutter + motor nativo** | UI táctil excelente y rápida de desarrollar, Android fácil | El audio en tiempo real va en nativo igualmente; puente FFI |

Recomendación inicial a contrastar: **motor de audio nativo (C++/JUCE o
Rust) separado de la UI**, con una interfaz de mensajes clara entre ambos,
para que la UI pueda ser táctil/Android sin tocar el DSP.

Puntos que la arquitectura debe resolver desde el día 1:

- Latencia objetivo: < 10 ms de buffer en escritorio; medir y registrar.
- Hilo de audio en tiempo real: sin asignaciones de memoria ni bloqueos.
- Análisis de tracks (BPM/key/waveform) en segundo plano con caché.
- Abstracción de **fuentes de música**: local, Spotify, TIDAL, SoundCloud,
  Beatport… cada una como plugin con capacidades declaradas (grabar,
  stems, offline, pitch), para que la UI y el motor se adapten por fuente.
- Abstracción de **controladoras**: mapeos por modelo en archivos
  declarativos + MIDI learn.
- Persistencia: biblioteca, cues y ajustes en SQLite o similar.

---

## 5. Spotify

Requisito de Valentino: conectar su cuenta de Spotify para, desde el
buscador de tracks de la aplicación, seleccionar canciones de Spotify y
cargarlas en los decks, como ya hacen otros programas (Serato, rekordbox,
djay, VirtualDJ…).

Investigación previa (2026-12-30):

- Desde el 24 de septiembre de 2025, Spotify Premium se integra dentro de
  rekordbox, Serato y djay (escritorio, 51 mercados); en diciembre de 2025
  llegó a rekordbox/djay en iOS/Android, y el 15 de septiembre de 2026 se
  sumaron VirtualDJ, Cross DJ y edjing Mix.
- El usuario inicia sesión con su cuenta Premium dentro del programa DJ,
  accede a su biblioteca/playlists y al catálogo, y mezcla en tiempo real.
- En esas integraciones: solo online, no se puede grabar la mezcla con
  tracks de Spotify, sin stems sobre esos tracks y máximo 4 tracks sonando
  a la vez.

Tarea para Claude Code: investigar cómo resuelven esa integración los
programas existentes y qué vías técnicas hay para replicar la experiencia
(conectar cuenta, buscar, cargar en deck) en esta aplicación, y diseñar la
capa de fuentes para que Spotify sea una fuente más junto a la biblioteca
local. Las decisiones sobre vías de acceso las toma Valentino.

### SoundCloud (mismo requisito que Spotify)

Requisito de Valentino: lo mismo que con Spotify, conectar su cuenta de
SoundCloud, buscar desde el buscador de la aplicación y cargar los tracks
en los decks.

Investigación previa (2026-12-30):

- SoundCloud ya se integra en programas DJ desde 2018: Serato DJ Pro/Lite,
  rekordbox, VirtualDJ, djay, Cross DJ, edjing, Denon PRIME, DJUCED, DEX3
  (Traktor DJ 2 salió de la lista en septiembre de 2024).
- Planes: **Go+** permite mezclar el catálogo en streaming dentro de esos
  programas; el plan **SoundCloud DJ** añade guardado offline ilimitado
  dentro de la app DJ (hoy en VirtualDJ y rekordbox).
- La experiencia en esos programas: iniciar sesión dentro de la app,
  SoundCloud aparece como fuente en el navegador, se busca el catálogo,
  se ven likes/playlists y se carga el track en cualquier deck; BPM, key,
  waveform, hot cues y loops funcionan y se guardan para la próxima vez.
- API oficial de SoundCloud (developers.soundcloud.com): OAuth 2.1,
  búsqueda de tracks, datos del usuario y URLs de stream para reproducir
  en un reproductor propio. Registrar una app requiere suscripción
  Artist Pro; hay límites de peticiones (streams/día, búsquedas/hora).

Tarea para Claude Code: investigar cómo resuelven esa integración los
programas existentes y qué vías técnicas hay para replicar la experiencia
(conectar cuenta, buscar, cargar en deck, cues/loops persistentes) en esta
aplicación, y diseñar SoundCloud como una fuente más en la capa de fuentes,
al mismo nivel que Spotify y la biblioteca local. Las decisiones sobre
vías de acceso las toma Valentino.

---

## 6. Plan de trabajo por fases

### Fase 0 — Investigación y decisión (primera sesión)

1. Tabla de funcionalidades Traktor vs VirtualDJ (checklist §3 revisada).
2. Comparativa de stack (JUCE / Rust / Flutter+nativo) con una prueba de
   latencia mínima si es viable.
3. Confirmar datos que faltan (ver §7).
4. Decidir stack y estructura del repo.

### Fase 1 — Prototipo que suena

- Un deck que carga un MP3/WAV local, play/pause/cue, pitch, waveform.
- Salida máster + auriculares.
- UI mínima táctil.
- Control MIDI básico (play, cue, pitch) con la controladora de Valentino.

### Fase 2 — MVP mezclable

- 2 decks, mezclador, EQ/filtro, sync, hot cues, loops, biblioteca local
  con buscador, grabación.

### Fase 3 — Diferenciación

- FX, key detection/shift, importación de colecciones, fuentes de
  streaming (Spotify y SoundCloud primero), 4 decks/stems según prioridad.

---

## 7. Datos que necesitamos de Valentino

- Modelo exacto de su controladora DJ (y si tiene tarjeta de sonido
  integrada).
- Sistema operativo principal de desarrollo/uso (Windows asumido por
  Traktor/VirtualDJ; confirmar).
- Hardware reducido objetivo si lo hay (mini-PC, Raspberry Pi, tablet
  Android…).
- ¿Uso personal o intención de publicarlo/venderlo algún día?
- Tamaño aproximado de su biblioteca local y formatos (MP3, FLAC, WAV…).

---

## 8. Reglas del proyecto

- Rendimiento primero: medir latencia y CPU en cada hito.
- UI pensada para dedos y para controladora, en ese orden.
- Documentar decisiones en `docs/` a medida que se toman.

---

## 9. Cómo debe trabajar Claude Code con este brief

1. **Primera sesión = fase 0** (§6): no empezar por la UI bonita. Entregar
   tabla de funcionalidades Traktor/VirtualDJ, comparativa de stack con
   recomendación razonada y preguntas abiertas. Esperar el OK de Valentino
   antes de crear el proyecto.
2. **Repo**: monorepo con `engine/` (motor de audio), `ui/`, `docs/`
   (decisiones y referencia) y `mappings/` (controladoras). README con
   cómo compilar y ejecutar en cada plataforma.
3. **Cada hito debe sonar**: nada de semanas de infraestructura sin audio.
   El prototipo de la fase 1 carga un archivo local y suena por máster y
   auriculares.
4. **Medir**: latencia de buffer y consumo de CPU registrados en
   `docs/rendimiento.md` en cada hito, pensando en hardware reducido.
5. **Fuentes de música como plugins** con capacidades declaradas; Spotify
   y SoundCloud entran por esa capa, igual que la biblioteca local.
6. **Preguntar antes de decidir** lo que está en §7; no asumir modelo de
   controladora ni sistema operativo.

### Prompt de arranque para pegar en Claude Code

```text
Lee el archivo brief-claude-code-app-dj.md entero. Es el encargo completo
de una aplicación de DJ propia: controladora + pantalla táctil, eficiente
para hardware reducido o Android, con las funcionalidades de Traktor y
VirtualDJ como referencia y con Spotify y SoundCloud como fuentes
conectables desde el buscador para cargar tracks en los decks.

Empieza por la fase 0 del brief: tabla de funcionalidades de Traktor y
VirtualDJ, comparativa de stack (JUCE / Rust / Flutter+nativo) con
recomendación, y lista de preguntas que necesites de mí. No crees todavía
el proyecto ni escribas código de la aplicación hasta que yo valide el
stack.
```
