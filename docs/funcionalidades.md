# Funcionalidades: Traktor Pro 4 y VirtualDJ

Checklist de producto de VYNL (fase 0). Fecha: 2026-12-30.
Estado: **propuesta**. La columna «prioridad» la valida Valentino.

## 1. Cómo leer este documento

**Prioridad**

- **Imprescindible**: forma parte del MVP del §3 del brief, o el MVP no funciona bien sin ello.
- **Deseable**: segunda oleada del §3, o mejora que conviene tener.
- **Descartada**: propuesta de no hacerla. El motivo está en la nota o en el §6.

**Fase** (según el §6 del brief): **1** prototipo que suena, **2** MVP mezclable, **3** diferenciación, **P** posterior a la fase 3, **—** no se hace.

**Marcas**

- **⊕**: no está en el §3 del brief y se propone añadirla (resumen en el §5).
- **(sv)**: sin verificar. Sale de conocimiento general, no de una fuente consultada.
- **n/d**: no aparece en la documentación consultada. No equivale a «no lo tiene».
- Lo que no lleva marca en las columnas de Traktor y VirtualDJ está comprobado en las fuentes del §8.

**Versiones de referencia**

- **Traktor**: instalada la 4.5.0; la última publicada es la 4.6.0 (2026-12-15). El manual consultado es el de julio de 2024 (4.0), completado con el registro de cambios oficial hasta la 4.6.0.
- **VirtualDJ**: no se ha encontrado instalado en este PC. Se usa el manual web oficial y el registro de cambios de VirtualDJ 2026. Nada se ha probado en el programa.

---

## 2. Funciones por área

### 2.1 Decks y transporte

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| D01 Play/pausa | Sí | Sí, también Play-Stutter | Imprescindible | 1 | |
| D02 Cue | CUE y CUP | Estándar, mantener para reproducir, invertido | Imprescindible | 1 | Empezar con un solo modo, el estándar |
| D03 Número de decks | 4 | 2 o 4 en la interfaz Pro | Imprescindible (2), deseable (4) | 2 / 3 | El motor se diseña para 4 desde el principio |
| D04 Pitch/tempo | Rangos de 2 % a 100 % | Rango configurable | Imprescindible | 1 | Rangos iniciales: 8, 16, 50 y 100 % |
| D05 Pitch bend (nudge) | Botones y jog, sensibilidad ajustable | Botones +/- y jog en modo CD | Imprescindible | 2 | Sin esto no se cuadra a mano |
| D06 Jog con scratch | Sí, con controladora o timecode | Modos Vinyl y CD | Imprescindible (básico) | 2 | El scratch exige latencia muy baja |
| D07 Frenado y arranque de plato | Efecto Turntable FX | Opciones rampStopTime y rampScratchTime | Deseable | 3 | |
| D08 Reproducción inversa | Reverse, combinado con Flux | reverse y dump (censura) | Deseable ⊕ | 3 | Comparte base con slip |
| D09 Slip | Modo Flux | Slip | Deseable | 3 | Segunda oleada |
| D10 Key lock | Sí, con transposición por semitonos | Sí | Imprescindible | 2 | La elección de librería de time-stretch es una decisión de arquitectura |
| D11 Key shift | Botón giratorio KEY por canal | Por semitonos o continuo, ±6 y hasta ±1 octava | Deseable | 3 | Sale casi gratis con D10 |
| D12 Waveform general y ampliada | Stripe y waveform con zoom | Rhythm Wave y vista vertical de scratch | Imprescindible | 1 / 2 | Fase 1 con un deck |
| D13 Waveform por colores de frecuencia | 4 modos: Ultraviolet, Infrared, X-Ray y Spectrum | Varios esquemas de color | Deseable ⊕ | 3 | Útil para ver bombos y breaks |
| D14 Indicador de fase y compás | Phase meter | Beat Keeper y Phrase Indicator (16 beats) | Imprescindible ⊕ | 2 | Necesario para mezclar a ojo en pantalla |
| D15 Clonar deck | Al cargar la misma canción o arrastrarla de un deck a otro | Botón Clone | Deseable ⊕ | 3 | |
| D16 Entrada externa o micrófono | Live Input y canal AUX | Micrófono y Line-In | Deseable ⊕ | 3 | Depende de la tarjeta de sonido |
| D17 Protección del deck que suena | Opción de carga que evita cargar en un deck equivocado | Opción loadSecurity: pide confirmación | Imprescindible ⊕ | 2 | Evita cargar encima de la canción en curso; crítico en táctil |
| D18 Timecode/DVS | Traktor Scratch, modos absoluto y relativo | Sí, también timecode de Serato, Traktor y Mixvibes | Descartada | — | Ver §6 |

### 2.2 Mezclador

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| M01 Faders de canal | Sí | Sí | Imprescindible | 2 | |
| M02 Crossfader | Curva suave a cortante, asignación por canal, fundido automático | Curvas Smooth, Full, Cut y Scratch, modo hamster | Imprescindible | 2 | MVP: curva ajustable |
| M03 Gain y ganancia automática | Sí | Sí, normaliza a 0 dB | Imprescindible | 2 | La automática no está en el §3 ⊕ |
| M04 EQ de 3 bandas | 6 modelos: Classic, P600, NUO, Xone (4 bandas), Z ISO y P800 | 3 bandas | Imprescindible | 2 | MVP: un modelo isolator |
| M05 Kill por banda | Sí | Mapeable (sv) | Imprescindible ⊕ | 2 | Muy práctico en táctil |
| M06 Filtro por canal | Modelos Ladder, Xone y Z | Paso bajo/alto en un mando | Imprescindible | 2 | MVP: un modelo bipolar |
| M07 Efecto de color por canal | Mixer FX: filtro más 4 a elegir | ColorFX, 10 opciones | Deseable | 3 | Buen primer paso para los FX |
| M08 Efecto ligado al crossfader | n/d | Mix FX, 6 opciones | Deseable ⊕ | P | |
| M09 PFL y auriculares | CUE por canal, volumen y mezcla | PFL por canal, volumen y mezcla | Imprescindible | 1 / 2 | La salida separada entra ya en la fase 1 |
| M10 Salida partida mono | n/d | Stereo to mono splitter | Deseable ⊕ | 2 | Permite preescucha sin tarjeta de 4 canales, clave en Android y mini-PC |
| M11 Limitador máster | Classic, Transparent u Ozone Maximizer | Siempre activo | Imprescindible ⊕ | 2 | Uno transparente basta |
| M12 Medidores de nivel | Por canal y máster, avisan de saturación | Por canal y máster | Imprescindible ⊕ | 2 | |
| M13 Balance por canal | Sí | Efecto Pan | Deseable ⊕ | P | |
| M14 Mezclador externo | Sí | Sí, salida por deck | Deseable ⊕ | P | |
| M15 Panel máster | Master Control | Volumen, micrófono, FX, grabación | Imprescindible | 2 | MVP: volumen, nivel y grabar |
| M16 EQ sobre stems | Volumen y filtro por stem | EZRemix, ModernEQ y Stems | Deseable | 3 | Depende de los stems |

