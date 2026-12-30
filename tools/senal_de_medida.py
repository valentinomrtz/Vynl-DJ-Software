"""Genera el WAV con el que se comparan los efectos de Traktor y de VYNL (docs/medidas/efectos.md).

Uso: python tools/senal_de_medida.py salida.wav
Va a 120 BPM exactos: un golpe son 22050 frames a 44,1 kHz.
"""
import array
import math
import random
import sys
import wave

RATE = 44100
BEAT = RATE // 2
random.seed(1)


def silence(beats):
    return [0.0] * int(beats * BEAT)


def fade(x, frames=220):
    for i in range(min(frames, len(x) // 2)):
        g = i / frames
        x[i] *= g
        x[-1 - i] *= g
    return x


def clicks():
    """Un chasquido suelto y 7,5 golpes de silencio: tiempos de eco, colas y respuesta."""
    out = silence(8)
    out[0] = 0.8
    return out


def burst():
    """Medio golpe de ruido y silencio: realimentación y difusión."""
    return fade([random.uniform(-0.4, 0.4) for _ in range(BEAT // 2)]) + silence(7.5)


def noise(beats):
    """Ruido continuo: la forma de los filtros a lo largo del tiempo."""
    return fade([random.uniform(-0.25, 0.25) for _ in range(int(beats * BEAT))])


def sweep(beats):
    """Barrido de 30 Hz a 18 kHz: curva de filtro y saturación."""
    n = int(beats * BEAT)
    k = math.log(18000 / 30)
    return fade([0.35 * math.sin(2 * math.pi * 30 * n / RATE / k * (math.exp(i / n * k) - 1)) for i in range(n)])


def tone(beats, level):
    """Tono de 440 Hz: modulación y distorsión según el nivel."""
    return fade([level * math.sin(2 * math.pi * 440 * i / RATE) for i in range(int(beats * BEAT))])


def rhythm(beats):
    """Bombo y plato, cada golpe con su tono: se ve qué trozo repite Beatmasher."""
    out = silence(beats)
    for b in range(int(beats)):
        hz = 200 * 2 ** ((b % 8) / 8)
        for i in range(BEAT):
            t = i / RATE
            kick = 0.45 * math.sin(2 * math.pi * (50 * t + 4 * (1 - math.exp(-30 * t)))) * math.exp(-9 * t)
            mark = 0.15 * math.sin(2 * math.pi * hz * t) * math.exp(-5 * t)
            u = t - 0.25
            hat = random.uniform(-0.25, 0.25) * math.exp(-60 * u) if u >= 0 else 0.0
            out[b * BEAT + i] = kick + mark + hat
    return out


# Compases de 4 golpes; cada parte empieza en un compás.
PARTS = [
    ("silencio", silence(4)),
    ("chasquido", clicks()),
    ("ruido corto", burst()),
    ("ruido continuo", noise(32)),
    ("barrido", sweep(16)),
    ("tono flojo", tone(4, 0.1)),
    ("tono fuerte", tone(4, 0.7)),
    ("ritmo", rhythm(32)),
    ("silencio", silence(12)),
]

if __name__ == "__main__":
    samples = array.array("h")
    for name, part in PARTS:
        print(f"{len(samples) // 2 / RATE:6.1f} s  {name}")
        for x in part:
            v = round(max(-1.0, min(1.0, x)) * 32767)
            samples.extend((v, v))
    with wave.open(sys.argv[1], "wb") as out:
        out.setnchannels(2)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(samples.tobytes())
    print(f"{len(samples) // 2 / RATE:6.1f} s  final")
