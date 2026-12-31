# Rendimiento: mediciones

Registro de latencia y CPU por hito (brief §8 y §9.4). Cada entrada indica equipo, método y límites.

## 2026-12-31 · Motor con todo encendido

Mismo equipo (i7-1165G7), con VYNL abierto y otros programas: los máximos incluyen esas interrupciones.
Cada deck lleva tempo +5 %, tono bloqueado y cambiado, EQ, filtro, stems y los seis efectos; más el limitador.

| Decks | Bloque | p50 | p99 | Carga media de un núcleo |
|---|---|---|---|---|
| 1 | 128 | 281 µs | 524 µs | 10,8 % |
| 2 | 128 | 589 µs | 1052 µs | 22,2 % |
| 4 | 128 | 1162 µs | 1947 µs | 43,9 % |

Sin nada de eso, dos decks: 1,8 %.

**Para el equipo reducido:** el motor usa un solo núcleo. Un procesador unas cinco veces más lento por núcleo ya
no llegaría en este caso extremo. Antes de elegir placa hay que repetir `vynl_bench` en ella. Quedan por hacer:
compilar en Linux ARM, medir el dibujo de la onda y, si hace falta, repartir los decks entre núcleos.

## 2026-12-30 · Fase 1 · Primer deck

Mismo equipo que la medición de fase 0, con compilación Release.

**Motor solo** (`vynl_bench`, 60 s de audio por caso, 4 salidas, tempo +5 %, sin EQ ni key lock):

| Decks | Bloque | Presupuesto | p50 | p99 | Máximo | Carga media |
|---|---|---|---|---|---|---|
| 1 | 128 | 2667 µs | 5,8 µs | 10,8 µs | 42 µs | 0,23 % |
| 2 | 128 | 2667 µs | 9,7 µs | 15,8 µs | 43 µs | 0,37 % |
| 4 | 64 | 1333 µs | 8,6 µs | 13,1 µs | 55 µs | 0,66 % |
| 4 | 128 | 2667 µs | 17,3 µs | 29,4 µs | 85 µs | 0,67 % |

**Aplicación** (1 deck, Realtek en modo compartido, 480 muestras):

| Medida | Valor |
|---|---|
| Proceso completo reproduciendo | 24 % de un núcleo |
| Proceso completo en reposo | 2,7 % de un núcleo |
| Memoria | 188 MB con un WAV de 1 min; 236 MB con un MP3 de 3:53 |
| Ventana visible | 0,7 s |
| Ejecutable | 6,9 MB |

- **El coste está en dibujar, no en el audio.** La forma de onda se redibuja entera por
  software en cada fotograma, a 2x de escala. Hay que pasarla a GPU antes del hardware reducido.
- **La salida de audio tarda unos segundos más que la ventana en abrirse.** JUCE tarda 3,4 s
  en sondear los formatos de esta Realtek; durante ese rato la ventana no responde.
- **JUCE anuncia 6 canales en esta tarjeta, que tiene 2.** Windows mezclaría los sobrantes y
  la preescucha se oiría en el máster. La aplicación se limita a los canales reales.

**Sin medir:** la S2 MK3, ASIO, 30 minutos sin cortes, fotogramas por segundo y Linux.
Las tres pruebas de validación del stack siguen pendientes.

**Por comprobar:** si los MP3 de tasa variable sin cabecera Xing cargan con la duración exacta
(sospecha de la revisión de código, sin reproducir).

## 2026-12-30 · Fase 0 · WASAPI con la tarjeta integrada

**Resultado:** con la Realtek integrada, el objetivo de menos de 10 ms de buffer **no se cumple en modo compartido** y el modo exclusivo por eventos **no es fiable**. Exclusivo por sondeo sí fue estable con 512 frames (10,7 ms), el tamaño más pequeño probado. Esto no dice nada de la tarjeta de una controladora, que es la medida que importa y sigue pendiente.

### Equipo

| | |
|---|---|
| CPU / RAM | Intel i7-1165G7, 16 GB |
| Sistema | Windows 11 Home, compilación 26300 |
| Salida | «Altavoces (Realtek(R) Audio)», predeterminada; driver 6.0.9231.1 (31-08-2021); mezcla a 48 kHz, 2 canales |
| Energía | Portátil enchufado, batería al 29 %, plan «ASUS Recommended» |
| Carga | **No era un sistema en reposo**: había otros agentes trabajando. Lecturas sueltas de CPU entre 25 % y 100 % |

### Método

- Programa C++ mínimo y desechable, compilado con MSVC (`/O2`) de las Build Tools 18, fuera del repo. Sin JUCE ni otra librería: mide WASAPI, no un stack.
- Emite solo silencio (`AUDCLNT_BUFFERFLAGS_SILENT`). No cambia el dispositivo ni los ajustes. Antes de abrir en exclusivo comprueba que no haya otra aplicación sonando.
- Hilo con MMCSS «Pro Audio» y prioridad crítica. Cada configuración dura 8 s y se descartan los 20 primeros intervalos.
- El jitter es el tiempo entre despertares consecutivos del hilo, medido con `QueryPerformanceCounter`.

### Límites que declara el dispositivo

| Modo | Dato | Valor |
|---|---|---|
| Compartido | Periodo por defecto | 480 frames, 10 ms |
| Compartido (`IAudioClient3`) | Periodo mínimo / máximo | 480 / 480 frames: **no admite menos de 10 ms** |
| Exclusivo | Periodo mínimo | 3 ms |
| Exclusivo | Formatos aceptados | 24 bits en 32, a 48 y 44,1 kHz |