### 2.3 Sync, tempo y beatgrid

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| S01 Detección de BPM y beatgrid | Sí | Sí (CBG) | Imprescindible | 2 | En segundo plano y con caché |
| S02 Sync de tempo y fase | BeatSync y TempoSync | Sync, Match y Beat Lock | Imprescindible | 2 | Los dos modos de Traktor son buena referencia |
| S03 Deck maestro | Manual o automático, o reloj maestro | masterdeck | Imprescindible | 2 | MVP: automático |
| S04 Edición del beatgrid | Mover, TAP, reiniciar, bloquear, BPM manual | BPM Editor: ancla, ×2, /2, TAP, metrónomo | Imprescindible ⊕ | 2 | Ningún detector acierta siempre |
| S05 Beatgrid flexible | Sí, varias zonas de tempo por canción | Fluid Beatgrid | Deseable ⊕ | 3 | El formato de datos debe admitirlo desde la fase 2 |
| S06 BPM Stabilizer | n/d | Sí, desde 2026 | Descartada | — | Nicho; revisar si S05 funciona bien |
| S07 Quantize | SNAP y QUANT separados | Global, por loop y por cue | Deseable | 2 básico / 3 completo | Ver §5: el MVP necesita una versión mínima |
| S08 Metrónomo | Tick del reloj maestro | En el BPM Editor | Deseable ⊕ | 3 | Sirve para revisar la rejilla |
| S09 Ableton Link | Sí | Sí, como efecto | Deseable ⊕ | P | |
| S10 MIDI Clock | Envío y recepción | Envío | Deseable ⊕ | P | |
| S11 Sync de frase | n/d | Sí, interfaz Essentials | Deseable ⊕ | P | |

### 2.4 Cues, loops y saltos

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| C01 Hot cues | 8 | 8 visibles, sin límite mediante mapeo | Imprescindible | 2 | 8 por deck |
| C02 Color y nombre de cue | Color según tipo; nombre editable | Sí | Deseable ⊕ | 2 | |
| C03 Tipos de cue | Fade-In y Fade-Out, entre otros | POI: cue, loop, remix, automix | Deseable | 3 | Los Fade-In/Out alimentan el automix |
| C04 Auto-loop | De 1/32 a 32 beats | De 1/32 a 128 beats | Imprescindible | 2 | MVP: 1, 2, 4, 8 y 16 |
| C05 Loop manual in/out | Sí | Sí, con Smart Loop | Imprescindible | 2 | |
| C06 Loops guardados | En los botones de hot cue | Página de Saved Loops | Deseable ⊕ | 3 | |
| C07 Mover o ajustar el loop | Página MOVE | Loops Adjust | Deseable ⊕ | 3 | Doblar y partir por la mitad sí van en el MVP |
| C08 Loop roll | Loop con Flux | Página Loop Roll | Deseable | 3 | Es loop más slip |
| C09 Beatjump | Sí | Sí | Deseable | 3 | Coste bajo; puede adelantarse a la fase 2 |
| C10 Slicer | Modo Freeze con 1-16 cortes, para controladora | Página Slicer y efecto | Deseable | P | |
| C11 Key cue | n/d | Sí | Deseable ⊕ | P | Un cue en varios tonos |
| C12 Cue loop | Al guardar un loop en hot cue | Sí | Deseable ⊕ | P | |
| C13 Scratch automático | n/d | Scratch DNA y Scratchbank | Descartada | — | Nicho |

### 2.5 FX: funcionamiento general

El detalle efecto a efecto está en el §3.

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| X01 Unidades de FX | 2 o 4, asignables a cualquier canal | Vistas de 1, 3 o 6 efectos por deck | Deseable | 3 | Propuesta: 2 unidades |
| X02 Modo de un efecto | Single: varios parámetros | FX x1 | Deseable | 3 | |
| X03 Modo cadena | Group: hasta 3 efectos con un mando cada uno | FX x3 y x6 | Deseable | 3 | |
| X04 Dry/wet | En todas las unidades | Strength en la mayoría | Deseable | 3 | Exigido en el §3 |
| X05 Sincronía con el tempo | Reloj maestro | Duraciones en beats | Deseable | 3 | |
| X06 Pre o post-fader | Insert, Post Fader o Send | Opción fxProcessing | Deseable ⊕ | 3 | Con post-fader la cola del eco sigue al bajar el canal |
| X07 FX en máster | n/d | Sí | Deseable | 3 | El §1 del brief lo pide |
| X08 FX por stem | Envío por stem | Vocal, Melody o Rhythm | Deseable | P | |
| X09 Guardar ajustes | Snapshot | Listas de efectos | Deseable ⊕ | 3 | |
| X10 Plugins VST | n/d | Sí | Descartada | — | Ver §6 |
| X11 Pattern Player | Sí | Efecto Beat Grid (sv) | Descartada | — | Lo cubre un sampler sencillo |

