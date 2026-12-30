"""Comprueba los perfiles de color: contraste, colores distinguibles y copia del prototipo."""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PROFILES = json.loads((ROOT / "ui/themes/perfiles.json").read_text(encoding="utf-8"))


def rgb(colour):
    return [int(colour[i:i + 2], 16) for i in (1, 3, 5)]


def luminance(colour):
    channels = [v / 255 for v in rgb(colour)]
    r, g, b = [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in channels]
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(a, b):
    high, low = sorted((luminance(a), luminance(b)), reverse=True)
    return (high + 0.05) / (low + 0.05)


def main():
    errors = []

    def need(ok, text):
        if not ok:
            errors.append(text)

    for p in PROFILES:
        name = p["nombre"]
        for key, minimum in (("t", 7), ("t2", 4.5), ("t3", 2.5), ("a", 4.5), ("b", 4.5), ("cue", 4.5), ("al", 4.5), ("go", 4.5)):
            value = contrast(p[key], p["ch2"])
            need(value >= minimum, f"{name}: {key} tiene contraste {value:.2f}, mínimo {minimum}")
        for key in ("a", "b", "cue", "go", "al", "t"):
            value = contrast(p[key], "#000000")
            need(value >= 4.5, f"{name}: texto negro sobre {key}: {value:.2f}")
        distance = sum((x - y) ** 2 for x, y in zip(rgb(p["a"]), rgb(p["b"]))) ** 0.5
        need(distance >= 90, f"{name}: los decks A y B se parecen demasiado ({distance:.0f})")
        need(len(p["termica"]) == 6, f"{name}: la escala térmica necesita 6 colores")
        steps = [luminance(c) for c in p["termica"]]
        need(steps == sorted(steps), f"{name}: la escala térmica no va de oscuro a claro")

    html = (ROOT / "docs/diseno/prototipo.html").read_text(encoding="utf-8")
    copy = re.search(r"const PERFILES=(\[.*?\]);\n", html)
    need(copy and json.loads(copy.group(1)) == PROFILES, "El prototipo no usa los mismos perfiles que la aplicación")

    print("\n".join(errors) or f"{len(PROFILES)} perfiles correctos")
    return bool(errors)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
