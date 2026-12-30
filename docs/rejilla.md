# Tiempos de Traktor en VYNL

La rejilla, los hot cues y los bucles usan los tiempos de `collection.nml`. En los MP3 con
cabecera Xing/Info, Traktor cuenta esa trama como 26 ms de silencio; el decodificador de JUCE
la salta. VYNL resta 1152 muestras a los tiempos de Traktor en esos archivos.

Medido el 2026-12-30 con 178 canciones de la biblioteca (uno de cada cuatro MP3, 75 segundos de
cada uno), comparando los ataques del audio con la rejilla:

| Cabecera | Canciones | Desfase más repetido |
|---|---|---|
| Xing o Info | 173 | -27 ms (93 de 173 entre -30 y -26) |
| Ninguna | 5 | 0 ms (4 de 5 entre -4 y 0) |

El resto son canciones cuyo golpe más marcado no cae en el tiempo, o rejillas mal puestas en
Traktor. De los MP3 sin cabecera hay pocos datos. Los hot cues que se cambian en VYNL se guardan
en `hotcues.json`, en su carpeta de ajustes; la colección de Traktor nunca se modifica.
