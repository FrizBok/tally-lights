# Tally Lights

Drahtloses Tally-System für Kameras: Eine **Bridge** im Regienetz liest den
Tally-Zustand von ATEM (Mini und Constellation), OBS und vMix und funkt ihn per
ESP-NOW (2,4 GHz, ohne Router) an bis zu 40 **Empfänger** an den Kameras.
Jeder Empfänger hat eine LED vorne für Publikum und Moderation sowie LED und
Display hinten für den Kameramann.

Konzept und Plan stehen in den Projektdokumenten; dieses Repository enthält die
Firmware.

## Stand

| Abschnitt | Inhalt | Status |
| --- | --- | --- |
| 1 | Grundgerüst, Funkprotokoll, gemeinsame Logik, Tests, CI | in Arbeit |
| 2 | Quellen-Adapter ATEM, OBS, vMix + Simulatoren | geplant |
| 3 | ESP-NOW-Funkstrecke, Empfänger-Firmware | geplant |
| 4 | Weboberfläche, Konfiguration, Anleitung | geplant |

## Aufbau

```
lib/tally_core/   Hardware-unabhängige Logik (Funkprotokoll, Zuordnung,
                  Sende-Takt, Verbindungsüberwachung, LED-Regeln)
src/bridge/       Firmware der Bridge (Olimex ESP32-POE-ISO-EA)
src/receiver/     Firmware der Empfänger (Seeed XIAO ESP32-S3)
test/             Unit-Tests für tally_core, laufen auf dem PC
docs/             Protokoll und Prüfliste für den Hardwaretest
```

## Bauen und testen

Voraussetzung: [PlatformIO](https://platformio.org/install/cli) (CLI oder VS-Code-Erweiterung).

```sh
pio test -e native     # Unit-Tests auf dem PC
pio run -e bridge      # Bridge-Firmware bauen
pio run -e receiver    # Empfänger-Firmware bauen
pio run -e receiver -t upload   # auf angeschlossenes Board flashen
```

Ohne PlatformIO laufen die Unit-Tests auch mit CMake:

```sh
cmake -B build && cmake --build build && ctest --test-dir build
```

GitHub Actions baut bei jedem Push beide Firmwares und führt alle Tests aus.

## Dokumentation

- [Funkprotokoll](docs/protocol.md)
- [Prüfliste für den ersten Hardwaretest](docs/hardware-checklist.md)
