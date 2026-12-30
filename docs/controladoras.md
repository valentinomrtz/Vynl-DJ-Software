# Controladoras

## Hercules DJ Control MP3 e2

VYNL la detecta al abrirse o al conectarla. En Windows 11 su driver se instala solo y crea el puerto
«DJ Control MP3 e2 MIDI» (comprobado el 30-12-2026). No tiene tarjeta de sonido.

| Control | Qué hace | Con Automix pulsado |
| --- | --- | --- |
| Play, Cue, Sync | Lo mismo que en pantalla | |
| Jog, sonando | Adelanta o atrasa la mezcla | Recorre la lista |
| Jog, en pausa | Mueve la canción | Recorre la lista |
| Scratch | El jog pasa a buscar por la canción; otra vez, vuelve | |
| Pitch | Tempo, 0,05 % por paso | 0,5 % por paso |
| Pitch bend - / + | Frena o acelera mientras se mantiene | |
| Atrás / adelante | Salta 4 golpes | |
| Botones 1-4 | Bucle de 1, 2, 4 u 8 golpes | Quitan o ponen un stem |
| Botones 5-8 | Hot cues 1-4 | Hot cues 5-8 |
| Master tempo | Bloquear tono | |
| Load | Carga la canción elegida | |
| Carpeta / archivos | Carpeta siguiente / anterior | |
| Volumen, EQ, crossfader, auriculares | Lo mismo que en pantalla | |

**Límites:** el botón Scratch todavía no hace scratch, solo búsqueda.

Los códigos MIDI salen del [mapeo publicado por Mixxx](https://github.com/mixxxdj/mixxx/tree/main/res/controllers)
y están en `ui/src/HerculesMp3e2.cpp`. Al conectar, `B0 7F 7F` pide la posición de todos los mandos; la
respuesta incluye los jogs y el pitch, que se ignoran porque no son giros. Para registrar lo que envía:
variable `VYNL_MIDI_LOG` con la ruta de un archivo.