### 2.6 Stems, samples y remix

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| T01 Separación en stems | Batería, bajo, voz y resto; se genera antes, en 1/3 a 2/3 de la duración según la CPU | Voz, instrumentos, bajo, bombo y charles | Deseable | 3 | Preparar antes es la vía realista en hardware reducido |
| T02 Separación en tiempo real | n/d; genera un archivo, aunque puede lanzarse con la canción sonando | Sí, recomienda GPU potente o Apple Silicon | Deseable | P | Sin GPU, VirtualDJ baja la calidad |
| T03 Volumen, mute y filtro por stem | Sí | Pads y EQ | Deseable | 3 | |
| T04 Archivos .stem.mp4 | Sí | n/d | Deseable ⊕ | 3 | Reutiliza los ya creados en Traktor |
| T05 Sampler | Remix Decks: 64 samples en 4 columnas | Bancos de hasta 64 samples | Deseable | 3 | Empezar con 8 pads por banco |
| T06 Modos de disparo | Latch y Gate, por celda | On/Off, Hold, Stutter y Unmute | Deseable | 3 | |
| T07 Grabar loops | Loop Recorder con overdub | Loop Record y pads | Deseable ⊕ | P | |
| T08 StemSwap | n/d | Sí | Descartada | — | Demasiado específico |
| T09 ShoutOut: voz por IA | n/d | Sí, desde 2026 Part 3 | Descartada | — | Ver §6 |

### 2.7 Biblioteca

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| B01 Importar carpetas | Sí | Sí, por carpeta o unidad | Imprescindible | 2 | |
| B02 Formatos | MP3, M4A/AAC, WAV, AIFF, FLAC y OGG; no WMA ni archivos con DRM | Audio, vídeo y karaoke | Imprescindible | 1 / 2 | Fase 1: MP3 y WAV. Fase 2: el resto de la lista de Traktor |
| B03 Metadatos y carátulas | Lectura y edición | Tag Editor | Imprescindible | 2 | MVP: leer. Escribir en el archivo original, después |
| B04 Búsqueda instantánea | Sí | Sí, con campos configurables | Imprescindible | 2 | |
| B05 Buscador unificado | Buscador de Beatport aparte | Local y catálogos en una lista | Imprescindible | 2 | Referencia: VirtualDJ. Ver §5 |
| B06 Playlists y carpetas | Sí | Listas y listas anidadas | Imprescindible | 2 | |
| B07 Listas inteligentes | Smartlists | Filter Folders | Deseable ⊕ | 3 | |
| B08 Análisis por lotes | Sí | Sí | Imprescindible | 2 | |
| B09 Detección de tonalidad | Sí | Sí | Deseable | 3 | |
| B10 Mezcla armónica | Open Key y musical | Auto Key Match y filtro de compatibles | Deseable | 3 | Mostrar también Camelot |
| B11 Historial | Sí | Sí | Deseable ⊕ | 2 | Barato si se registra desde el principio |
| B12 Lista de preparación | Preparation Playlist | Sidelist | Deseable ⊕ | 3 | |
| B13 Preescucha en el navegador | Preview Player | Reproductor en el panel File Info | Deseable ⊕ | 3 | |
| B14 Importar de otros programas | iTunes y versiones anteriores de Traktor | Listas de iTunes, Serato, Traktor y rekordbox | Deseable | 3 | Empezar por Traktor: es la colección que ya existe |
| B15 Relocalizar archivos y duplicados | Mantenimiento de colección | Filtro de duplicados | Deseable ⊕ | 3 | |
| B16 Exportar a USB para CDJ | n/d | OneLibrary | Descartada | — | Ver §6 |
| B17 Recomendaciones | n/d | GeniusDJ, AI Prompt y Remixes | Descartada | — | Ver §6 |
| B18 Copia en la nube | n/d | CloudDrive | Descartada | — | Basta con copia de seguridad local |
| B19 Copia de seguridad local | Carpeta Backup | n/d | Imprescindible ⊕ | 2 | Los cues son trabajo que no se debe perder |

### 2.8 Streaming

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| L01 Spotify (descartado el 30-12-2026) | n/d | Sí, exige Premium; sin stems ni caché offline | Deseable | 3 | Requisito de Valentino; la vía de acceso se decide aparte |
| L02 SoundCloud (descartado el 30-12-2026) | n/d | Sí, máximo 2 descargas simultáneas | Deseable | 3 | Requisito de Valentino |
| L03 Beatport | Sí, FLAC y hasta 1000 canciones offline según el plan | Sí, offline con plan Pro | Deseable ⊕ | P | |
| L04 TIDAL | n/d | Sí, exige DJ Extension | Deseable ⊕ | P | |
| L05 Deezer y Apple Music | n/d | Sí | Descartada | — | De momento; la capa de fuentes permite añadirlos |
| L06 Beatsource | Integración en retirada desde la 4.5.0 | n/d en catálogos alternativos | Descartada | — | El servicio se cierra |
| L07 Permisos por fuente | Con Beatport cargado se bloquean la grabación y la captura de loops | Sin stems ni offline en Spotify y Apple Music | Imprescindible ⊕ | 2 | La interfaz debe mostrar por qué algo está bloqueado |
| L08 Cues y rejilla en canciones de streaming | Sí, se recuerdan | Se analizan y se guardan en la base de datos | Deseable | 3 | Guardar por identificador de la fuente |

### 2.9 Controladoras y MIDI

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| K01 MIDI de entrada | Sí | Sí | Imprescindible | 1 | Play, cue y pitch en fase 1 |
| K02 MIDI learn | Learn | Key learn y cuentagotas sobre la interfaz | Imprescindible | 2 | |
| K03 LEDs y salida MIDI | Sí | Sí | Imprescindible | 2 | |
| K04 HID | Algunos dispositivos | Sí | Deseable ⊕ | 3 | Puede ser imprescindible según la controladora de Valentino |
| K05 Mapeos incluidos | Sí, varias marcas | La mayoría de controladoras | Imprescindible (la suya) | 2 | Un archivo declarativo por modelo |
| K06 Soft takeover | Sí (sv) | Modos Instant y Pickup, entre otros | Imprescindible ⊕ | 2 | Evita saltos de volumen y tempo |
| K07 Modificadores y shift | 8 modificadores por mapeo | Shift | Imprescindible ⊕ | 2 | |
| K08 Atajos de teclado | Mapeables | Mapeables, con perfiles de Serato y rekordbox | Deseable ⊕ | 2 | |
| K09 Pantallas y platos motorizados | Pantallas de S8, S5, D2, etc. | Platos motorizados | Descartada | — | Salvo que su controladora los tenga |
| K10 Lenguaje de scripts | n/d | VDJScript | Descartada | — | Bastan acciones con parámetros |
| K11 Mando remoto en móvil | n/d | VirtualDJ Remote | Deseable ⊕ | P | |
| K12 Luces DMX | n/d | OS2L | Descartada | — | |

