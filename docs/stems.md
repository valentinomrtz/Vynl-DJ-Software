# Stems

Batería, bajo, melodía y voz de cada canción, con nivel propio en los dos decks.

## Uso

- **Separar stems** en el deck prepara la canción puesta. Se puede seguir pinchando mientras tanto.
- El resultado se guarda: la próxima vez los stems aparecen solos al cargarla.
- Tocar un stem lo quita o lo pone; arrastrar de lado regula su nivel. Al cargar otra canción vuelven al máximo.
- La forma de onda sigue mostrando la mezcla completa: no refleja los stems quitados.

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
(`--preparar`) y se guarda el resultado: después el máximo medido del modelo es 2,3 GB, más la canción. Antes de empezar se exigen 3,5 GB
libres: con 16 GB y otros programas abiertos, la prueba completa llegó a dejar el equipo sin memoria.

**Pendiente:** esa prueba no ha terminado, así que falta comprobar una canción entera, el tiempo real y
cómo suena.

## Instalar

La carpeta `stems` va junto a `VYNL.exe`. Se genera en `build/Release/stems-listo/`. Sin ella, la
aplicación funciona igual y el botón lo avisa. De momento solo para Windows; en Linux falta enlazar el
ONNX Runtime correspondiente.

Prueba completa: `vynl_app_tests capturas a.mp3 b.mp3` con `VYNL_PRUEBA_STEMS` apuntando a esa carpeta.
