# DESIGN.md · Sistema visual de VYNL

Fuente de verdad visual. Desarrolla [diseno-app-dj.md](diseno-app-dj.md); si algo choca, manda
este archivo. [Prototipo](docs/diseno/prototipo.html) · [Capturas](docs/diseno/capturas/)

Estado: **segunda propuesta, pendiente de validar.** La primera («cabina neón» con tarjetas
redondeadas) se descartó: parecía una plantilla y no un instrumento.

## Dirección: ácido industrial

Dirección B de la guía, con la estructura y la densidad de Traktor como referencia. Se toma cómo
organiza la información, no sus gráficos.

1. **Es un chasis, no una web.** Módulos pegados y separados por juntas negras de 1 px.
2. **Negro neutro.** El color solo aparece en lo que está activo o identifica un deck.
3. **Densidad con zonas táctiles.** Al no haber huecos, cada celda aprovecha todo su espacio.
4. **El color nunca informa solo.** Siempre lleva letra, número, icono o texto.

### De la guía a la pantalla

| Referencia | Dónde está |
|---|---|
| Microindustrial | Escalas de faders y knobs, rótulos condensados, juntas del chasis |
| Acid | Amarillo ácido del deck B |
| Swiss design | Una sola familia tipográfica; biblioteca en tabla |
| 1-bit dither | Portadas por defecto, con dos tintas por disco |
| Thermal scan | Vúmetros y franja de energía bajo la vista general y en la lista |
| Portadas en espiral | Una de las formas de portada |

### Prohibido

Esquinas redondeadas en módulos y botones, sombras, brillos, degradados decorativos, fondos azul
marino, tarjetas sueltas, texto pequeño en mayúsculas con mucho espaciado, y emojis.

## Color

| Token | Valor | Uso |
|---|---|---|
| Junta | `#000000` | Separaciones y ranuras |
| Chasis | `#141414` | Superficie base |
| Celda | `#1b1b1b` | Botones |
| Celda alta | `#262626` | Estado intermedio |
| Texto | `#e9e9e6` | Principal; como relleno, opción seleccionada |
| Texto 2 | `#9b9b97` | Secundario |
| Texto 3 | `#6d6d6a` | Solo posiciones vacías |
| Deck A | `#1f8fff`, graves `#0057b8` | Azul eléctrico, aclarado para leerse como texto |
| Deck B | `#d4f500`, graves `#768a00` | Amarillo ácido |
| Play | `#22c55e` | Solo play |
| Cue | `#ff7a1a` | Cue y desfase |
| Alarma | `#ff3b30` | REC, saturación, final |
| Térmica | `#181826 → #4a165c → #c4203c → #ff7a1a → #ffe046 → #fffff0` | Nivel y energía |

- Sobre rellenos de color, el texto es negro.
- La guía pedía magenta para el deck B. Azul con magenta es la combinación más vista en
  plantillas de este estilo; el amarillo se separa mejor del azul. Magenta es uno de los perfiles.

### Perfiles

La tabla describe el perfil Ácido, el inicial. Todos están en `ui/themes/perfiles.json`, que usan la
aplicación y el prototipo (`prototipo.html?perfil=cabina`).

| Perfil | Deck A / B | Para qué |
|---|---|---|
| Ácido | Azul / amarillo | Inicial |
| Magenta | Azul / magenta | Los colores de la guía |
| Cabina roja | Rojo / ámbar | De noche, sin azules |
| Cromo | Blanco / azul claro | Casi monocromo |
| Alto contraste | Azul claro / amarillo | Mucha luz |

El prototipo permite además un perfil personalizado; la aplicación todavía no.
`tests/comprobar_perfiles.py` exige contraste mínimo, decks distinguibles y que la copia del
prototipo sea idéntica.

## Tipografía

**Archivo** (variable, SIL OFL 1.1), con cifras tabulares. La jerarquía sale del peso y del ancho:

| Uso | Tamaño | Peso | Ancho |
|---|---|---|---|
| BPM | 22 px, decimales al 62 % | 600 | 100 % |
| Título del track | 16 px | 650 | 96 % |
| Interfaz y tabla | 13-14 px | 500-600 | 92 % |
| Rótulo de control | 10,5-11 px | 600 | 80 % |
| Letra del deck | 32 px | 700 | 118 % |

## Pantalla principal

`barra · FX y reloj máster · deck A | mezclador | deck B · árbol y tabla`

Cuatro distribuciones, en la barra superior o en Ajustes, Aspecto:

| Vista | Qué enseña |
|---|---|
| Clásica | Cada deck con su onda, a los lados del mezclador |
| Ondas paralelas | Las dos ondas a todo el ancho, una sobre otra y alineadas; decks y mezclador debajo |
| Con controladora | Ondas grandes y pads; el mezclador, los efectos y el transporte los lleva la mesa |
| Buscar música | Decks reducidos a mapa y transporte, y la lista muy ampliada |