### 2.10 Grabación y emisión

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| G01 Grabar la mezcla | Audio Recorder, interno o externo | Sí | Imprescindible | 2 | Bloqueada según la fuente (L07) |
| G02 Formatos | WAV (sv) | MP3, OGG, FLAC, WAV, M4A y Opus; también vídeo | Imprescindible | 2 | MVP: WAV o FLAC |
| G03 Partir archivos | Por tamaño o a mano | Al mover el crossfader | Deseable ⊕ | 3 | |
| G04 Lista de canciones de la sesión | Historial | Tracklist y archivo .cue | Deseable ⊕ | 3 | |
| G05 Emisión por Internet | Icecast | Icecast, Shoutcast, redes y podcast | Descartada | — | Se puede hacer con un programa externo |

### 2.11 Automix

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| A01 Mezcla automática de una lista | Cruise Mode | Automix, varios tipos | Deseable | 3 | Primera versión equivalente a Cruise |
| A02 Mezcla por beats | n/d | Según el tipo, y opción para fundidos | Deseable | 3 | Reutiliza el sync |
| A03 Puntos de entrada y salida | Cues Fade-In y Fade-Out | Puntos de automix en el POI Editor | Deseable | 3 | |
| A04 Editor de transiciones | n/d | Automix Editor | Descartada | — | Mucho trabajo para poco uso en directo |
| A05 Mezclar ahora | Bajando el fader de canal | Mix now | Deseable | 3 | |

### 2.12 Vídeo y karaoke

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| V01 Mezcla de vídeo | n/d | Dos fuentes, transiciones y FX | Descartada | — | Pendiente del «si se decide» del §3. Ver §6 |
| V02 Visuales reactivos | n/d | Shaders y loops generados por IA | Deseable | P | Alternativa ligera al vídeo completo |
| V03 Karaoke | n/d | Rotación de cantantes y pista automática | Descartada | — | Fuera del objetivo |
| V04 Letras en la waveform | n/d | Sí, desde 2026 | Descartada | — | Exige transcripción por IA |

### 2.13 Interfaz, táctil y sistema

| Función | Traktor Pro 4 | VirtualDJ | Prioridad | Fase | Nota |
|---|---|---|---|---|---|
| U01 Uso completo sin controladora | Con ratón y teclado | Sí | Imprescindible | 2 | |
| U02 Modo táctil | Sin mención en el manual | touchScreenMode y desplazamiento con dos dedos | Imprescindible | 1 / 2 | Oportunidad clara frente a Traktor |
| U03 Varios controles a la vez (multitáctil) | n/d | n/d | Imprescindible ⊕ | 2 | Mover dos faders a la vez es básico para mezclar |
| U04 Disposiciones de pantalla | 6 disposiciones y varios tamaños de deck | Starter, Essentials, Pro y Performance | Deseable | 3 | MVP: una pantalla adaptable |
| U05 Skins | n/d | Sí, con SDK | Descartada | — | |
| U06 Selección de audio y canales | Tarjeta y rutas de salida | Perfiles de audio | Imprescindible | 1 | |
| U07 Medidor de CPU y audio | Medidor de carga en la cabecera | n/d | Imprescindible ⊕ | 1 | Exigido por la regla de medir en cada hito |
| U08 Sandbox: ensayar sin que se oiga | n/d | Sí | Deseable ⊕ | P | Idea atractiva, compleja de hacer |
| U09 Event Scheduler | n/d | Sí | Descartada | — | Pensado para locales |
| U10 Hardware reducido y Android | n/d | Solo la app Remote en Android, según lo consultado | Deseable | P | El diseño lo tiene en cuenta desde la fase 0 |

---

## 3. Efectos de Traktor Pro 4, uno a uno

> **Hecho el 30-12-2026:** los 32 FX de deck y los 11 Macro FX, por decisión de Valentino, aunque
> abajo algunos figuren como descartados. Ver [efectos.md](efectos.md).

Fuente: capítulo 16 del manual oficial, contrastado con los nombres y mandos de los archivos de texto de la instalación local.
Todos tienen además **dry/wet**. En las variantes LFO de los filtros el mando es **D/RNG**, que combina mezcla y recorrido.

Todos los FX son segunda oleada, así que ninguno se marca como imprescindible salvo el filtro del mezclador (M06). El **lote** ordena el trabajo dentro de la fase 3.

### 3.1 FX de deck (31 documentados y uno más)

