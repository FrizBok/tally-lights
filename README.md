# Tally Lights

Drahtloses Tally-System für Kameras: Eine **Bridge** im Regienetz liest den
Tally-Zustand von ATEM (Mini und Constellation), OBS und vMix und funkt ihn per
ESP-NOW (2,4 GHz, ohne Router) an bis zu 16 **Empfänger** an den Kameras.
Für mehr Kameras arbeiten bis zu drei Stationen am selben Mischer zusammen
(17–32, 33–48), siehe [docs/station.md](docs/station.md).
Alternativ bekommen die Empfänger ihr Tally über ein normales WLAN vom
**PC-Hub**, einem Windows-Programm mit derselben Logik und Weboberfläche,
siehe [docs/hub.md](docs/hub.md).
Jeder Empfänger hat eine LED vorne für Publikum und Moderation sowie LED und
Display hinten für den Kameramann.

Konzept und Plan stehen in den Projektdokumenten; dieses Repository enthält die
Firmware.

## Stand

| Abschnitt | Inhalt | Status |
| --- | --- | --- |
| 1 | Grundgerüst, Funkprotokoll, gemeinsame Logik, Tests, CI | fertig |
| 2 | Quellen-Adapter ATEM, OBS, vMix + Simulatoren, Konsole | fertig |
| 3 | ESP-NOW-Funkstrecke, Empfänger-Firmware | fertig |
| 4 | Weboberfläche, Inbetriebnahme | fertig |
| 5 | WLAN-Modus der Empfänger, PC-Hub für Windows, USB-Einrichtung | Code fertig, Hardwaretest offen |

## Aufbau

```
lib/tally_core/   Hardware-unabhängige Logik (Funkprotokoll, Zuordnung,
                  Sende-Takt, Verbindungsüberwachung, LED-Regeln)
src/bridge/       Firmware der Bridge (Olimex ESP32-POE-ISO-EA)
src/receiver/     Firmware der Empfänger (Seeed XIAO ESP32-S3)
src/common/       ESP-NOW-Anbindung, von beiden genutzt
test/             Unit-Tests für tally_core, laufen auf dem PC
tools/sim/        Simulatoren für ATEM, vMix und OBS + Ende-zu-Ende-Tests
tools/host_bridge PC-Version der Quellen-Anbindung (für Simulatoren und echte Mischer)
tools/hub/        PC-Hub (Windows-Tray-Programm, läuft auch unter Linux/macOS)
web/              Weboberfläche der Bridge (wird in die Firmware eingebettet)
docs/             Protokoll, Empfänger, Inbetriebnahme, Prüfliste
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

GitHub Actions baut bei jedem Push beide Firmwares und `tally_hub.exe` und
führt alle Tests aus.

## Bridge einrichten

### Weboberfläche

Die Bridge holt sich per DHCP eine Adresse im Regienetz; sie steht in der
seriellen Konsole unter `status`. Im Browser `http://<adresse>/` öffnen:

- **Live-Tally** der 16 Plätze; im Verbund mit weiteren Stationen am selben
  Mischer alle Stationen als Reiter und alle Kameras untereinander
- **Empfänger** mit Akku, Signal in beide Richtungen, Firmware; „Blinken“ lässt
  einen Empfänger zur Identifikation weiß blinken. Die Nummer jedes Geräts
  lässt sich hier per Auswahlfeld ändern (siehe „Tally im Betrieb tauschen“
  in [docs/receiver.md](docs/receiver.md)).
- **Einstellungen**: Quelle (ATEM, vMix, OBS) mit Adresse, Port und
  OBS-Passwort, Stationsname, Funkkanal, Bank (Kameras 1–16, 17–32, 33–48)
  und pro Empfänger die Zuordnung
  (Eingang mit Haupt-M/E, M/E oder Aux; bei OBS eine oder mehrere Szenen).
  „Speichern“ übernimmt alles sofort und dauerhaft.

![Weboberfläche](docs/img/web-ui.png)

Die Seite liegt in `web/index.html`. Zum Bearbeiten ohne Hardware:
`python3 tools/web_preview.py` und `http://localhost:8080` öffnen
(`--group` simuliert eine zweite Station am selben Mischer).

### Serielle Konsole

Alles lässt sich auch über die serielle Konsole einstellen
(`pio device monitor -e bridge`, 115200 Baud). Beispiel:

```
source atem 192.168.10.240        # oder: source vmix <ip> / source obs <ip>
password geheim                   # nur OBS, falls Passwort gesetzt
assign 1 input 1                  # Empfänger 1 folgt Eingang 1 (Haupt-M/E)
assign 5 input 5 me 2             # Empfänger 5 folgt Eingang 5 auf M/E 2
assign 6 input 3 aux 1            # Empfänger 6 rot, wenn Eingang 3 auf Aux 1 liegt
assign 7 scene Cam 7|Cam 7 nah    # OBS: Empfänger 7 folgt diesen Szenen
save                              # dauerhaft speichern
status                            # Netzwerk, Quelle, aktuelles Tally
```

Ohne Einstellung folgt Empfänger n dem Eingang n.

## Ohne Mischer testen

Siehe [Simulatoren](docs/simulators.md).

## Dokumentation

- [Funkprotokoll](docs/protocol.md)
- [Inbetriebnahme Schritt für Schritt](docs/setup.md)
- [Station: Bedienteil (Farbdisplay, Drehrad, Ein/Aus), Pairing, Versorgung](docs/station.md)
- [Station bauen: Lochraster, Verdrahtung, Einbau](docs/station-bau.md)
- [Empfänger: Verdrahtung und Bedienung](docs/receiver.md)
- [PC-Hub: Tallys im WLAN, Einrichtung per USB](docs/hub.md)
- [Bauanleitung Empfänger: Lochraster, Verdrahtung, Einbau](docs/bauanleitung-empfaenger.md)
- [Bauanleitung Empfänger B und AA-Pack](docs/bauanleitung-empfaenger-b.md)
- [Skala und Knopf für den Drehschalter (Druckdateien)](hardware/drehschalter/README.md)
- [Empfänger Variante B: USB-C mit AA-Wechselpack](docs/receiver-usb.md)
- [Simulatoren](docs/simulators.md)
- [Prüfliste für den ersten Hardwaretest](docs/hardware-checklist.md)
