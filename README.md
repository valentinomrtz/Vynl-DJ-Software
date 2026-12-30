# VYNL

Aplicación de DJ propia para controladora y pantalla táctil, pensada para poder
funcionar también en hardware reducido o Android.

**Estado: fase 2 en curso.** Dos decks con play, cue, tempo, sync, bucles y hot cues;
mezclador con ganancia, EQ de tres bandas, filtro, faders y crossfader; salida máster y
preescucha en auriculares. BPM, rejilla, tono y hot cues salen de Traktor. El panel de música
lee la colección de Traktor y compara con ella las listas de Spotify y SoundCloud. Falta
el control desde la Traktor S2 MK3.

- [Brief del proyecto](brief-claude-code-app-dj.md)
- [Requisitos confirmados](docs/decisiones/0001-requisitos-confirmados.md)
- [Decisión de stack](docs/decisiones/0002-stack.md)
- [Funcionalidades: Traktor y VirtualDJ](docs/funcionalidades.md)
- [Comparativa de stack](docs/comparativa-stack.md)
- [Arquitectura propuesta](docs/arquitectura.md)
- [Fuentes de streaming](docs/fuentes-streaming.md)
- [Sistema visual](DESIGN.md) y [prototipo de la pantalla principal](docs/diseno/prototipo.html) (pendiente de validar)
- [Tiempos de Traktor en VYNL](docs/rejilla.md)
- [Mediciones de rendimiento](docs/rendimiento.md)

| Carpeta | Contenido |
|---|---|
| `engine/` | Motor de audio |
| `core/` | Lógica sin interfaz: emparejar canciones |
| `ui/` | Interfaz y conexión con los servicios |
| `mappings/` | Mapeos de controladoras |
| `docs/` | Investigación, decisiones y mediciones |
| `tools/` | Utilidades de desarrollo |

## Compilar y ejecutar

### Windows

Requisitos: Visual Studio Build Tools con C++ y Git. CMake y Ninja vienen incluidos con
las Build Tools. La primera compilación descarga JUCE, hidapi y Catch2.

```powershell
.\compilar.bat
.\build\Release\ui\vynl_app_artefacts\Release\VYNL.exe
```

`compilar.bat` también pasa las pruebas del motor. La barra espaciadora hace play/pausa en el deck A.

Doble clic en un control lo devuelve a su sitio, la rueda sobre la onda amplía y el botón
derecho sobre un hot cue lo borra.

### Conectar Spotify

Solo se leen listas: se carga siempre tu archivo local equivalente
([por qué](docs/fuentes-streaming.md)).

1. Con una cuenta Premium, crea una app en el [panel de Spotify](https://developer.spotify.com/dashboard).
2. Registra la dirección de retorno `http://127.0.0.1:8000/callback`.
3. Pega el Client ID en la pestaña Spotify de VYNL y pulsa Conectar.

El permiso se guarda cifrado con tu usuario de Windows y se borra al desconectar.

### Linux

Previsto para el equipo «todo en uno», **todavía sin probar**.

### Auriculares

Con una tarjeta de 4 canales, el máster sale por 1-2 y los auriculares por 3-4. Con una
tarjeta estéreo, «Dividir» manda el máster a la izquierda y la preescucha a la derecha.

### Protocolo de la S2 MK3

Con Traktor cerrado y la controladora conectada, muestra qué cambia al tocar cada control.
Solo lee:

```powershell
.\build\Release\tools\vynl_hid_monitor.exe 60
```