| Efecto | Qué hace | Parámetros principales | Prioridad | Lote |
|---|---|---|---|---|
| Delay | Eco sincronizado al tempo, con congelado | FILTER, FEEDB, RATE (1/32 a 4/4), FRZ, reparto estéreo | Deseable | 1 |
| Reverb | Reverberación de salas muy grandes | HP, LP, SIZE, FRZ | Deseable | 1 |
| Flanger | Flanger clásico, al tempo o libre | SPRD, FEEDB, RATE (1/16 a 16 compases), UP, FR.R | Deseable | 1 |
| Flanger Pulse | Flanger disparado por los picos de la música | SHAPE, FEEDB, AMNT, FB-, SPR | Descartada | — |
| Flanger Flux | Flanger de control manual, pensado para jog | FEEDB, PITCH, FB-, SPR | Descartada | — |
| Gater | Silencia a ritmo; puede añadir ruido | NOISE, SHAPE, RATE (1/4 a 1/32), MTE, STT | Deseable | 1 |
| Beatmasher 2 | Captura un compás y lo trocea o repite | GATE, ROT, LEN, WRP, REV | Deseable | 1 |
| Delay T3 | Variante del Delay con filtro bipolar | FILTER, FEEDB, RATE, FRZ, FR.R | Descartada | — |
| Filter LFO | Filtro ladder movido por un LFO | D/RNG, SHAPE, RES, RATE, UP, FR.R | Deseable | 2 |
| Filter Pulse | Filtro disparado por picos | SOFTEN, RES, AMT, P.SN, P.MD | Descartada | — |
| Filter | Paso alto y paso bajo, tipo ladder | HP, RES, LP, BRJ, DJM | Deseable | 2 |
| Filter:92 LFO | Como Filter LFO, modelo Xone:92 | D/RNG, SHAPE, RES, RATE, UP, FR.R | Descartada | — |
| Filter:92 Pulse | Como Filter Pulse, modelo Xone:92 | SOFTEN, RES, AMT, P.SN, P.MD | Descartada | — |
| Phaser | Phaser clásico, al tempo o libre | SPRD, FEEDB, RATE, UP, FR.R | Deseable | 1 |
| Phaser Pulse | Phaser disparado por picos | SHAPE, FEEDB, AMNT, 8PL, SPRD | Descartada | — |
| Phaser Flux | Phaser de control manual | FEEDB, PITCH, 8PL, SPR | Descartada | — |
| Reverse Grain | Captura un loop y lo reproduce al revés por granos | PITCH, GRAIN, SPEED, INV, FWD | Deseable | 3 |
| Turntable FX | Simula freno, balanceo y rebobinado de plato | BRK, AMNT, R.SPD, B.SPD, RCK, REW | Deseable | 2 |
| Iceverb | Reverb con filtro que autooscila | ICING, COLOR, SIZE, FRZ | Deseable | 3 |
| Reverb T3 | Reverb de Traktor 3 | LP, HP, SIZE, FRZ | Descartada | — |
| Ring Modulator | Modulación en anillo o de amplitud | AM-RM, RAW, PITCH (100 a 8371 Hz) | Deseable | 3 |
| Digital LoFi | Reduce bits y frecuencia de muestreo | BIT, SMTH, SRTE, SPREAD | Deseable | 2 |
| Mulholland Drive | Saturación doble con realimentación | TONE, FEEDB, DRIVE, FB- | Deseable | 3 |
| Transpose Stretch | Cambia tono y estira el tiempo por granos | STRCH, GRNSZ, KEY (−5 a +1 octavas), GRN, ST.2 | Deseable | 3 |
| BeatSlicer Buffer | Reordena trozos de 2 compases; 20 patrones en 5 estilos | BUZZ, STYLE, PAT, GO, 2 BAR | Deseable | 3 |
| Formant Filter | Imita vocales | SHARP, TALK, TYP | Descartada | — |
| Peak Filter | Realza una frecuencia, con limitador | PUMP, EDGE, FREQ, KILL | Descartada | — |
| Tape Delay | Eco de cinta con saturación | FILT, FBK, SPEED, FRZ, ACCL | Deseable | 2 |
| Ramp Delay | Eco que pasa gradualmente de una velocidad a otra | FILTER, DURATION, RATE, FRZ, FB+ | Deseable | 3 |
| Auto Bouncer | Repite trozos de 1 beat con 5 patrones | TRANS, BEND, PATTERN, X2, ALT | Descartada | — |
| Bouncer | Repite trozos de 1 beat con velocidad y tono variables | TRANS, FILTER, SPEED, AUT, X2 | Deseable | 3 |

La tabla tiene 31 filas. El efecto número 32 es **Filter:92**, la versión manual de los dos Filter:92: aparece en la instalación local (HP, RES, LP) pero no tiene apartado propio en el manual. Propuesta: descartada, porque es otro modelo del mismo filtro.

Motivo común de los descartes: son variantes de otro efecto de la tabla o tienen un uso muy concreto.

### 3.2 Macro FX (11, sin documentar en el manual)

Aparecen en la instalación local como efectos de un solo mando (DEPTH) más dry/wet, con el prefijo «¶». El manual de Traktor Pro 4 no los explica. No se ha comprobado si se pueden elegir en la 4.5.0. Las descripciones son de un usuario del foro DJ TechTools, no de Native Instruments.

| Efecto | Descripción del foro |
|---|---|
| WormHole | Filtro y flanger fuertes con delay |
| LaserSlicer | Beatmasher fuerte con flanger |
| GranuPhase | Delay en los beats 2 y 4 |
| Bass-o-Matic | Slicer de tresillos |
| PolarWind | Flanger fuerte, filtro ligero y reverb |
| EventHorizon | Filtro fuerte y eco |
| Zzzurp | Masher, flanger, crush y reverb |
| FlightTest | Eco fuerte y filtro resonante |
| Strrretch (Slow) | Sampler de loop |
| Strrretch (Fast) | Sampler de loop |
| DarkMatter | Crush fuerte, delay y compresión |

Propuesta: **no copiar los once**, pero sí la idea (deseable, lote 3): cadenas propias manejadas con un solo mando, muy adecuadas para táctil.

### 3.3 Mixer FX (un mando por canal)

El filtro está siempre disponible y se preseleccionan 4 más de 8. El manual da los nombres; las descripciones son del mismo foro y de la época de Traktor Pro 3.

| Efecto | Descripción | Prioridad | Lote |
|---|---|---|---|
| Filter | Paso bajo a la izquierda, paso alto a la derecha (manual) | Imprescindible | Fase 2 |
| Reverb | Reverb (sv) | Deseable | 1 |
| Dual Delay | Delay de 1/2 con filtro | Deseable | 1 |
| Noise | Ruido blanco con filtro | Deseable | 1 |
| Time Gater | Puerta sincronizada con filtro | Deseable | 1 |
| Flanger | Flanger de 4 beats con filtro | Deseable | 2 |
| Barber Pole | Tono Shepard suave | Descartada | — |
| Dotted Delay | Delay marcado, en staccato | Deseable | 2 |
| Modern Krush | Reducción de bits con filtro; el foro lo llama «Crush» | Deseable | 2 |

