# Tocar en directo

| Función | Qué hace |
|---|---|
| Scratch | Arrastrar la onda, o el jog con el botón Scratch. Al soltar, la canción sigue |
| SLIP | La canción sigue corriendo por debajo de un bucle, un scratch, la marcha atrás o un hot cue mantenido, y al acabar vuelve a donde habría llegado |
| REV / Censura | Marcha atrás. La censura dura mientras se mantiene y siempre vuelve a su sitio |
| CUANT | Hot cues, bucles y saltos conservan el golpe. Viene activado |
| ROLL | Bucle de 1/32 a 4 golpes mientras se mantiene; al soltar sigue como si nada |
| LOOP | Entrada y salida manuales, mitad, doble y mover el bucle |
| SALTO | De 1 a 16 golpes atrás o adelante |
| Frenado | En Ajustes, General: al pausar el plato se para poco a poco |
| Limitador | Siempre puesto en el máster. Baja el volumen antes del pico en vez de recortar; añade 1,3 ms |

## Decisiones

- El plato sigue a la mano con un muelle de 12 ms, que absorbe los escalones del jog.
- Los saltos por golpes se calculan en el hilo de audio, con la posición exacta: la de la pantalla llega
  tarde y desfasaría la mezcla.
- Con scratch, marcha atrás o frenado se oye el tono del plato, aunque KEY esté puesto.
- Pruebas: `engine/tests/PerformanceTests.cpp`.