Tres tamaños de controles (`theme::size`): compacto, el inicial, para ratón o controladora; mediano; y táctil,
con 44 px de alto. Los modos de los pads son pestañas pequeñas con una raya de color, sin relleno.

Los textos se escriben en español con `tr()` y se traducen con `ui/src/English.inc`; el idioma cambia sin
reiniciar. `tests/comprobar_idiomas.py` falla si falta alguno.

- Decks en espejo, con el tempo pegado al mezclador.
- Forma de onda por bandas: graves oscuros detrás, medios en el color del deck, agudos casi blancos
  delante, separados por un filo oscuro. Cada banda se ajusta al nivel habitual de la canción.
- Los colores de la onda se eligen en Ajustes: del deck, por banda (rojo, ámbar y celeste) o espectro
  (cada instante según lo que domina: rojo graves, verde medios, azul agudos).
- La onda sigue al EQ, al filtro y a la ganancia: la altura de cada banda es la que suena. La vista
  general no cambia, para que siga sirviendo de mapa.
- La vista general es más apagada que la onda, para no competir con ella.
- Las canciones se arrastran de la lista a un deck, que se ilumina al pasar por encima. Con el dedo se
  cogen moviéndolas de lado, porque en vertical se desplaza la lista.
- «Archivos» muestra las carpetas de `Documentos/DJ` (ajuste `musicFolder`). Se busca dentro de la elegida.
- La fila de 8 botones de cada deck cambia de función con CUES, LOOP, ROLL, SALTO y STEMS. Al lado, SLIP,
  CUANT (cuantizar) y REV (marcha atrás). Con slip, una línea verde marca por dónde seguiría la canción.
- «Ajustes» ocupa la pantalla bajo la barra superior, sin parar la música: controladora, sonido y general.
- En táctil, **la forma de onda es el jog**: arrastrar mueve, pellizcar amplía.
- El zoom es el mismo en los dos decks, para poder comparar las ondas.
- La raya bajo BPM y Tono, en la cabecera del deck, indica que se pueden tocar: abren los botones de
  corregir la rejilla y de cambiar el tono.
- Lo que ya ha sonado en la sesión queda apagado en la lista.

| Pantalla | Comportamiento |
|---|---|
| ≥ 1280 × 800 | Todo visible |
| < 720 px de alto | La fila de FX se oculta y se abre con el botón FX de la barra superior |
| < 1180 px de ancho | Se ocultan IN/OUT, energía, género y nombres de hot cue |
| Solo ondas | Para usar con la controladora |
| Biblioteca ampliada | Decks reducidos a su cabecera |
| < 760 px de ancho | Una vista cada vez, navegación abajo |

**Efectos en pantallas bajas.** El botón FX sale en la barra superior solo cuando falta la fila; desde 720 px no
cambia nada. Abre los mismos mandos bajo los decks, a costa de la lista: ni la onda ni el transporte se mueven del
sitio, porque se están tocando. Un número junto a «FX» dice cuántos hay encendidos aunque la fila esté cerrada. Con
el tamaño «Táctil» cada unidad ocupa dos líneas (A sobre B, y el nombre sobre su lista) para que todo mida
44 px también a 1000 px de ancho. Si en Ajustes se quitan los efectos, o la distribución no los lleva, no hay botón.
[Captura a 1024 × 600](docs/diseno/capturas/23-efectos-pantalla-baja.png).

Zona táctil, con el tamaño «Táctil»: 44 px como objetivo. Excepciones: los loops miden 42 px a 1024 px de ancho, y las
pistas de los faders son más estrechas (40 px, o 27 px a 1024), aunque el recorrido es largo.

## Movimiento

Continuo solo en onda, fase y vúmetros. El aviso FINAL parpadea una vez por segundo y respeta la
preferencia de «reducir movimiento». Nada más se anima.

## Rendimiento

Sin desenfoques, sombras ni transparencias grandes: todo son rectángulos planos, lo más barato de
dibujar. La onda se dibuja una vez por tramos y luego solo se desplaza
([rendimiento.md](docs/rendimiento.md)).

## Qué lleva ya la aplicación

Los dos decks, el mezclador, los efectos, key lock, REC, la lista con buscador y los perfiles.
Carátulas, energía, «Solo ondas» y «Ampliar» siguen solo en el prototipo: no se dibuja ningún
control que todavía no funcione. MAIN y auriculares están en la barra superior.

## Pendiente

- Logo: el actual es un rótulo provisional con surcos. Falta el monograma VML original.
- No se han visto las publicaciones de Instagram: el acceso automático no estaba permitido. Se ha
  trabajado con las descripciones de la guía; con capturas suyas se podría afinar más.
