# Medir los efectos de Traktor

Objetivo: comparar el **sonido** de los efectos de Traktor con los de VYNL y ajustar los nuestros.
Son 19 tomas de un minuto: una media hora larga.

La señal dura 60 s a 120 BPM: `build/medidas/vynl-medida-120bpm.wav`. No está en git; se rehace con
`python tools/senal_de_medida.py build/medidas/vynl-medida-120bpm.wav`.

## Preparar Traktor (una vez)

1. Arrastra el WAV al deck A. Comprueba que marca **120.00 BPM** y que hay una línea de la rejilla
   justo al principio del archivo. Si no, corrígelo en GRID.
2. Deck A: tempo a 0, **sync y key lock apagados**, ganancia y EQ en el centro, filtro apagado, fader arriba.
   Crossfader a la izquierda. Que no suene nada en el deck B.
3. En las preferencias del mezclador, apaga la **ganancia automática** y el **limitador**.
   Apunta antes cómo estaban, para devolverlos a su sitio.
4. FX 1 en modo de **un solo efecto** (Single) y asignado al deck A. Los demás, apagados.
5. Baja los altavoces: hay ruido y un tono fuerte.

## Cada toma

1. Elige el efecto y pon los mandos como en la lista, con **D/W al 100 %**. No los muevas durante la toma.
2. Vuelve al principio del track y enciende el efecto. En Beatmasher 2, enciéndelo durante la marcha
   en el segundo 38, cuando empieza el ritmo.
3. Empieza a grabar en Traktor y **después** dale a play. Para la grabación al llegar al final.
4. Pon al archivo el nombre de la toma.

«Izquierda», «centro» y «derecha» son la posición del mando. Botones apagados salvo que se diga.
Si un mando se llama distinto en tu versión, apunta el nombre y sigue.

| Toma | Efecto | Mandos |
|---|---|---|
| `00-limpio` | Ninguno | Es la referencia: sin ella no se puede medir el resto |
| `delay-1` | Delay | FILTER centro, FEEDB centro, RATE 1/4 |
| `delay-2` | Delay | FILTER centro, FEEDB a tres cuartos, RATE 1/4 |
| `delay-3` | Delay | FILTER izquierda, FEEDB centro, RATE 1/8 |
| `reverb-1` | Reverb | HP izquierda, LP derecha, SIZE centro |
| `reverb-2` | Reverb | HP izquierda, LP derecha, SIZE a tres cuartos |
| `reverb-3` | Reverb | HP centro, LP centro, SIZE centro |
| `filter-1` | Filter | HP izquierda, RES izquierda, LP centro |
| `filter-2` | Filter | HP izquierda, RES a tres cuartos, LP centro |
| `filter-3` | Filter | HP centro, RES centro, LP derecha |
| `flanger-1` | Flanger | SPRD centro, FEEDB centro, RATE en 4 compases |
| `flanger-2` | Flanger | SPRD centro, FEEDB a tres cuartos, RATE en 4 compases |
| `flanger-3` | Flanger | SPRD izquierda, FEEDB centro, RATE en 1 compás |
| `gater-1` | Gater | NOISE izquierda, SHAPE centro, RATE 1/8 |
| `gater-2` | Gater | NOISE izquierda, SHAPE izquierda, RATE 1/8 |
| `gater-3` | Gater | NOISE izquierda, SHAPE derecha, RATE 1/16 |
| `beatmasher-1` | Beatmasher 2 | GATE y ROT a la izquierda, LEN centro |
| `beatmasher-2` | Beatmasher 2 | GATE y ROT a la izquierda, LEN a tres cuartos |
| `beatmasher-3` | Beatmasher 2 | GATE izquierda, ROT centro, LEN centro |

Deja los archivos en `build/medidas/traktor/`. Empieza por `00-limpio` y `delay-1`: con esas dos se
comprueba que la grabación sirve antes de hacer las otras 17.

## Qué se mide con cada parte

| Segundos | Señal | Para qué |
|---|---|---|
| 2-6 | Chasquido suelto | Tiempo entre ecos, cola, reparto izquierda y derecha |
| 6-10 | Ruido corto | Realimentación y difusión |
| 10-26 | Ruido continuo | Forma del filtro y recorrido del flanger |
| 26-34 | Barrido | Curva de filtro y resonancia |
| 34-38 | Tono flojo y fuerte | Saturación |
| 38-54 | Bombo, plato y una nota por golpe | Cortes a ritmo y qué trozo se repite |
| 54-60 | Silencio | Final de las colas |
