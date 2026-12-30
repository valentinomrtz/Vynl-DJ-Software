# VYNL

Aplicación de DJ propia para controladora y pantalla táctil, pensada para poder
funcionar también en hardware reducido o Android.

**Estado: fase 1 en curso.** Un deck carga MP3, WAV, FLAC y otros formatos, con play,
cue, tempo, forma de onda, salida máster y preescucha en auriculares. Falta el control
desde la Traktor S2 MK3.

- [Brief del proyecto](brief-claude-code-app-dj.md)
- [Requisitos confirmados](docs/decisiones/0001-requisitos-confirmados.md)
- [Decisión de stack](docs/decisiones/0002-stack.md)
- [Funcionalidades: Traktor y VirtualDJ](docs/funcionalidades.md)
- [Comparativa de stack](docs/comparativa-stack.md)
- [Arquitectura propuesta](docs/arquitectura.md)
- [Fuentes de streaming](docs/fuentes-streaming.md)
- [Sistema visual](DESIGN.md) y [prototipo de la pantalla principal](docs/diseno/prototipo.html) (pendiente de validar)
- [Mediciones de rendimiento](docs/rendimiento.md)

| Carpeta | Contenido |
|---|---|
| `engine/` | Motor de audio |
| `ui/` | Interfaz |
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

`compilar.bat` también pasa las pruebas del motor. La barra espaciadora hace play/pausa.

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
