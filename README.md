<img src="ui/images/icono.png" width="96" alt="">

# VYNL

Aplicación de DJ propia para controladora y pantalla táctil, pensada para poder
funcionar también en hardware reducido o Android.

![VYNL con dos canciones cargadas](docs/diseno/capturas/16-onda-por-banda.png)

**Estado: fase 2 en curso.** Dos decks con tempo, sync, bloqueo y cambio de tono, bucles de 1/32 a 32
golpes, loop roll, slip, scratch, marcha atrás y hot cues; mezclador con EQ de tres bandas, filtro y
volumen igualado; efectos, grabación, historial y salida de auriculares. BPM, rejilla, tono y hot cues
salen de Traktor, y la rejilla se puede corregir. Funciona con la Hercules DJ Control MP3 e2.
Separa stems (batería, bajo, melodía y voz) sin conexión. En español e inglés, con cuatro distribuciones de pantalla. Falta la Traktor S2 MK3.

- [Brief del proyecto](brief-claude-code-app-dj.md)
- [Requisitos confirmados](docs/decisiones/0001-requisitos-confirmados.md)
- [Decisión de stack](docs/decisiones/0002-stack.md)
- [Funcionalidades: Traktor y VirtualDJ](docs/funcionalidades.md)
- [Comparativa de stack](docs/comparativa-stack.md)
- [Arquitectura propuesta](docs/arquitectura.md)
- [Tocar en directo](docs/directo.md)
- [Controladoras](docs/controladoras.md), [efectos](docs/efectos.md) y [stems](docs/stems.md)
- [Fuentes de streaming](docs/fuentes-streaming.md) (investigación; la app no se conecta a ninguna)
- [Sistema visual](DESIGN.md) y [prototipo de la pantalla principal](docs/diseno/prototipo.html) (pendiente de validar)
- [Tiempos de Traktor en VYNL](docs/rejilla.md)
- [Mediciones de rendimiento](docs/rendimiento.md)

| Carpeta | Contenido |
|---|---|
| `engine/` | Motor de audio |
| `core/` | Lógica sin interfaz: búsqueda, carpetas y tonalidades |
| `ui/` | Interfaz. Logo e iconos en `ui/images`, generados con `tools/logo.py` |
| `stems/` | Separador de stems, programa aparte |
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

Doble clic en un control lo devuelve a su sitio, la rueda, el pellizco o los botones - y + acercan y alejan la onda y el botón
derecho sobre un hot cue lo borra.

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