El manual se contradice: en el capítulo de uso enumera estos 8 y en Preferencias habla de 7, con «Shepard» en lugar de los dos últimos.

### 3.4 Discrepancias detectadas

- **Tape Delay**: el manual describe un filtro paso alto; la pantalla de la instalación local lo rotula LPF.
- **Formant Filter**: la instalación local muestra un mando SIZE que el manual no menciona.

---

## 4. Efectos de VirtualDJ, uno a uno

**Qué está verificado y qué no**

- **Nombres**: lista oficial de efectos nativos, copia archivada del 2026-06-13. La página actual sale vacía por un error de la web.
- **Parámetros**: publicación de un usuario en el foro oficial (diciembre de 2025), sacada de capturas de pantalla. No es documentación oficial. «—» indica que no figura en ella.
- **Qué hace**: el manual oficial no lo describe. Toda la columna es **(sv)**, deducida del nombre y los parámetros, salvo las filas marcadas con †, que tienen respaldo en documentación oficial.
- VirtualDJ anuncia «más de 122 efectos» desde la versión 2026. La lista oficial de audio tiene 66, y el resto no se ha podido identificar.

### 4.1 Efectos de audio (66)

| Efecto | Qué hace | Parámetros | Prioridad | Lote |
|---|---|---|---|---|
| Ableton Link † | Sincroniza el tempo con otras aplicaciones | — | Deseable | P (S09) |
| Backspin † | Efecto de salida: rebobinado de plato que detiene el deck | Strength, Length | Deseable | 2 |
| Beat Brake | Frenadas rítmicas según un patrón | Strength, Pattern, Bars, HPF | Descartada | — |
| Beat Grid | Corta el sonido según un patrón de pasos | — | Deseable | 3 |
| BrakeStart † | Efecto de salida: freno de plato | Length, Restart Phase | Deseable | 2 |
| Choppa | Cortes rítmicos | Strength, Invert, Length | Descartada | — |
| Cut | Puerta rítmica | Strength, Length, Duty, Swing | Deseable | 1 (Gater) |
| Cyclone | Modulación giratoria con retardo | Strength, Length, Delay | Descartada | — |
| Delay | Retardo simple | — | Deseable | 1 |
| Distortion | Distorsión con reducción de bits | Strength, Downsamp, Bitdepth | Deseable | 2 (LoFi) |
| Down Echo | Eco que baja de tono | Strength, Length, Feedback, Freeze, Reverse | Deseable | 3 |
| Ducking Echo | Eco que se aparta cuando suena la canción | Feedback, Length, Color, Reverb | Deseable | 3 |
| Dump † | Suena al revés y retoma donde iría la canción | — | Deseable | D08 |
| EQ10 | Ecualizador de 10 bandas | 31 Hz a 16 kHz, perfiles | Descartada | — |
| Echo | Eco sincronizado | Strength, Length, Feedback, Filter, Lowpass, Highpass, Reverse, Freeze | Deseable | 1 |
| Echo Out | Corta la canción y deja la cola del eco | Feedback, Length, Color, Reverb | Deseable | 1 |
| Enigma Jet | Barrido continuo tipo flanger | Strength, Speed | Descartada | — |
| FDR Filter | Filtro de la familia FDR | Strength, Type | Descartada | — |
| FDR Pitch | Cambio de tono | Strength, Type, Scale | Descartada | — |
| FDR Ring | Modulación en anillo | Strength, Freq, Mode | Deseable | 3 (Ring) |
| FDR Roll | Repetición tipo roll | Strength, HPF, Quantize | Descartada | — |
| FDR Tone | Añade un tono musical | Strength, Key, Type, Octave, Scale | Descartada | — |
| Filter † | Paso bajo y paso alto en un mando | Position, Resonance | Imprescindible | Fase 2 (M06) |
| Filter HP | Solo paso alto | Position, Resonance | Descartada | — |
| Filter LP | Solo paso bajo | Position, Resonance | Descartada | — |
| Flanger | Flanger clásico | Strength, Speed, Feedback, LFO Amp, Tone, Phase | Deseable | 1 |
| Flippin Double | Alterna rápido entre dos copias de la canción | Video | Descartada | — |
| Helix | Barrido en espiral | Strength, Length, Time, Speed, Low Cut, High Cut | Descartada | — |
| Hold Echo | Captura y mantiene un eco | Strength, Length, High Pass | Deseable | 1 (congelado) |
| LFO Filter | Filtro movido por LFO | Strength, Length, Resonance, LFO Amp, Tone, Phase | Deseable | 2 |
| Loop Out † | Efecto de salida: loop que acaba deteniendo el deck | Length, Count, Mode, Mode Para, Stop, Slip | Deseable | 2 |
| Loop Roll | Repite un fragmento y retoma la canción | Strength, Length, Duty, Swing, cortes de graves y agudos | Deseable | 1 (C08) |
| Low Cut Echo | Eco sin graves | Strength, Length, Feedback, Swing, Reverse, Freeze | Descartada | — |
| MT Delay | Retardo multitap | Strength, Length, Trailing Stop | Deseable | 3 |
| Matrix | Patrones rítmicos | Strength, Length, Duration, Quantized, 3/4 End | Descartada | — |
| MergeFX | Combina varios efectos en un gesto | Strength, Slot, Cancel, LED | Deseable | 3 (macros) |
| Mobius | Tono Shepard: subida o bajada que no termina | Strength, Length, Echo, Saw, Reverse | Descartada | — |
| Mobius Saw | Mobius con onda de sierra | Strength, Length, Echo, Reverse | Descartada | — |
| Mobius Tri | Mobius con onda triangular | Strength, Length, Echo, Reverse | Descartada | — |
| Mute | Silencia el deck | Strength, Invert | Descartada | — |
| Noise | Añade ruido filtrado | Position, Wet/Dry | Deseable | 1 |
| Pan | Mueve el sonido entre izquierda y derecha | Strength, Length, LFO Amp, LFO, cortes | Deseable | 3 |
| Phaser | Phaser clásico | Strength, Speed, Feedback, Stage, Tone, Phase | Deseable | 1 |
| Ping Pong | Eco que alterna entre canales | Strength, Length, Feedback, Filter, Reverse, Freeze | Deseable | 2 |
| Pitch | Cambia el tono | Strength, Pitch, cortes | Deseable | 2 |
| Pitch Down | Bajada de tono progresiva | Strength, Length, Tail, Quantize | Descartada | — |
| Pitch Echo | Eco con cambio de tono | Strength, Length, Pitch, Feedback, Reverse, Freeze | Deseable | 3 |
| Pumper | Bombeo tipo sidechain | Strength, Length, Offset, Depth, Quantize | Deseable | 3 |
| Recycler | Repeticiones con resonancia | Strength, Length, Resonance | Descartada | — |
| Rev Delay | Retardo al revés | Strength, Length, Swing, LR Ratio, cortes | Descartada | — |
| Reverb | Reverberación | Strength, Decay, Room Size, Brightness, cortes | Deseable | 1 |
| Rider | Patrón melódico sobre una escala | Strength, Length, Pattern, Quantize | Descartada | — |
| Riser | Subida de tensión | Strength, Length, Speed, Quantize | Deseable | 3 |
| Scale Down | Bajada por notas de una escala | Strength, Length, Scale, Quantize | Descartada | — |
| Scratch DNA † | Ejecuta un scratch programado | Select, Editor, Over, Quantized | Descartada | — |
| Slicer † | Trocea la canción en 8 pasos | Step Size, Length, Slice, Lock | Deseable | P (C10) |
| Slip Roll | Roll con slip | Strength, Length, Duty, Swing, cortes | Descartada | — |
| Spiral | Eco cuyo tono va cambiando | Strength, Length, Feedback, Pitch, cortes | Deseable | 2 |
| Stems † | Volumen de cada stem | Vocals, Kick, Instru, Bass, HiHat | Deseable | T03 |
| Stretch | Estira el tiempo | Position, Length | Descartada | — |
| Stutter Out | Salida con tartamudeo | Strength, Pattern, Bars, Quantize | Descartada | — |
| Sweep | Barrido de filtro o ruido | — | Descartada | — |
| Up Echo | Eco que sube de tono | Strength, Length, Feedback, Reverse, Freeze | Deseable | 3 |
| VinylBrake | Freno de vinilo con eco opcional | Strength, Length, Echo, Repeat, BPF | Deseable | 2 (freno) |
| Vocals | Realza o quita la voz | — | Descartada | — |
| Wahwah | Wah-wah | Strength, Speed, Frequency, Width, Lock, Shape | Descartada | — |

