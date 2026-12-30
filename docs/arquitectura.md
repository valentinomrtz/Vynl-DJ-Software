# Arquitectura

> **Stack aceptado; los detalles siguen siendo una propuesta.** Borrador de fase 0 para la opción recomendada en [comparativa-stack.md](comparativa-stack.md) (C++20 y JUCE 9).
> La fase 1 implementa solo una parte. Los tamaños y límites son puntos de partida que se ajustarán midiendo.

## 1. Principios

1. **El hilo de audio nunca espera a nadie.** Los demás hilos se adaptan a él.
2. **`engine/` no conoce JUCE, la interfaz, SQLite ni Internet.** Se compila y se prueba sin tarjeta de sonido.
3. **Una sola puerta de entrada.** Pantalla, ratón, teclado, MIDI y HID producen las mismas órdenes.
4. **N decks desde el primer día.** El 2 es configuración, nunca una constante en el código.
5. **Las capacidades de cada fuente las hace cumplir la lógica**, no solo la interfaz.

## 2. Capas

```text
┌──────────── ui/ ────────────┐   ┌──── controladoras ────┐
│ Pantallas, gestos, waveforms│   │ MIDI (JUCE), HID      │
└──────────────┬──────────────┘   └───────────┬───────────┘
               │ órdenes                      │ órdenes
               ▼                              ▼
┌───────────────────────── lógica ─────────────────────────┐
│ Registro de controles · sesión · sync · biblioteca       │
│ fuentes · análisis · SQLite · política de capacidades    │
└───────┬──────────────────────────────────────▲───────────┘
        │ cola de órdenes                      │ estado y eventos
        ▼                                      │
┌───────────────────────── engine/ ────────────┴───────────┐
│ Decks → key lock → EQ/filtro → FX → mezclador            │
│ Buses: máster, cue, grabación                            │
└───────────────────────────┬──────────────────────────────┘
                            ▼
              plataforma: ASIO · WASAPI · ALSA/JACK · Oboe
```

| Capa | Puede depender de | No puede depender de |
|---|---|---|
| `engine/` | C++20, DSP permisivo | JUCE, UI, SQLite, red |
| Lógica | `engine/`, SQLite | Componentes de UI |
| Plataforma | JUCE, hidapi | UI |
| `ui/` | Interfaz de la lógica, JUCE | Interior de `engine/` |

El motor expone una API pequeña: `preparar(frecuencia, bloque_máx, canales)`, `procesar(entradas, salidas, n)`, `enviar(orden)` y `leer_estado()`. Si algún día la interfaz fuese Flutter o Slint, bastaría una envoltura en C sobre la lógica.

La lógica no figura entre las carpetas del brief. **Propuesta:** añadir `core/` junto a `engine/` y `ui/`.

## 3. Hilos

| Hilo | Prioridad | Hace | Prohibido |
|---|---|---|---|
| **Audio** | Tiempo real (MMCSS, `SCHED_FIFO`, Oboe) | Consumir órdenes, procesar, publicar estado | Todo lo de §4.1 |
| **Lectura** | Alta | Decodificar por delante del cabezal | Bloquear al de audio |
| **Controladoras** | Alta | Traducir MIDI/HID a órdenes; enviar LEDs | Consultar SQLite |
| **Lógica** | Normal | Sesión, sync, políticas | Cálculos largos |
| **UI** | Normal | Dibujar y recoger gestos | Decodificar, SQL, red |
| **Análisis** | Baja, 1 a N | BPM, key, waveform, volumen | Usar todos los núcleos mientras se mezcla |
| **Base de datos** | Normal | Escrituras en serie | - |
| **Grabación** | Normal | Vaciar su anillo a disco | - |

## 4. Hilo de audio

### 4.1 Reglas

Sin `new`/`delete`, sin crecer contenedores, sin mutex, sin E/S, sin logs, sin excepciones y sin llamadas al sistema de duración desconocida. Además:

- Memoria reservada en `preparar()` para el bloque máximo.
- Protección contra denormales activada.
- Ningún trabajo con pico: si un algoritmo calcula cada N muestras, se reparte entre bloques (Signalsmith ofrece esa [opción](https://github.com/Signalsmith-Audio/signalsmith-stretch#split-computation)).
- Todo parámetro continuo se suaviza unos milisegundos para evitar chasquidos.
- Si falta audio, se emite un fundido a silencio y se incrementa un contador. Nunca se espera.

En depuración, un interceptor de asignaciones aborta el test si el hilo de audio pide memoria.

### 4.2 Paso de mensajes

| Dirección | Mecanismo | Contenido |
|---|---|---|
| Lógica → audio | Cola SPSC sin bloqueos, de tamaño fijo | Órdenes discretas: play, saltar, activar loop, cambiar track |
| Lógica → audio | Átomo por parámetro (vale el último valor) | Faders, EQ, tempo |
| Audio → resto | Instantánea coherente con triple buffer | Posición, tempo, niveles, estado de cada deck |
| Audio → lógica | Cola SPSC | Eventos: fin de track, falta de datos |
| Audio → grabación | Anillo SPSC | Bus de grabación |

- **Un solo productor:** controladoras y UI envían a la lógica, y esta escribe en la cola. Si medir demuestra que ese paso retrasa el jog, las controladoras tendrán una cola propia.
- Una orden son datos simples de tamaño fijo: `tipo, deck, valor, frame_de_aplicación`. Ese último campo permite cuantizar con precisión de muestra.
- **Cola llena:** las órdenes discretas no se pierden en silencio. Se cuentan, se registran y se reintentan fuera del hilo de audio.

### 4.3 Carga y liberación de tracks

1. Un hilo de trabajo abre el track y prepara el objeto completo.
2. Envía el puntero por la cola; el audio lo intercambia entre bloques, con un fundido corto.
3. El audio devuelve el puntero antiguo por una cola de retirada.
4. Otro hilo lo destruye. **El audio nunca libera memoria.**

### 4.4 Datos del track en memoria

Un track estéreo de 5 minutos en `float` a 48 kHz ocupa unos 115 MB; cuatro decks, unos 460 MB. Es asumible en este PC, pero no en una placa pequeña.

**Propuesta:** caché por trozos con prioridades (cabezal, hot cues, loops, resto), presupuesto configurable y opción de guardar el track entero cuando haya memoria. La fase 1 puede empezar con el track completo detrás de la misma interfaz, `leer(frame, n) → datos | faltan`.

### 4.5 Cadena de un deck

`lectura → velocidad (pitch, jog, scratch) → key lock → ganancia → EQ → filtro → FX → fader → crossfader → máster`

- La posición es de 64 bits con fracción, en frames del track. Toda conversión a segundos se hace fuera.
- El scratch y el jog usan interpolación directa y **evitan el key lock**, que añade latencia y no admite marcha atrás.
- El cue (PFL) se toma antes del fader de canal.
- La latencia del key lock se compensa en la posición que ve la interfaz y en el sync.

### 4.6 Salidas

El motor produce buses con nombre (`máster`, `cue`, `grabación`); una tabla los asigna a canales físicos.

| Configuración | Tratamiento |
|---|---|
| Una tarjeta de 4 o más canales | Camino principal: un reloj, un callback |
| Dos tarjetas | La del máster manda. La de cue recibe un anillo con remuestreo adaptativo. **Después de la fase 1** |
| Tarjeta de 2 canales | Modo adaptador: máster mono por la izquierda y cue mono por la derecha |

En Windows el orden de preferencia es ASIO, WASAPI de baja latencia y WASAPI compartido. El exclusivo queda como opción manual: en la [prueba de este equipo](rendimiento.md) sus eventos llegaron a ráfagas de hasta unos 80 ms. Al abrir un dispositivo, la aplicación debe **medir los intervalos reales** y avisar si no cumple, sin fiarse de lo que declara el driver.

## 5. Registro de controles

Todo lo manejable tiene un identificador estable, que usan la UI, los mapeos y los atajos:

```text
deck.1.play            bool
deck.1.tempo           real   -1..1
deck.1.hotcue.3        disparo
mixer.channel.2.eq.low real   0..1
mixer.crossfader       real   -1..1
```

Cada control declara tipo, rango, valor por defecto, si es continuo o discreto y si admite *soft takeover*. El número de deck es un índice, no parte de un nombre fijo.

## 6. Controladoras

```text
dispositivo → transporte (MIDI | HID) → decodificador → mapeo → control → lógica
                                                          ▲                  │
LED y pantallas ◄──────────── reglas de salida ◄──────────┴───── estado ◄────┘
```

- El **transporte** entrega eventos normalizados. Así, MIDI learn sirve igual para HID.
- El **mapeo** es un archivo declarativo en `mappings/`, con esquema versionado y validado al cargar.

Ejemplo orientativo (los números no corresponden a ningún modelo real):

```json
{
  "schema": 1,
  "device": { "name": "Ejemplo", "transport": "midi", "match": "Ejemplo DJ*" },
  "layers": ["shift"],
  "inputs": [
    { "when": "note:1:11", "do": "deck.1.play", "mode": "toggle" },
    { "when": "cc14:1:0:32", "do": "deck.1.tempo", "takeover": "soft" },
    { "when": "cc:1:33", "do": "deck.1.jog", "mode": "relative", "ticks_per_turn": 720 }
  ],
  "outputs": [
    { "from": "deck.1.playing", "send": "note:1:11", "on": 127, "off": 0 }
  ]
}
```

| Asunto | Diseño |
|---|---|
| **MIDI learn** | Elegir el control en pantalla, mover el mando, detectar el tipo (botón, absoluto, relativo, 14 bits) con varios mensajes y confirmar |
| **Ajustes del usuario** | Se guardan en un archivo aparte que se superpone al original |
| **LEDs** | Son función del estado, no de la pulsación. Se envían solo los cambios, con límite de frecuencia, y todos al reconectar |
| **Desconexión** | El audio sigue. Al volver, se recupera el mapeo y se aplica *soft takeover* |
| **HID propietario** | Un decodificador por familia en C++ que emite los mismos eventos |
| **Scripts** | No al principio. Se valoran solo si un modelo concreto no cabe en lo declarativo |

## 7. Análisis en segundo plano

`cola → decodificar una vez → {waveform, BPM y beatgrid, key, volumen} → caché → aviso a la UI`

- **Prioridades:** track cargado en un deck, tracks visibles, resto de la biblioteca.
- **Progresivo:** la waveform aparece por tramos y el track se puede reproducir desde el primer momento.
- **Cede el paso:** un trabajador mientras se mezcla en hardware reducido; pausa automática si el callback se acerca a su límite.
- **Clave de caché:** huella del contenido de audio, analizador, versión y parámetros. Mover o renombrar un archivo no obliga a repetir, y cambiar de algoritmo invalida solo lo suyo.
- La huella excluye las etiquetas, para que editar el título no invalide nada.
- **Lo corregido a mano manda** y nunca se sobrescribe al reanalizar.
- La waveform se guarda en varios niveles de zoom, con mínimo, máximo y energía en tres bandas.

Los analizadores van tras una interfaz (`IBeatAnalyzer`, `IKeyAnalyzer`). La implementación depende de la licencia: véase [comparativa-stack.md §5.2](comparativa-stack.md).

## 8. Persistencia (SQLite)

En modo WAL, con una conexión de escritura y varias de lectura. Migraciones numeradas con `PRAGMA user_version` y copia de seguridad previa. Las posiciones se guardan en frames junto a la frecuencia de muestreo del track.

```sql
CREATE TABLE source (
  id INTEGER PRIMARY KEY,
  kind TEXT NOT NULL UNIQUE              -- 'local', 'soundcloud'...
);

CREATE TABLE track (
  id INTEGER PRIMARY KEY,
  source_id INTEGER NOT NULL REFERENCES source(id),
  external_id TEXT NOT NULL,             -- local: UUID propio
  content_hash TEXT,                     -- NULL si la fuente no da PCM
  title TEXT, artist TEXT, album TEXT, genre TEXT, year INTEGER,
  duration_ms INTEGER, sample_rate INTEGER, channels INTEGER,
  rating INTEGER, added_at INTEGER NOT NULL, last_played_at INTEGER,
  play_count INTEGER NOT NULL DEFAULT 0,
  UNIQUE (source_id, external_id)
);
CREATE INDEX track_hash ON track(content_hash);

CREATE TABLE local_file (                -- un track puede tener varias copias
  id INTEGER PRIMARY KEY,
  track_id INTEGER NOT NULL REFERENCES track(id) ON DELETE CASCADE,
  path TEXT NOT NULL UNIQUE,
  size INTEGER NOT NULL, mtime INTEGER NOT NULL,
  missing INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE analysis (                  -- caché regenerable
  id INTEGER PRIMARY KEY,
  track_id INTEGER NOT NULL REFERENCES track(id) ON DELETE CASCADE,
  kind TEXT NOT NULL,                    -- 'beat', 'key', 'loudness', 'waveform'
  analyzer TEXT NOT NULL, version INTEGER NOT NULL, params_hash TEXT NOT NULL,
  result TEXT,                           -- JSON pequeño
  blob_path TEXT,                        -- waveforms, fuera de la base
  created_at INTEGER NOT NULL,
  UNIQUE (track_id, kind, analyzer, version, params_hash)
);

CREATE TABLE beatgrid (                  -- la rejilla vigente
  track_id INTEGER PRIMARY KEY REFERENCES track(id) ON DELETE CASCADE,
  markers TEXT NOT NULL,                 -- JSON: [{frame, bpm, beat}]
  is_manual INTEGER NOT NULL DEFAULT 0,
  locked INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE cue (
  id INTEGER PRIMARY KEY,
  track_id INTEGER NOT NULL REFERENCES track(id) ON DELETE CASCADE,
  kind TEXT NOT NULL,                    -- 'main', 'hot', 'loop'
  slot INTEGER,                          -- 0..7 en hot cues
  start_frame INTEGER NOT NULL, end_frame INTEGER,
  label TEXT, color INTEGER,
  UNIQUE (track_id, kind, slot)
);

CREATE TABLE playlist (
  id INTEGER PRIMARY KEY,
  parent_id INTEGER REFERENCES playlist(id) ON DELETE CASCADE,
  name TEXT NOT NULL, is_folder INTEGER NOT NULL DEFAULT 0,
  position INTEGER NOT NULL
);

CREATE TABLE playlist_item (
  id INTEGER PRIMARY KEY,
  playlist_id INTEGER NOT NULL REFERENCES playlist(id) ON DELETE CASCADE,
  track_id INTEGER NOT NULL REFERENCES track(id) ON DELETE CASCADE,
  position INTEGER NOT NULL
);

CREATE TABLE session (
  id INTEGER PRIMARY KEY, started_at INTEGER NOT NULL, ended_at INTEGER,
  recording_path TEXT
);

CREATE TABLE history (
  id INTEGER PRIMARY KEY,
  session_id INTEGER NOT NULL REFERENCES session(id) ON DELETE CASCADE,
  track_id INTEGER REFERENCES track(id) ON DELETE SET NULL,
  deck INTEGER NOT NULL, played_at INTEGER NOT NULL
);

CREATE TABLE setting (key TEXT PRIMARY KEY, value TEXT NOT NULL);

CREATE VIRTUAL TABLE track_fts USING fts5(
  title, artist, album, genre, content='track', content_rowid='id',
  tokenize='unicode61 remove_diacritics 2'
);
```

- `track_fts` necesita disparadores que la mantengan al día. Ignora las tildes: «cancion» encuentra «canción».
- **Las credenciales no van en SQLite**, sino en el almacén seguro del sistema.
- Si una fuente prohíbe analizar o conservar derivados, no se escriben sus filas en `analysis`. Los cues del usuario sí se guardan.

## 9. Fuentes de música: interfaz de alto nivel

El detalle (capacidades, login, errores, grabación) está en [fuentes-streaming.md §6](fuentes-streaming.md). Aquí solo se fija lo que afecta al motor.

```text
IMusicSource
  identidad()
  capacidades()            generales, y capacidades(track) si varían
  buscar(...), playlists(...)          si catálogo = sí
  abrir(track) → IPcmStream            solo si pcm = sí
  transporte_externo() → ITransport    solo si pcm = no y hay control remoto

IPcmStream     leer · saltar · duración · nivel de buffer · cerrar
ITransport     play · pausa · posición aproximada
```

**Una fuente puede no entregar PCM al motor**, y la arquitectura lo admite sin fingir lo contrario:

| | Deck con PCM | Fuente sin PCM |
|---|---|---|
| ¿Pasa por el motor? | Sí | **No**: suena fuera, por su propio reproductor |
| Pitch, EQ, scratch, FX, cue, sync | Sí, según capacidades | No |
| Waveform y análisis | Sí, si se permite | No |
| Grabación | Si la fuente lo permite | Nunca |
| Cómo se muestra | Deck normal | Reproductor aparte, o solo búsqueda y referencia |

- El motor recibe un flujo PCM y una política. No sabe de servicios, credenciales ni URL.
- `ITransport` es solo un hueco previsto. Usarlo exige que los términos del servicio lo permitan; hoy no se propone construirlo.
- El bus de grabación excluye en el motor los decks cuya política lo prohíba, y la interfaz lo avisa antes de empezar.
- Un `IPcmStream` de red nunca se lee desde el hilo de audio. Alimenta la misma caché por trozos que un archivo local.

## 10. Preparación para 4 decks

- Decks, canales y mapeos se indexan de `0` a `N-1`. El máximo se reserva en `preparar()`; un deck inactivo cuesta casi cero.
- **Los tests del motor se ejecutan con 2 y con 4 decks desde la fase 1**, aunque la interfaz enseñe 2.
- El crossfader asigna cada canal a A, B o directo.
- El sync elige un deck de referencia, sin suponer que «el otro» es el contrario.
- Los decks se procesan en serie en un hilo. Repartirlos entre núcleos se decidirá solo si la medición en hardware reducido lo exige.
- Un deck de samples o de stems es otra fuente de canal: el mezclador no distingue.

## 11. Interfaz y waveforms

- La interfaz lee la instantánea del motor en cada fotograma e **interpola la posición con el reloj de audio**. Sin eso, la waveform avanza a saltos del tamaño del buffer.
- La waveform se sube a la GPU una vez por track y por nivel; en cada fotograma solo cambia el desplazamiento.
- Controles táctiles de al menos 9 mm, multitáctil real (dos faders a la vez) y ninguna función accesible solo con ratón.

## 12. Pruebas y medición

| Qué | Cómo |
|---|---|
| DSP | Render sin tarjeta: entrada conocida, comparación con tolerancia |
| Tiempo real | Interceptor de asignaciones, ThreadSanitizer en Linux, órdenes aleatorias |
| Mapeos | Validar el esquema y reproducir secuencias MIDI grabadas |
| Rendimiento | Tiempo de callback (p50, p99, máximo) y cortes, en [rendimiento.md](rendimiento.md) por hito |

Objetivo inicial: que el p99 del callback no supere el 50 % del periodo con 2 decks y key lock en el equipo de referencia.

## 13. Decisiones abiertas

1. Validar el stack.
2. Añadir `core/` al repo para la lógica.
3. ~~Modelo de controladora~~: resuelto, Traktor S2 MK3. HID desde la fase 1 y tarjeta de 4 canales (véase [0001](decisiones/0001-requisitos-confirmados.md)).
4. Hardware reducido de destino: fija el presupuesto de memoria de §4.4.
5. Analizador de BPM y key, según se vaya a publicar o no.
6. Formato de los mapeos: JSON (propuesto) u otro.
