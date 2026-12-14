# KLUTECH EDITOR

**KLUTECH EDITOR v0.2701** (KHEDIT.EXE) ist ein textbasierter Editor für MS-DOS,
geschrieben in C und Assembler für das Open Watcom Toolchain (16-Bit, Small Memory Model).

## Eigenschaften

- CUA-Oberfläche mit Menüleiste (Datei, Bearbeiten, Suchen, Hilfe)
- Textverarbeitung mit Cursor-Navigation
- Dateiverwaltung (Öffnen, Speichern, Speichern unter)
- Zwischenablage (Cut/Copy/Paste)
- Suchen
- Bildschirmmodi: Farbe (0xB800) und Monochrom (0xB000)
- Optionale Mausunterstützung über DOS-Maustreiber (INT 33h)
- Tastatursteuerung mit Funktionstasten (F1-F10) und Alt-Kombinationen

## Bauanleitung

### Voraussetzungen

- Open Watcom C/C++ und Assembler installiert (`d:\watcom`)

### Build mit `build.bat` (empfohlen)

`build.bat` richtet die Open-Watcom-Umgebung selbst ein
(`d:\watcom\owsetenv.bat`, `WATCOM`, `PATH`, `LIB`, `INCLUDE`) und funktioniert
daher auch ohne vorherigen manuellen Aufruf von `owsetenv.bat`.

```batch
build.bat       # Kompiliert und linkt KHEDIT.EXE nach bin/
build.bat clean # Entfernt alle Build-Artefakte
```

### Build mit `make` / `wmake`

Alternativ steht ein `Makefile` zur Verfügung (Open Watcom `wmake` oder `make`):

```bash
wmake          # Kompiliert und linkt KHEDIT.EXE nach bin/
wmake clean    # Entfernt alle Build-Artefakte
```

> Hinweis zum Build-Ziel: Die installierte Open Watcom `wcc`-Build unterstuetzt
> kein Tiny-Speichermodell (Flag `-mt` existiert nicht). Deshalb wird hier eine
> 16-Bit DOS `.EXE` (Small-Modell, Default) erzeugt – keine echte `.COM`.
> Die fertige Datei liegt in `bin\KHEDIT.EXE`.

### Ausgabe

Die fertige `bin\KHEDIT.EXE` hat den Zeitstempel `28.05.1986 01:31`
(CreationTime und LastWriteTime, gesetzt durch `build.bat`).

## Projektstruktur

```
src/KHEdit/
  khedit.c   - Hauptprogramm in C (16-Bit)
  ui.asm     - Assembler-Modul für UI-Rendering und Eingabe
  ui.h       - Header mit Deklarationen, Konstanten und Typen

build.bat    - Batch-Build-Skript (empfohlen, richtet Umgebung selbst ein)
Makefile     - Makefile für Open Watcom Toolchain (Alternative)
.clineignore - Ausschlussmuster für Build-Artifakte
.clinerules  - Projektregeln und Richtlinien
```

## Lizenz

MIT License - Copyright (c) 2026 otacon86