### 4.2 Selecciones de un solo mando

- **ColorFX** (mando de filtro): Cut, Distortion, Echo, Flanger, Filter, Noise, Loop Roll, Pitch, Reverb y Spiral. El registro de cambios añade Echo Out en enero de 2026.
- **Mix FX** (crossfader): Filter, Echo, Reverb, Loop Roll, Noise y Echo Out.

Ambas listas coinciden casi por completo con el lote 1 propuesto.

### 4.3 Efectos de vídeo

Todos **descartados** mientras lo esté V01.

- **Transformaciones**: Blur, Blur Black Bars, Boom, Boom Auto, Colorize, Negative, Shake, Spectral, Strobe.
- **Superposiciones**: Karaoke, Lyrics, Screen Grab, Text, Title.
- **Fuentes**: Camera, Cover, Lottery, Slideshow, Visuals.
- **Transiciones**: Additive, Blinds, Cloud Dissolve, Color Swap, Cube, Doors, Drain, Drain Light, Droplets, Extreme Cut, Fade, Fixed Grid, Flat Cube, Flip, Flip 3D, Glass, Grid, LumaKey, None, Pixelate, Satellite, Satellite Boom, Scrolling Slice, Sequences, Shatter, Slide, Splodge, Strobo, Vertical Slide, Warp, Warp Speed, Window, Window Double, Wipe, Zoom.
- **Otros**: Freestyler, Network Control.

### 4.4 Lote 1 propuesto para VYNL

Diez efectos que cubren los siete citados en el §3 del brief y añaden tres:

1. Echo/Delay
2. Reverb
3. Flanger
4. Phaser
5. Gate
6. Beatmasher
7. Freeze, como botón de Echo y Reverb y no como efecto aparte
8. Echo Out (añadido)
9. Loop Roll (añadido)
10. Noise (añadido)

Se programan desde cero, con nombres propios cuando el original sea una marca de cada programa.

---

## 5. Qué falta en el §3 del brief

### Conviene añadir al MVP (fase 1 o 2)

| Función | Motivo |
|---|---|
| Edición del beatgrid (S04) | El sync, los loops y los FX dependen de la rejilla, y la detección automática falla a veces |
| Quantize básico (S07) | El §3 lo deja en la segunda oleada, pero un auto-loop o un hot cue sin ajuste al beat queda fuera de tiempo |
| Pitch bend (D05) | Es la forma de corregir la fase a mano |
| Limitador, medidores y ganancia automática (M11, M12, M03) | Evitan la distorsión y los saltos de volumen |
| Soft takeover y shift (K06, K07) | Sin ellos una controladora produce saltos y se queda corta de botones |
| Protección del deck que suena (D17) | Un toque accidental puede cortar la música |
| Multitáctil real (U03) | La UI táctil no sirve para mezclar si solo reconoce un dedo |
| Permisos por fuente (L07) | Grabación, stems y offline cambian según el servicio |
| Copia de seguridad de la biblioteca (B19) | Protege cues, rejillas y listas |
| Kills de EQ e indicador de fase (M05, D14) | Coste bajo y uso constante |
| Medidor de CPU y cortes de audio (U07) | Lo exige la regla de medir en cada hito |

### Conviene añadir a la segunda oleada

Beatgrid flexible, FX post-fader, loops guardados, listas inteligentes, historial, lista de preparación, preescucha, relocalizar archivos, HID, salida partida mono, micrófono y archivos .stem.mp4.

### Dos puntos del brief por aclarar

