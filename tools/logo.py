"""Genera el logo y los iconos desde su trazado. Necesita Pillow. Uso: python tools/logo.py"""
import re
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw

RAIZ = Path(__file__).resolve().parent.parent
IMAGENES, ORIGINAL = RAIZ / "ui/images", RAIZ / "docs/diseno/logo/original.png"
# Medido sobre el original: x inicial, x final, y inicial, y final.
BARRAS = [(482, 505, 361, 393), (536, 563, 350, 404), (595, 627, 336, 413), (659, 693, 319, 428), (726, 761, 292, 444),
          (795, 832, 261, 466), (869, 906, 225, 492), (942, 979, 261, 466), (1013, 1049, 292, 444), (1082, 1116, 319, 428),
          (1148, 1180, 336, 413), (1212, 1239, 350, 404), (1270, 1293, 361, 393)]
LETRAS = ["M300 535H352L462.5 632.7L573 535H624L494 650Q481.5 661 462.5 661Q443.5 661 430 650Z",
          "M635 535H687.5L774.5 590L861.5 535H914L793.5 616.5V661H756V616.5Z",
          "M933 661V567Q933 535 965 535Q981 535 994 541L1152 630.5V535H1190V629Q1190 661 1156 661Q1141 661 1129 655L971 565.5V661Z",
          "M1226 535H1264V612Q1264 629 1281 629H1469V661H1270Q1226 661 1226 621Z"]


def barra(x0, x1, y0, y1):
    r = (x1 - x0) / 2
    return f"M{x0} {y0 + r}A{r} {r} 0 0 1 {x1} {y0 + r}V{y1 - r}A{r} {r} 0 0 1 {x0} {y1 - r}Z"


def puntos(trazo):
    salida, x, y = [], 0.0, 0.0
    for orden, datos in re.findall(r"([MLHVQZ])([^MLHVQZ]*)", trazo):
        n = [float(v) for v in datos.split()]
        if orden == "Q":
            for i in range(1, 25):
                t = i / 24
                salida.append(tuple((1 - t) ** 2 * a + 2 * t * (1 - t) * b + t * t * c for a, b, c in ((x, n[0], n[2]), (y, n[1], n[3]))))
            x, y = n[2], n[3]
        elif orden != "Z":
            x, y = (n[0], y) if orden == "H" else (x, n[0]) if orden == "V" else n
            salida.append((x, y))
    return salida


def pintar(tamano, escala, dx, dy, barras, letras=(), fondo=None):
    """Blanco sobre transparente, o sobre un cuadrado redondeado."""
    s = 8 if max(tamano) <= 300 else 4
    lienzo = Image.new("L", (tamano[0] * s, tamano[1] * s))
    d, k = ImageDraw.Draw(lienzo), escala * s
    for x0, x1, y0, y1 in barras:
        d.rounded_rectangle([(x0 - dx) * k, (y0 - dy) * k, (x1 - dx) * k - 1, (y1 - dy) * k - 1], (x1 - x0) / 2 * k, 255)
    for letra in letras:
        d.polygon([((x - dx) * k, (y - dy) * k) for x, y in puntos(letra)], 255)
    tinta = Image.new("RGBA", tamano, (255, 255, 255, 0))
    tinta.putalpha(lienzo.resize(tamano, Image.LANCZOS))
    if fondo is None:
        return tinta
    marco = Image.new("L", (tamano[0] * s, tamano[1] * s))
    ImageDraw.Draw(marco).rounded_rectangle([0, 0, marco.width - 1, marco.height - 1], marco.width * 0.2, 255)
    base = Image.new("RGBA", tamano, fondo + (0,))
    base.putalpha(marco.resize(tamano, Image.LANCZOS))
    return Image.alpha_composite(base, tinta)


def icono(lado, barras, margen):
    x0, x1 = barras[0][0], barras[-1][1]
    ancho = (x1 - x0) / (1 - 2 * margen)
    return pintar((lado, lado), lado / ancho, (x0 + x1) / 2 - ancho / 2, 358.5 - ancho / 2, barras, fondo=(13, 13, 13))


def svg(nombre, caja, trazos):
    IMAGENES.joinpath(nombre).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{caja}"><path fill="#fff" d="{"".join(trazos)}"/></svg>\n',
                                         encoding="utf-8", newline="\n")


todas = [barra(*b) for b in BARRAS]
svg("logo.svg", "300 225 1169 436", todas + LETRAS)
svg("onda.svg", "482 225 811 268", todas)
icono(512, BARRAS, 0.10).save(IMAGENES / "icono.png")
# Trece barras en 16 px serían una mancha: cinco, de 2 px y separadas 1.
CINCO = [(1 + 3 * i, 3 + 3 * i, 8 - h / 2, 8 + h / 2) for i, h in enumerate((4, 8, 12, 8, 4))]
pintar((64, 64), 4, 0, 0, CINCO, fondo=(13, 13, 13)).save(IMAGENES / "icono-pequeno.png")

original = Image.open(ORIGINAL).getchannel("A").point(lambda v: 255 if v >= 128 else 0)
mio = pintar(original.size, 1, 0, 0, BARRAS, LETRAS).getchannel("A").point(lambda v: 255 if v >= 128 else 0)
cuenta = lambda i: i.histogram()[255]
print(f"Coincide con el original: {100 * cuenta(ImageChops.darker(original, mio)) / cuenta(ImageChops.lighter(original, mio)):.1f} %")
