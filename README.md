# Autotune Live – VST3-Plugin + Standalone (C++/JUCE)

Echtzeit-Autotune für Gesang: YIN-Pitch-Tracking + formanterhaltendes TD-PSOLA, Vibrato-Erhalt,
Flex-Tune, Retune-Speed, eigene Skalen per Klaviatur. Die Latenz (ca. 19–30 ms je nach Stimmlage)
wird dem Host gemeldet, die DAW gleicht sie automatisch aus.

## Windows-Build – Weg A: GitHub Actions (kein Setup nötig)
1. Ordner als neues GitHub-Repository hochladen (Dateien direkt ins Repo-Root, inkl. `.github`)
2. Reiter **Actions** -> "Build Windows" -> **Run workflow**
3. Nach ca. 10 Minuten unter **Artifacts** `AutotuneLive-Windows` herunterladen:
   `Autotune Live.exe` (Standalone) und `Autotune Live.vst3` (Plugin)

## Windows-Build – Weg B: lokal
Visual Studio 2022 (Workload "Desktopentwicklung mit C++") und CMake installieren, dann `build-windows.bat`.
Der erste Lauf lädt JUCE 8.0.14 automatisch (Internet nötig).

## Installation
- VST3: den Ordner `Autotune Live.vst3` nach `C:\Program Files\Common Files\VST3` kopieren,
  in der DAW neu scannen. Als Insert auf die Gesangsspur legen.
- Standalone: `Autotune Live.exe` starten, über das Zahnrad Ein-/Ausgang wählen. Kopfhörer benutzen!

## Bedienung
Retune (0 ms = harter T-Pain-Effekt) · Flex-Tune (Toleranz in Cent) · Vibrato (Erhalt in %) ·
Stärke · Mix · Ref. A · Tonart/Skala oder eigene Töne per Klaviatur · Stimmlage (tiefste erkennbare
Note; Sopran = weniger Latenz) · Presets · Bypass (Latenz bleibt konstant).
Verarbeitung ist mono (Stereo-Eingang wird gemischt) – gedacht für Einzelspuren mit Gesang.

## Hinweise
- JUCE steht unter AGPLv3 bzw. kommerzieller Lizenz. Privat nutzen ist ok; bei Weitergabe die Lizenz beachten.
- Tests: `Tests/TunerTest.cpp` (reine Engine), `-DAUTOTUNE_UI_TEST=ON` baut `UiTest` (Screenshot + Prozessortest).
