# DESIGN.md · Sistema visual de VYNL

Fuente de verdad visual. Desarrolla [diseno-app-dj.md](diseno-app-dj.md); si algo choca, manda
este archivo. Prototipo: [docs/diseno/prototipo.html](docs/diseno/prototipo.html).

Estado: **propuesta, pendiente de que Valentino la valide.**

## Dirección

**Cabina neón** como sistema, con acentos ácido-industriales (logo cromado, etiquetas
serigrafiadas) y cristal líquido fuera de la pantalla de mezcla.

1. **Se lee de un vistazo y a oscuras.** Primero la forma de onda; después BPM y tiempo.
2. **El neón significa algo.** Solo brilla lo que está activo.
3. **El color nunca informa solo.** Siempre va con letra, icono o texto.
4. **Todo se puede tocar.** Nada depende de pasar el ratón por encima.

## Color

| Token | Valor | Uso |
|---|---|---|
| `bg` | `#05070d` | Fondo |
| `panel` | `#0b0f1a` | Superficies |
| `panel-2` | `#111827` | Controles |
| `borde` | `#1e293b` | Separadores decorativos |
| `borde-control` | `#5b7090` | Contorno de lo que se puede tocar |
| `texto` | `#e5edf7` | Texto principal |
| `texto-suave` | `#8ea3bf` | Texto secundario |
| `deck-a` | `#007fff` | Deck A |
| `deck-b` | `#ff2e88` | Deck B |
| `deck-c` | `#22d3ee` | Deck C |
| `deck-d` | `#a3e635` | Deck D |
| `ok` | `#34d399` | Play, sync |
| `aviso` | `#fbbf24` | Loop, cambio de tono |
| `cue` | `#f59e0b` | Cue |
| `peligro` | `#f87171` | Saturación, fin del track |

Reglas que salen de medir el contraste:

- **Texto `bg` (casi negro) sobre rellenos de color.** El blanco se queda en 3,8:1 sobre el
  azul y 3,5:1 sobre el magenta; el negro da 5,3:1 y 5,8:1.
- **`borde` no sirve para controles** (1,4:1). Para eso está `borde-control`, que pasa de 3:1.
- **`cue` y `aviso` casi no se distinguen** (1,3:1), igual que `deck-b` y `peligro`. Por eso
  cue, loop y fin de track llevan siempre icono o texto.

## Tipografía

| Uso | Fuente | Tamaño |
|---|---|---|
| BPM | Monoespaciada, cifras tabulares | 30 px |
| Tiempo, tono, valores | Monoespaciada, cifras tabulares | 13-18 px |
| Título del track | Sans, 650 | 17 px |
| Interfaz | Sans, 500-600 | 13-15 px |
| Etiqueta serigrafiada | Monoespaciada, mayúsculas | 11 px mínimo |

Inter y JetBrains Mono, incluidas en la aplicación. El prototipo usa las del sistema si no están.

## Forma y espacio

- Escala de espacio: 4, 8, 12, 16, 24.
- Radio: 14 en paneles, 10 en controles.
- Zona táctil: **44 × 44 px como mínimo**; play y cue, más de 60. Separación mínima, 6 px.
- Rejilla de plano técnico solo en las formas de onda, donde marca los beats.

## Pantalla principal

- Decks en espejo: tempo en el borde exterior. Letra A/B siempre visible.
- Forma de onda grande arriba y vista general debajo, con los hot cues marcados.
- En táctil, **la forma de onda es el jog**: arrastrar mueve, pellizcar amplía.
- Zona inferior con pestañas **Biblioteca, FX y Stems**. La guía las apilaba, pero en
  1280 × 800 dejaban menos de dos filas de biblioteca.

| Pantalla | Comportamiento |
|---|---|
| ≥ 1280 × 800 | Todo visible |
| Baja (< 720 px de alto) | El mezclador pasa a ser otra pestaña inferior |
| Biblioteca ampliada | El botón Ampliar oculta el mezclador y deja más filas |
| Vertical o < 760 px | Un deck cada vez, navegación abajo |
| Con controladora | Modo visual: formas de onda gigantes apiladas, sin controles duplicados |

## Componentes

| Componente | Reposo | Activo |
|---|---|---|
| Play | Contorno verde, icono | Relleno verde, icono de pausa, brillo |
| Cue | Contorno ámbar, texto CUE | Relleno ámbar |
| Hot cue | Contorno y número | Relleno de su color, número y nombre |
| Loop | Número | Relleno `aviso`, pulso con el beat y zona marcada en la onda |
| Sync, Key lock | Contorno | Relleno y texto |
| Knob | Arco desde su marca central | Doble toque lo reinicia |
| VU | Gradiente térmico por tramos | Pico retenido; CLIP en rojo y con texto |
| Biblioteca | Fila de 48 px o más | Botones A y B por fila |

- **Protección:** no se carga sobre un deck que suena; el aviso explica qué hacer.
- **Fin de track:** los últimos 30 s, texto FIN y borde rojo que late una vez por segundo.

### Fuentes de música

La guía pide mezclar los resultados de Local, Spotify y SoundCloud. **Se muestran en pestañas
separadas:** las condiciones de Spotify prohíben integrar su contenido con el de otros
servicios ([fuentes-streaming.md](docs/fuentes-streaming.md)). Sus canciones no ofrecen «cargar
en deck», sino buscar el archivo local equivalente.

## Movimiento

- 120-200 ms en botones y paneles. Continuo solo en forma de onda, VU y pulso del beat.
- Se respeta la preferencia del sistema y hay un ajuste «Sin animaciones»: quita pulsos,
  latidos y transiciones, pero la onda sigue moviéndose porque es información.

## Rendimiento

La forma de onda ya cuesta un 24-26 % de un núcleo dibujada por software
([rendimiento.md](docs/rendimiento.md)). Por eso:

- Sin desenfoque en tiempo real en la pantalla de mezcla.
- El brillo de la onda es una segunda pasada más ancha y tenue, no un desenfoque.
- El brillo de los botones se dibuja una vez y se reutiliza.
- Formas de onda y VU por GPU; el resto se redibuja solo cuando cambia.

## Pendiente

- Logo: falta el monograma VML original. El trazo del prototipo es provisional.
- Moodboard: no se han podido usar las publicaciones de Instagram como imagen; se ha trabajado
  con las descripciones de la guía.
