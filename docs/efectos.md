# Efectos, key lock y grabación

## Efectos

Los 43 de Traktor Pro 4 (32 de deck y 11 combinados), con sus nombres. Los algoritmos son propios,
hechos a partir de la descripción de cada uno: **no suenan idénticos a los de Traktor**. Cada efecto
tiene un solo mando; los parámetros secundarios de Traktor están fijados.

- Dos unidades de tres efectos en cadena, asignables a A, B o los dos. El mando «FX 1» o «FX 2» es la mezcla.
- Van después del fader y del crossfader: al cerrarlos, el eco termina solo. Los auriculares oyen el deck sin efectos.
- Los efectos con ritmo usan la rejilla del deck; sin rejilla, 120 BPM.
- Se recuerdan los elegidos y su asignación, pero siempre arrancan apagados.
- Código: catálogo y algoritmos en `engine/src/Effects.cpp`, piezas en `FxTools.h`, cadena en `FxRack.cpp`.

## Key lock

El botón KEY de cada deck mantiene el tono al cambiar el tempo. Lee el track a su velocidad y salta a
un punto cercano que encaje (WSOLA). Los golpes se detectan al cargar y se recolocan exactos: la
prueba exige menos de 2 ms de error. Con el tempo a cero no interviene.

## Grabación

REC guarda el máster en WAV de 24 bits en `Música/VYNL`, con el volumen de MAIN y sin los
auriculares. Unos 1 GB por hora. El archivo queda completo cada 5 segundos, y la grabación se para sola si quedan
menos de 500 MB o cambia la frecuencia de la salida.

## Coste

En el PC de desarrollo, con bloques de 128 a 48 kHz: ningún efecto pasa del 3 % del tiempo disponible
(incluido el deck). Con key lock en dos decks, la mitad de los bloques cuesta menos del 2 % y el peor
medido, sin contar una interrupción aislada del sistema, el 23 %.

Medir: `vynl_tests "[.coste]"`. Prueba con audio real, casi en silencio: `vynl_app_tests carpeta a.mp3 b.mp3`
con la variable `VYNL_PRUEBA_AUDIO`.
