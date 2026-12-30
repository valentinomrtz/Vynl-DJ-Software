# 0001 · Datos confirmados por Valentino (brief §7)

Fecha: 2026-12-30

| Dato | Respuesta |
|---|---|
| Controladora | Traktor Kontrol S2 MK3 |
| Uso | Personal |
| Sistema actual | Windows 11 |
| Destino final | Equipo «todo en uno» con hardware reducido (modelo por decidir) |
| Biblioteca | Unos 70 GB, en MP3 |
| VirtualDJ | Desinstalado; autoriza a reinstalarlo |

## Consecuencias

- **HID desde la fase 1.** La S2 MK3 se comunica por HID, no por MIDI, así que el
  «control MIDI básico» del brief pasa a ser control HID. El MIDI learn sigue siendo
  útil para otras controladoras.
- **Tarjeta de sonido integrada de 4 canales:** máster en 1-2 y auriculares en 3-4.
  La salida PFL separada no necesita hardware extra.
- **Linux y ARM cuentan desde el principio** al elegir stack, aunque se desarrolle en
  Windows.
- **Spotify:** el uso personal no abre la carga en decks. La política del nivel
  Personal también prohíbe mezclar o solapar su contenido. Véase
  [fuentes-streaming.md](../fuentes-streaming.md).

Fuentes, consultadas el 2026-12-30:
[S2 MK3 en el manual de Mixxx](https://manual.mixxx.org/2.5/en/hardware/controllers/native_instruments_traktor_kontrol_s2_mk3),
[Spotify Developer Policy, nivel Personal](https://developer.spotify.com/personal/documentation/policy).
