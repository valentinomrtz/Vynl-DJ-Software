# Tocar en directo

| Función | Qué hace |
|---|---|
| Scratch | Arrastrar la onda, o el jog con el botón Scratch. Al soltar, la canción sigue |
| SLIP | La canción sigue corriendo por debajo de un bucle, un scratch, la marcha atrás o un hot cue mantenido, y al acabar vuelve a donde habría llegado |
| REV / Censura | Marcha atrás. La censura dura mientras se mantiene y siempre vuelve a su sitio |
| CUANT | Hot cues, bucles y saltos conservan el golpe. Viene activado |
| ROLL | Bucle de 1/32 a 4 golpes mientras se mantiene; al soltar sigue como si nada |
| Bucles | De 1/32 a 32 golpes; las flechas enseñan los que no caben |
| LOOP | Entrada y salida manuales, mitad, doble y mover el bucle |
| SALTO | De 1 a 16 golpes atrás o adelante |
| Frenado | En Ajustes, General: al pausar el plato se para poco a poco |
| Limitador | Siempre puesto en el máster. Baja el volumen antes del pico en vez de recortar; añade 1,3 ms |

## Preparar las canciones

- **Tono:** toca «Tono» en la cabecera del deck. Sube o baja hasta 6 semitonos sin cambiar el tempo.
  «Igualar» busca el menor cambio que encaja con el otro deck en la rueda de Camelot.
- **Volumen igualado:** cada canción se mide al cargarla (ITU-R BS.1770) y se lleva a -11 LUFS, sin subirla
  más allá de su pico. Se quita en Ajustes, General. El mando GAIN sigue sumando o restando.
- **Rejilla:** toca «BPM». Mover (1 ms por paso), «1 aquí», BPM de 0,01 en 0,01, doblar o partir, y TAP: con
  la canción sonando, cuatro toques o más empezando en el 1. VYNL busca cerca de lo tocado el tempo que
  encaja con los golpes. «Original» vuelve a la de Traktor, que nunca se modifica.
- **Historial:** una canción cuenta cuando se la ha oído 20 segundos por el máster. Sale en la biblioteca
  y se guarda en `%APPDATA%\VYNL\historial`, un archivo de texto por sesión.

## Decisiones

- El plato sigue a la mano con un muelle de 12 ms, que absorbe los escalones del jog.
- Los saltos por golpes se calculan en el hilo de audio, con la posición exacta: la de la pantalla llega
  tarde y desfasaría la mezcla.
- Con scratch, marcha atrás o frenado se oye el tono del plato, aunque KEY o un cambio de tono estén puestos.
- Pruebas: `engine/tests/PerformanceTests.cpp`.
