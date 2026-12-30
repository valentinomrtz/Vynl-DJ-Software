# Controladoras

## Hercules DJ Control MP3 e2

VYNL la detecta al abrirse o al conectarla. En Windows 11 su driver se instala solo y crea el puerto
«DJ Control MP3 e2 MIDI» (comprobado el 30-12-2026). No tiene tarjeta de sonido.

| Control | Qué hace | Con Automix pulsado |
| --- | --- | --- |
| Play, Cue, Sync | Lo mismo que en pantalla | |
| Jog, sonando | Adelanta o atrasa la mezcla | Recorre la lista |
| Jog, en pausa | Mueve la canción | Recorre la lista |
| Scratch | Activa o quita el scratch con el jog | El jog busca rápido por la canción |
| Pitch | Tempo, 0,05 % por paso | 0,5 % por paso |
| Pitch bend - / + | Frena o acelera mientras se mantiene | Censura / slip |
| Atrás / adelante | Salta 4 golpes | Salta 16 golpes |
| 1-4 | Bucle de 1, 2, 4 u 8 golpes | Quitan o ponen un stem |
| Shift + 1-4 (5-8) | Hot cues 1-4 | Hot cues 5-8 |
| Master tempo | Bloquear tono | |
| Load | Carga la canción elegida | |
| Flechas | Suben o bajan en la lista marcada en naranja | |
| Carpeta | Pasa a las carpetas; en ellas, cierra o sube un nivel | |
| Files | Abre la carpeta; otra vez, pasa a sus canciones | |
| Volumen, EQ, crossfader, auriculares | Lo mismo que en pantalla | |

Es el reparto inicial. En **Ajustes, Controladora** se ve un diagrama: tocar un control, o pulsarlo en el
aparato, lo elige y permite cambiar su función. Los cambiados llevan una marca naranja. También se regula la
sensibilidad de los jogs y del pitch. «Probar luces» las enciende todas dos segundos. Se guarda en
`hercules.buttons` y `hercules.feel`, solo lo que difiere del reparto inicial.

El Shift de cada deck no envía nada: el propio aparato cambia 1-4 por 5-8 y muestra sus luces.

**Límites:** el jog no nota si lo tocas, solo si gira. El plato se suelta 80 ms después del último
movimiento, así que no se puede parar la canción dejando la mano quieta. En la onda de la pantalla sí.

Los códigos MIDI salen del [mapeo publicado por Mixxx](https://github.com/mixxxdj/mixxx/tree/main/res/controllers)
y están en `ui/src/HerculesMp3e2.cpp`. Al conectar, `B0 7F 7F` pide la posición de todos los mandos; la
respuesta incluye los jogs y el pitch, que se ignoran porque no son giros. Para registrar lo que envía:
variable `VYNL_MIDI_LOG` con la ruta de un archivo.