1. **Buscador unificado**: el §3 lo pone en el MVP «con fuentes de streaming disponibles», pero el §6 deja Spotify y SoundCloud para la fase 3. Propuesta: en la fase 2, el buscador y la capa de fuentes solo con la biblioteca local; en la fase 3 se conectan los servicios.
2. **Beatjump**: está en la segunda oleada. Con beatgrid y quantize ya hechos cuesta poco y podría adelantarse a la fase 2.

---

## 6. Propuestas de descarte

| Función | Motivo | Qué haría cambiar de opinión |
|---|---|---|
| Timecode/DVS | Decodificación compleja y hardware adicional; el brief habla de controladora y táctil | Que Valentino use platos |
| Mezcla de vídeo | Carga alta de GPU, choca con el hardware reducido y Traktor no la documenta | Que quiera pinchar vídeo; V02 queda como opción ligera |
| Karaoke y letras | Fuera del objetivo | Uso en eventos con karaoke |
| Plugins VST | Un plugin ajeno puede bloquear el audio y no es portable a Android | Que necesite un plugin concreto |
| Exportar a USB para CDJ | Formato de otro fabricante | Que pinche en cabinas con CDJ |
| Emisión por Internet | La cubre un programa externo | Emisiones frecuentes |
| Funciones de IA generativa | Dependen de servicios externos y no son esenciales para mezclar | — |
| Lenguaje de scripts, skins, DMX y Event Scheduler | Mucho mantenimiento para un solo usuario | Publicar la app |
| StemSwap, Scratch DNA y editor de automix | Uso muy concreto y coste alto | — |
| FX redundantes | Variantes de efectos ya incluidos | Que eche en falta alguno que use hoy |

---

## 7. Preguntas para Valentino

1. ¿Qué efectos de Traktor y VirtualDJ usas de verdad? Con cinco o seis nombres se puede reordenar el lote 1.
2. ¿Usas vídeo, timecode, karaoke, CDJ con USB o emisión? Si no, se confirman los descartes.
3. ¿Usas stems en directo o te basta con prepararlos antes?
4. ¿Dónde está instalado VirtualDJ? No aparece en este PC, y haría falta para comprobar sus efectos.
5. ¿Qué controladora tienes? Decide si HID es imprescindible (K04).

---

## 8. Fuentes

Consultadas el 2026-12-30.

### Traktor

- [Manual de Traktor Pro 4 en PDF, julio de 2024](https://native-instruments.com/fileadmin/ni_media/downloads/manuals/traktor/Traktor-Pro-4-Manual-English-170724.pdf): fuente principal de las columnas de Traktor.
- [Manual en línea: referencia de efectos](https://docs.native-instruments.com/online-guides/traktor-pro-manual/en/effect-reference)
- [Registro de cambios oficial de Traktor Pro 4](https://community.native-instruments.com/discussion/43/official-update-status-traktor-pro-4)
- Instalación local de Traktor Pro 4.5.0, solo lectura: archivos de texto de pantallas en `Resources64\qml`.
- [Foro DJ TechTools: descripción de Mixer FX y Macro FX](https://forum.djtechtools.com/t/describing-the-basic-effects-that-form-pio-colorfx-tp3-mixerfx-and-tp2-macrofx/78178) (no oficial)

### VirtualDJ

- [Manual oficial](https://virtualdj.com/manuals/virtualdj/), en especial:
  - [Controles básicos del deck](https://virtualdj.com/manuals/virtualdj/interface/decks/deckbasics.html), [loops](https://virtualdj.com/manuals/virtualdj/interface/decks/decksadvanced/loops.html), [pads](https://virtualdj.com/manuals/virtualdj/interface/decks/decksadvanced/pads.html) y [efectos](https://virtualdj.com/manuals/virtualdj/interface/decks/decksadvanced/effects.html)
  - [Mezclador](https://virtualdj.com/manuals/virtualdj/interface/mixer/audio.html), [máster](https://virtualdj.com/manuals/virtualdj/interface/mixer/master.html) y [vídeo](https://virtualdj.com/manuals/virtualdj/interface/mixer/video.html)
  - [Stems 2.0](https://virtualdj.com/manuals/virtualdj/interface/stems2.html), [sampler](https://virtualdj.com/manuals/virtualdj/interface/browser/sideview/sampler.html) y [automix](https://virtualdj.com/manuals/virtualdj/interface/browser/sideview/automix.html)
  - [Catálogos de streaming](https://virtualdj.com/manuals/virtualdj/interface/database/onlinemusic/altcatalogs.html), [playlists](https://virtualdj.com/manuals/virtualdj/interface/database/playlists.html) y [OneLibrary](https://virtualdj.com/manuals/virtualdj/interface/database/cdjexport.html)
  - [Controladoras](https://virtualdj.com/manuals/virtualdj/settings/controllers.html), [timecode](https://virtualdj.com/manuals/virtualdj/settings/audiosetup/timecode.html), [grabación](https://virtualdj.com/manuals/virtualdj/settings/record.html) y [BPM Editor](https://virtualdj.com/manuals/virtualdj/editors/bpmeditor.html)
  - [Lista de opciones](https://virtualdj.com/manuals/virtualdj/appendix/optionslist.html) y [verbos de VDJScript](https://virtualdj.com/manuals/virtualdj/appendix/vdjscriptverbs.html)
- [Lista de efectos nativos, copia archivada del 2026-06-13](https://web.archive.org/web/20260613221555/https://virtualdj.com/manuals/virtualdj/appendix/nativeeffects.html)
- [Registro de cambios](https://virtualdj.com/products/virtualdj/changelog.html) y [anuncio de VirtualDJ 2026](https://virtualdj.com/forums/266309/General_Discussion/%5BNEWS%5D_VirtualDJ_2026.html)
- [Manual de la DDJ-RZX: efectos de salida](https://virtualdj.com/manuals/hardware/pioneer/ddjrzx/layout/effects.html)
- [Foro oficial: parámetros de los FX de 2026](https://virtualdj.com/forums/266455/VirtualDJ_Technical_Support/VDJ_2026_FX_%2B_parameters_%28database%29.html) (aportación de un usuario)
