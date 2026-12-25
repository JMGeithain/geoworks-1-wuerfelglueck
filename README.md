# Würfelglück für GeoWorks 1 – Version 1.1

Das klassische Würfelspiel mit fünf Würfeln, drei Würfen und einem Spielblock,
für einen bis vier Spieler. Jeder Platz lässt sich auch mit dem Computer
besetzen. Die Würfel werden im Lederbecher geschüttelt und rollen räumlich
gerechnet über den Filz. Native 8086-Anwendung für GeoWorks 1.* (Ensemble 1.2 /
GeoWorks 1.28), entstanden aus
[Würfelglück für FreeGEOS](https://github.com/JMGeithain/FreeGEOS-Wuerfelglueck).

![Spiel in GeoWorks 1.28](docs/wuerfelglueck.gif)

| 64K-Treiber `BB72_64.GEO`, 1440 x 810 | VGA 640 x 480 |
|---|---|
| ![64K](docs/spiel-64k.png) | ![VGA](docs/neues-spiel.png) |

Fertiges Programm: unter *Releases* oder `WUERFEL.GEO` hier im Repo. Bedienung und
Installation: [liesmich.txt](liesmich.txt). Änderungen: [CHANGELOG.md](CHANGELOG.md).

## Anders als unter FreeGEOS

- Bilder und Würfel haben die 16 Standardfarben, Mischtöne sind gerastert.
- Schrift ist Berkeley. Sie endet bei 18 Punkt, in sehr großen Fenstern wächst
  sie deshalb nicht ganz mit.
- *Neues Spiel* ist eine Tafel auf dem Tisch, die das Programm selbst zeichnet.
- Töne kommen aus dem PC-Lautsprecher.
- Spielstand, Bestenliste und Optionen stehen in `GEOWORKS\STATE\WUERFEL.SAV`.

## Quelltext

| Datei | Inhalt |
|---|---|
| `app/wuerfel.c` | Konstanten, Texte, Zustand, Eingaben, Spielstand – **hier anfangen** |
| `app/wglogik.c` | Spielablauf: würfeln, festhalten, eintragen, Bewegung |
| `app/wgregel.c` | Punkte je Feld, Zufall, Computergegner |
| `app/wgwuerf.c` | die Würfel: drehen, beleuchten, zeichnen |
| `app/wgbild.c`, `app/wgmal.c` | der Tisch; Bilder im Speicher zusammensetzen |
| `app/wgblock.c`, `app/wgneu.c` | Leiste, Knopf, Block, Tafeln |
| `app/wgton.c` | Klänge |
| `app/geruest.nasm`, `app/geos.h` | Verbindung zu GEOS: Nachrichten, Tick, Kernelaufrufe, Info-Dialog |
| `tools/pack_geo.py` | baut die GEO-Datei: Programm, Menüs, Hilfe, Symbole |
| `tools/geruest.geo` | Oberflächen-Gerüst aus Kugeldrache 1.0 (ohne Code) |

Code und Daten liegen zusammen in einem Segment von höchstens 64 KB, der Stapel
woanders. Darum dürfen im C-Teil keine Zeiger auf lokale Variablen entstehen;
alles, wovon eine Adresse gebraucht wird, ist `static`.

## Bauen und testen

Gebraucht werden `nasm`, `python3` und Open Watcom (`wcc`, `wlink`); das Watcom
aus `~/pcgeos-1-sdk-v2` wird von selbst gefunden.

```sh
sh build.sh            # WUERFEL.GEO
sh build.sh alles      # dazu Becher und Krone neu (numpy, pillow)
sh tests/test.sh       # Emulator-Test (unicorn, pillow), dauert lange
sh tools/make_release.sh 1.1   # ZIP für ein Release nach out/
```

## Stand

Geprüft in GeoWorks 1.28: unter DOSBox 0.74 mit VGA 640x480 und EGA 640x350,
in Basebox mit dem 64K-Treiber `BB72_64.GEO` (768x576 und 1440x810). Start aus
dem GeoManager, Maus, Tasten, Menüs, Hilfe, Info, verkleinern, minimieren,
maximieren, verlassen und fortsetzen. Im Emulator-Test stimmen die Punkte aller
geprüften Würfe mit einer zweiten Rechnung überein, und der Computer spielt
ganze Partien in vier Fenstergrößen, ohne dass Bildreste stehen bleiben. Die
Töne sind noch nicht angehört.

## Lizenz

Apache-Lizenz 2.0, Copyright 2026 Johannes Möller.
