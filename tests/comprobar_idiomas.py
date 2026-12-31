"""Comprueba que todos los textos de la aplicación tienen traducción al inglés."""
import json
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
FUENTES = RAIZ / "ui" / "src"
LITERAL = r'"((?:[^"\\]|\\.)*)"'
# Se escriben igual en los dos idiomas.
IGUALES = set("""Play Cue Sync Slip Sync Crossfader Automix Scratch Files Pitch Loop SLIP REV LOOP ROLL CUES STEMS
IN OUT TAP Original General Stems No BPM Shift Jog + - << >>""".split()) | {
    "Load A", "Load B", "Master Tempo", "Pitch Bend -", "Pitch Bend +", "Roll ", "Loop ", "BPM -", "BPM +", "Hot cues", "± ",
    "Magenta", "Delay", "Reverb", "Filter LFO", "Beatmasher 2", "Gater", "Flanger", "Listen A", "Listen B"}


def dentro_de_tr(texto):
    """Los literales que aparecen dentro de cada tr(...)."""
    for m in re.finditer(r"\btr\(", texto):
        fondo, i = 1, m.end()
        while fondo and i < len(texto):
            if texto[i] == '"':
                fin = re.compile(LITERAL).match(texto, i)
                yield fin.group(1)
                i = fin.end()
                continue
            fondo += {"(": 1, ")": -1}.get(texto[i], 0)
            i += 1


def usados():
    textos = set()
    for archivo in sorted(FUENTES.glob("*.*")):
        if archivo.name in ("English.inc", "Language.h"):
            continue
        codigo = re.sub(r"(?m)^\s*//.*$", "", archivo.read_text(encoding="utf-8"))
        textos.update(dentro_de_tr(codigo))
        for lista in re.findall(r"const char\*(?:, \w+)?>? \w*(?:\[\])?\s*=?\s*\{([^}]*)\}", codigo):
            textos.update(re.findall(LITERAL, lista))
        textos.update(re.findall(r"add(?:Option|Switch)\(\w+, \"\w+\", " + LITERAL, codigo))
        textos.update(re.findall(r"\bfail\(" + LITERAL, codigo))
        textos.update(re.findall(r"runtime_error\(" + LITERAL, codigo))
        textos.update(re.findall(r"caption\(" + LITERAL, codigo))
        if archivo.name == "ControllerMap.cpp":
            for nombre, grupo in re.findall(r'\{C::\w+, "\w+", ' + LITERAL + ", " + LITERAL, codigo):
                textos.update((nombre, grupo))
        if archivo.name == "ControllerDiagram.cpp":
            for nombre, letrero in re.findall(r"(?:button|centre)\(0x\w+, " + LITERAL + ", " + LITERAL, codigo):
                textos.update((nombre, letrero))
    efectos = (RAIZ / "engine" / "src" / "Effects.cpp").read_text(encoding="utf-8")
    textos.update(re.findall(r"constexpr auto k\w+ = " + LITERAL, efectos))
    textos.update(m[1] for m in re.findall(r"\{FxType::\w+, " + LITERAL + ", " + LITERAL, efectos))
    for perfil in json.loads((RAIZ / "ui" / "themes" / "perfiles.json").read_text(encoding="utf-8")):
        textos.add(perfil["nombre"])
    return {t for t in textos if re.search(r"[A-Za-zÁ-ú]{2}", t) and not re.fullmatch(r"(FX|Hot cue|Tempo|MAIN|PHONES|DJ) ?\d?", t)}


tabla = dict(re.findall(r"\{" + LITERAL + r",\s*" + LITERAL + r"\}", (FUENTES / "English.inc").read_text(encoding="utf-8")))
errores = [f"sin traducir: {t!r}" for t in sorted(usados()) if t not in tabla and t not in IGUALES]
vistos = {}
for es, en in tabla.items():
    if en in vistos:  # al volver al español no se sabría cuál es
        errores.append(f"misma traducción {en!r} para {vistos[en]!r} y {es!r}")
    vistos[en] = es
    if es.endswith(" ") != en.endswith(" "):
        errores.append(f"el espacio final no coincide: {es!r}")
if errores:
    print("\n".join(errores))
    sys.exit(1)
print(f"{len(tabla)} textos traducidos")
