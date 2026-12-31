# Stems

Batería, bajo, melodía y voz de cada canción, con nivel propio en los dos decks.

## Uso

- **Separar stems** en el deck prepara la canción puesta. Se puede seguir pinchando mientras tanto.
- El resultado se guarda: la próxima vez los stems aparecen solos al cargarla.
- Tocar un stem lo quita o lo pone; arrastrar de lado regula su nivel. Al cargar otra canción vuelven al máximo.
- La onda ampliada muestra solo los stems que suenan. La vista general sigue mostrando la mezcla completa.
- La flecha junto a cada stem lo pasa al otro deck: aquí se calla y allí suena. Otro toque lo devuelve. Con
  CUANT y sonando, espera al siguiente golpe. Los dos decks necesitan sus stems. Se puede asignar a la controladora.
- **Preparar stems**, en la biblioteca, separa las canciones de la lista que se está viendo (una carpeta o
  una búsqueda, hasta 100), de una en una. El mismo botón lo para; lo ya hecho se conserva.
- Una **S** junto al BPM señala las canciones que ya los tienen.

## Cómo funciona

- Separa [Demucs](https://github.com/adefossez/demucs) v4 (`htdemucs`, MIT), convertido a ONNX por
  [StemSplitio](https://huggingface.co/StemSplitio/htdemucs-onnx) (MIT), con ONNX Runtime 1.32 (MIT).
  Las descargas se comprueban con su SHA-256 en `stems/CMakeLists.txt`. No tiene relación con el separador de Traktor.
- `vynl_stems.exe` es un proceso aparte con prioridad baja: si falla, la música sigue, y al acabar
  devuelve la memoria.
- Solo se guardan batería, bajo y voz. La melodía es el original menos esos tres, así que con todo al
  máximo suena el archivo original, sin pasar por la separación.
- Se guardan en `%LOCALAPPDATA%/VYNL/stems`, en FLAC de seis canales. No hay límite de espacio: se
  puede vaciar la carpeta cuando se quiera y se vuelven a separar al pedirlos.

## Memoria

Cargar el modelo original necesita 4,8 GB por la optimización inicial. Se hace una sola vez al compilar
(`--preparar`) y se guarda el resultado: después, separando una canción entera de 1:56, el máximo medido es de 2,5 GB. Antes de empezar se exigen 3,5 GB
libres: con 16 GB y otros programas abiertos, la prueba completa llegó a dejar el equipo sin memoria.

## Medido

Con una canción de 1:56, en el PC de desarrollo (8 hilos) y con VYNL abierto:

- Tarda entre 105 y 130 s: más o menos lo que dura la canción.
- Quedaron libres 4 GB como mínimo, partiendo de 5.
- Los stems ocupan 27 MB.

**Pendiente:** juzgar de oído la calidad de la separación, y medirlo en el equipo reducido.

## Instalar

La carpeta `stems` va junto a `VYNL.exe`. Se genera en `build/Release/stems-listo/`. Sin ella, la
aplicación funciona igual y el botón lo avisa. De momento solo para Windows; en Linux falta enlazar el
ONNX Runtime correspondiente.

Prueba completa: `vynl_app_tests capturas a.mp3 b.mp3` con `VYNL_PRUEBA_STEMS` apuntando a esa carpeta.
