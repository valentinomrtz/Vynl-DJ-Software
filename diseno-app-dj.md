# Diseño de la app de DJ — descripción y referencias para Claude Code

> Documento de diseño para acompañar a `brief-claude-code-app-dj.md`.
> Fuentes: colección «Diseño» de Instagram de Valentino (84 posts a
> 2026-12-30; 82 revisados el 2026-12-28 + los más recientes), su gusto
> ya conocido (modo oscuro siempre, azul eléctrico `#007FFF`, logo VML
> de trazo continuo, portadas swirl distintas por playlist) y el contexto
> de uso: controladora + pantalla táctil, hardware reducido o Android,
> entornos oscuros (cabina, noche).

---

## 1. Qué hay en su carpeta de Diseño que pega con una app de DJ

De los estilos que guarda, estos son los que encajan de forma natural
con software de DJ (oscuro, nocturno, técnico, musical):

| Estilo guardado | Por qué pega en la app de DJ | Referencia |
|---|---|---|
| **Synthwave / Cybercore** | Neón sobre negro, rejillas, glow: el imaginario clásico de la noche y la electrónica | [@li.on.ai, 10 estilos nicho](https://www.instagram.com/reel/DhbXhpvyuBK/) · [@bendoescareer, 15 estilos web](https://www.instagram.com/reel/DhY914UBOxW/) |
| **Acid** | Tipografía deformada, sonrisa ácida, cultura rave/house: identidad con actitud | [@li.on.ai](https://www.instagram.com/reel/DhbXhpvyuBK/) · [@niki.aroca](https://www.instagram.com/reel/Df5FLGEIctM/) |
| **Chrome Type** | Letras cromadas/líquidas 3D: logo, títulos de deck, splash | [@jamesabadi_design](https://www.instagram.com/reel/DdTxCNlsjbz/) |
| **Liquid Glass / Refracted Glass** | Paneles translúcidos con refracción: mezclador y tarjetas sobre fondo vivo | [@li.on.ai](https://www.instagram.com/reel/DhWBkvHhS5y/) |
| **Thermal Scan / Thermal Gradients** | Mapa de calor: perfecto para niveles/VU, energía del track, «calor» de la pista | [@li.on.ai](https://www.instagram.com/reel/DhbXhpvyuBK/) |
| **Pixel-Sort Glitch / 1-Bit Dither / ASCII** | Textura digital/glitch para waveforms, transiciones, estados de carga | [@li.on.ai](https://www.instagram.com/reel/DhbXhpvyuBK/) · [@jamesabadi_design](https://www.instagram.com/reel/DdTxCNlsjbz/) |
| **Computer Vision** | Marcos de detección, etiquetas, cruces de mira: estética de análisis (BPM, key, beatgrid) | [@jamesabadi_design](https://www.instagram.com/reel/DdTxCNlsjbz/) |
| **Blueprint grids / Topographic Lines** | Rejilla de plano técnico y curvas de nivel: fondos sutiles, beatgrid, estructura | [@niki.aroca](https://www.instagram.com/reel/Df5FLGEIctM/) · [@jamesabadi_design](https://www.instagram.com/reel/DdTxCNlsjbz/) |
| **Microindustrial** | Etiquetas técnicas, tornillos, serigrafía de hardware: guiño al equipo físico | [@jamesabadi_design](https://www.instagram.com/reel/DdTxCNlsjbz/) |
| **Maximalism / Anti Design** | Densidad y ruptura controlada: solo como acento, la app debe leerse de un vistazo | [@bendoescareer](https://www.instagram.com/reel/DhY914UBOxW/) |
| **B/N + acento de color; blur + grano** | Combinaciones que crean clima: foto/arte en B/N con un acento eléctrico | [@sin__tesis](https://www.instagram.com/reel/DhA3nRhBq0U/) · [2](https://www.instagram.com/reel/DdpZBkzoW_J/) · [3](https://www.instagram.com/reel/DcmJhPDI-Kj/) |
| **Swiss design** | Retícula y tipografía clara para lo denso: biblioteca, listas, ajustes | [@bendoescareer](https://www.instagram.com/reel/DhY914UBOxW/) |
| **Bento box** | Tarjetas en rejilla para accesos y paneles (FX, stems, fuentes) | [@lilcoderman](https://www.instagram.com/reel/C_iY_0ONgK5/) |
| **Degradados mesh desde foto / grano sobre imagen** | Fondos generados desde la carátula del track; textura sin peso | [photogradient](https://www.instagram.com/reel/DdGH10IOR04/) · [grainrad](https://www.instagram.com/reel/Df7knFuASCF/) |
| **Microanimaciones de componente** | Hover/foco/transiciones cortas estilo Emil Kowalski: calidad sin distraer | [@theedgarr](https://www.instagram.com/p/DhHMQBoHxv4/) |
| **Referencias antes que prompts** | Alimentar a Claude con archivos visuales (specimens, contact sheets, anti-moodboard) y pedir principios comunes | [@leohartman.ai](https://www.instagram.com/reel/Dhjfk6sI0zz/) |

Lo que **no** debe entrar, aunque esté en la carpeta: editorial beige,
vintage literario, victoriano, claymorphism, frutiger aero, fuentes
script/Y2K ilegibles. Son para otros proyectos suyos (web institucional),
no para una cabina a oscuras.

---

## 2. Tres direcciones posibles

### A. «Cabina neón» — Synthwave/Cybercore contenido (recomendada como base)

- Fondo casi negro azulado, paneles oscuros con borde fino luminoso.
- Dos colores de deck enfrentados (p. ej. azul eléctrico `#007FFF` para
  el deck A y magenta/rosa neón para el B), como en el hardware clásico.
- Waveforms con glow suave y beatgrid en rejilla blueprint.
- Tipografía técnica, números tabulares grandes para BPM/tiempo.
- Pros: se lee en la oscuridad, identidad DJ inmediata, rinde bien en
  pantallas modestas. Contras: si se abusa del neón, cansa y parece
  plantilla; hay que dosificar.

### B. «Ácido industrial» — Acid + Microindustrial + Chrome

- Negro mate, etiquetas técnicas serigrafiadas, tornillería y marcas de
  registro como decoración; acento amarillo ácido o verde lima.
- Logo y títulos en cromo líquido; resto en monoespaciada técnica.
- Pros: personalidad brutal, distinta a Traktor/VirtualDJ/Serato.
  Contras: el amarillo ácido sobre negro exige cuidado con contraste y
  con el código de colores de estado (cue, loop, sync).

### C. «Cristal líquido» — Liquid Glass + degradados mesh

- Paneles translúcidos con blur sobre un fondo degradado que nace de la
  carátula del track que suena (mesh gradient), grano fino encima.
- Pros: preciosa en tablet, muy «producto premium». Contras: el blur en
  tiempo real cuesta GPU en hardware reducido; en cabina con luz cambiante
  puede perder legibilidad. Usar solo si el rendimiento lo permite, con
  modo sin blur.

**Síntesis sugerida:** A como sistema general + acentos de B en identidad
(logo cromo, etiquetas técnicas) + un toque de C solo en la vista de
biblioteca/now-playing si el hardware lo aguanta.

---

## 3. Sistema de diseño (tokens iniciales)

```css
:root {
  /* Fondo y superficies (modo oscuro siempre; es su preferencia) */
  --bg: #05070d;            /* negro azulado */
  --panel: #0b0f1a;
  --panel-2: #111827;
  --borde: #1e293b;
  --texto: #e5edf7;
  --texto-suave: #8ea3bf;

  /* Decks */
  --deck-a: #007fff;        /* azul eléctrico, su color */
  --deck-b: #ff2e88;        /* magenta neón */
  --deck-c: #22d3ee;        /* cian, si hay 4 decks */
  --deck-d: #a3e635;        /* lima ácido */

  /* Estados */
  --ok: #34d399;            /* sync / en tiempo */
  --aviso: #fbbf24;         /* loop, key shift */
  --peligro: #f87171;       /* clipping, fin de track */
  --cue: #f59e0b;

  /* Forma */
  --radio: 14px;            /* tarjetas bento */
  --radio-control: 10px;
  --glow-a: 0 0 18px rgba(0,127,255,.45);
  --glow-b: 0 0 18px rgba(255,46,136,.45);
}
```

- **Tipografía:** sans técnica y legible para UI (Inter o similar) +
  monoespaciada/tabular para BPM, tiempo, key y valores de FX. Titulares
  con carácter (display condensada o cromo solo en logo/splash). Nada de
  fuentes decorativas en controles.
- **Iconos:** un solo set consistente (p. ej. Material Symbols, que ya
  guarda: [@lugidesign](https://www.instagram.com/reel/Cgebq_LFZaV/)),
  trazo uniforme, tamaño mínimo táctil 44 px.
- **Logo:** reutilizar la esencia de su monograma VML de trazo continuo;
  versión cromo/neón para splash y versión plana monocroma para la UI.

---

## 4. Layout de la pantalla principal

Pensado para táctil primero y controladora después; todo lo importante
visible sin scroll en horizontal (tablet/escritorio) y adaptable a
vertical en móvil.

```
┌──────────────────────────────────────────────────────────────┐
│ Barra superior: logo · reloj/BPM máster · grabación · ajustes │
├───────────────────────────────┬──────────────────────────────┤
│ DECK A (azul)                 │ DECK B (magenta)             │
│ carátula · título · artista   │ carátula · título · artista  │
│ BPM · key · tiempo restante   │ BPM · key · tiempo restante  │
│ waveform zoom + overview      │ waveform zoom + overview     │
│ jog / pitch · sync · key lock │ jog / pitch · sync · key lock│
│ hot cues 1-8 · loops          │ hot cues 1-8 · loops         │
├───────────────────────────────┴──────────────────────────────┤
│ MEZCLADOR: gain · EQ 3 bandas · filtro · faders · crossfader │
│ VU máster térmico · PFL A/B                                   │
├──────────────────────────────────────────────────────────────┤
│ FX / stems (tarjetas bento desplegables)                      │
├──────────────────────────────────────────────────────────────┤
│ BIBLIOTECA: buscador unificado · fuentes (Local/Spotify/      │
│ SoundCloud) · lista con BPM/key/energía · cargar a A / B      │
└──────────────────────────────────────────────────────────────┘
```

Reglas de layout:

- Los dos decks son espejo exacto; el color es lo único que los distingue
  (y la letra A/B siempre visible).
- Waveform grande y protagonista: es el instrumento principal. Overview
  fina debajo con hot cues marcados.
- Biblioteca en la parte inferior, colapsable; buscador siempre a un
  toque. Cada fila: carátula mini, título, artista, BPM, key (Camelot),
  duración, fuente con su icono.
- Controles táctiles grandes, separados, sin depender de hover; gestos:
  arrastrar waveform para scrub, pellizcar para zoom, deslizar en jog.
- Cuando hay controladora conectada, la UI refleja su estado (LEDs y
  posiciones) y puede pasar a modo «solo visualización» con waveforms
  gigantes.

---

## 5. Componentes y estados

- **Botón de transporte:** play verde, cue ámbar; estado activo con glow
  del color del deck, nunca solo cambio de color (también icono/texto).
- **Hot cues:** 8 pads por deck en rejilla 4×2, color por cue, nombre
  editable; vacío = contorno, ocupado = relleno.
- **Loops:** botones 1/2/4/8/16 + in/out; loop activo con pulso suave al
  ritmo del beat.
- **EQ/filtro:** knobs grandes táctiles con arco de valor y marca central;
  doble toque = reset.
- **VU meters:** gradiente térmico (verde→ámbar→rojo) tipo thermal scan;
  pico retenido un instante; clipping en rojo fijo.
- **Sync/key:** pastillas con estado claro (SYNC, KEY LOCK, ± semitonos).
- **Fuentes:** pestañas Local / Spotify / SoundCloud con su icono;
  resultados mezclados en el buscador con distintivo de fuente.
- **Avisos:** fin de track (waveform parpadea en rojo los últimos 30 s),
  track cargando (skeleton con dither/glitch sutil), sin conexión.

---

## 6. Movimiento

- Microanimaciones cortas (120–200 ms) en botones, tarjetas y cambios de
  vista; nada que distraiga mientras se mezcla.
- El único movimiento continuo permitido: waveform, VU y pulso de beat.
- Transición de carga de track: la carátula entra con un barrido de color
  del deck; el fondo mesh (si se usa) cambia con crossfade lento.
- Respetar `prefers-reduced-motion` y ofrecer modo «sin animaciones»
  para hardware justo.
- Referencias de su carpeta: microanimaciones
  [@theedgarr](https://www.instagram.com/p/DhHMQBoHxv4/), efectos web con
  nombre técnico [@dave.parrado](https://www.instagram.com/reel/DhOIJGpO91i/)
  (usar solo los sobrios: reveal, hover preview en biblioteca de
  escritorio; nada de distorsión líquida ni galerías en espiral en la UI
  de mezcla).

---

## 7. Método de trabajo con Claude Code

1. Crear un `DESIGN.md` en el repo con los tokens de §3 y las reglas de
   §4–§6; es la fuente de verdad visual (idea que ya guarda:
   [@shwetacreates](https://www.instagram.com/p/DgzvNDeG7qa/)).
2. Antes de codear la UI, montar un moodboard con las referencias de §1
   (Savee/Cosmos/Pinterest, que ya usa:
   [@antoniomorenoramajo](https://www.instagram.com/reel/DhXOhe-BNi3/)) y
   pedir a Claude los principios comunes, como propone
   [@leohartman.ai](https://www.instagram.com/reel/Dhjfk6sI0zz/).
3. Skills de diseño que ya guarda y encajan aquí: `frontend-design` de
   Anthropic, Impeccable (auditoría de contraste/espaciado) y
   /better-typography. Elegir una o dos, no todas a la vez, y verificar
   repo/licencia antes de instalar.
4. Prototipar primero la pantalla principal en estático (sin audio) en
   tablet y móvil, validar legibilidad a oscuras y tamaño táctil, y solo
   después conectarla al motor.

### Prompt de arranque (diseño) para pegar en Claude Code

```text
Lee brief-claude-code-app-dj.md y diseno-app-dj.md. Para el diseño sigue
la síntesis del documento: base «cabina neón» en modo oscuro, azul
eléctrico #007FFF para el deck A y magenta neón para el B, acentos
ácido-industriales en la identidad y cristal líquido solo si el
rendimiento lo permite. Crea primero el DESIGN.md con los tokens y
reglas, y un prototipo estático de la pantalla principal (decks,
mezclador, biblioteca) pensado para táctil. Enséñamelo antes de
conectarlo al motor de audio.
```