### Buffer real y jitter

**Compartido, por eventos** (dos ejecuciones, 781 intervalos cada una)

| Periodo | Buffer real | p50 | p99 | Máximo | Intervalos de más de 1,5 periodos |
|---|---|---|---|---|---|
| 10 ms | 1056 frames, 22 ms | 9,995-10,106 ms | 11,25-11,45 ms | 12,06 ms | 0 |

El relleno nunca bajó de 576 frames (12 ms): estable, pero con mucha cola.

**Exclusivo, por eventos** (48 kHz, primera ejecución)

| Pedido | Buffer real | Media | p50 | p99 | Máximo | Intervalos de más de 1,5 periodos |
|---|---|---|---|---|---|---|
| 3 ms | 144 frames, 3 ms | 2,98 ms | 0,35 ms | 37,6 ms | 76,1 ms | 407 de 2680 |
| 5 ms | 240 frames, 5 ms | 5,04 ms | 4,01 ms | 39,4 ms | 75,9 ms | 306 de 1600 |
| 10 ms | 480 frames, 10 ms | 10,07 ms | 6,28 ms | 54,6 ms | 75,3 ms | 183 de 786 |

A 44,1 kHz el comportamiento fue el mismo (máximos de 78-81 ms). En tres ejecuciones más a 48 kHz los máximos quedaron entre 47 y 82 ms.

La media cuadra con el periodo, pero los avisos llegan **en ráfagas con huecos de decenas de ms**. Con un buffer de 3-10 ms, un hueco así debería oírse como corte.

**Exclusivo, por sondeo cada ~1,7 ms** (sin eventos)

| Pedido | Buffer real | Relleno mínimo | Consumo máximo entre sondeos | Vaciados |
|---|---|---|---|---|
| 6 ms | 512 frames, 10,7 ms | 320 frames, 6,7 ms | 4,0 ms | 0 |
| 10 ms | 512 frames, 10,7 ms | 320 frames, 6,7 ms | 4,0 ms | 0 |
| 20 ms | 1024 frames, 21,3 ms | 832 frames, 17,3 ms | 4,0 ms | 0 |

**Control sin audio:** temporizador de 3 ms en el mismo tipo de hilo. p99 de 3,36-3,42 ms y máximo de 4,53 ms en tres ejecuciones.

### Lectura

- Los huecos del modo por eventos no parecen del planificador de Windows (el control sale limpio) ni de que el dispositivo se pare (por sondeo consume de forma regular). La hipótesis más probable es la **notificación de eventos de este driver Realtek de 2021**. No está demostrado: no se ha probado otro driver ni otra tarjeta.
- JUCE, cpal y miniaudio usan WASAPI por eventos ([JUCE](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/native/juce_WASAPI_windows.cpp), [cpal](https://github.com/RustAudio/cpal/blob/master/src/host/wasapi/device.rs), [miniaudio](https://github.com/mackron/miniaudio/blob/master/miniaudio.h)). Donde ofrecen modo exclusivo (JUCE y miniaudio), cabe esperar el mismo problema aquí. **El hallazgo no favorece a ningún stack.**
- Microsoft documenta que los buffers de menos de 10 ms dependen del driver y que su driver HDAudio genérico admite de 128 a 480 muestras ([Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio)). Cambiar el driver es un ajuste del sistema y no se ha hecho.

### Qué NO mide

- Latencia acústica de ida y vuelta, ni la que va del toque o el jog hasta el sonido.
- Latencia del conversor, del driver o del hardware después del buffer.
- **ASIO**, ni con el driver Realtek ni con los de Traktor (sin hardware conectado).
- Salida máster + auriculares, ni varias tarjetas a la vez.
- Cortes audibles: al emitir silencio solo se deducen por los tiempos.
- CPU del motor, que aún no existe, ni comparación entre JUCE, Rust y Flutter.
- Estabilidad a largo plazo: son tramos de 8 s, no una sesión de una hora.
- Raspberry Pi o Android.

Un fallo detectado durante la prueba: el programa de diagnóstico calculaba mal la desviación entre la posición del dispositivo y el reloj. Esa métrica se ha descartado y no aparece aquí.

### Pendiente para la fase 1

1. Repetir con la tarjeta de la controladora, por ASIO y por WASAPI, a 64, 128 y 256 frames.
2. Repetir con el equipo en reposo y durante al menos 30 minutos, contando cortes.
3. Medir ida y vuelta con un cable de la salida a la entrada.
4. Medir el tiempo de callback (p50, p99, máximo) con 2 y 4 decks y key lock.

## Dos decks con la interfaz nueva (2026-12-30)

i7-1165G7 con Iris Xe, pantalla 2880 × 1800 a 90 Hz, los dos decks sonando. Proceso completo:

| Dibujo | CPU, en % de un núcleo |
|---|---|
| GPU, onda redibujada en cada fotograma | 71-72 |
| **GPU, onda guardada por tramos** | **14** |
| Software, onda guardada por tramos | 25 |

Para probar sin GPU: `gpu` a `0` en `VYNL.settings`. Motor de audio, con mezclador incluido y
bloques de 128: 1,6 % del tiempo disponible con dos decks y 4 % con cuatro.

Desde que la onda se dibuja en tres capas que siguen al EQ, la aplicación gasta un 20 % con GPU.
