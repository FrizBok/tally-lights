# PC-Hub: Tallys im WLAN

Der PC-Hub übernimmt die Rolle der Station für Empfänger im WLAN-Modus. Er
verbindet sich mit dem Mischer (ATEM, vMix, OBS), rechnet das Tally mit
demselben Code wie die Station aus und schickt jedem Empfänger sein Paket
einzeln per UDP (Port 7468). Weboberfläche und Bedienung sind dieselben wie
bei der Station, dazu kommt eine Seite zum Einrichten der Tallys per USB.

Ein Empfänger arbeitet entweder mit einer Station (ESP-NOW) oder mit dem Hub
(WLAN). Umgestellt wird beim Einrichten, siehe unten und
[receiver.md](receiver.md#wlan-modus-pc-als-hub).

## Netz

Gedacht ist ein eigenes WLAN bzw. VLAN nur für die Tallys, das nur mit dem PC
sprechen kann:

```
Mischer ── Produktionsnetz ── PC (Hub) ── Tally-VLAN ── Access Point ── Tallys
                               zwei Netzwerkkarten oder ein VLAN-Tag
```

- **PC per Kabel** im Tally-Netz, mit fester Adresse, z. B. `10.77.0.1/24`.
  Die Tallys bekommen ihre Adresse per DHCP (Router oder Switch) oder fest.
- **Access Point:** eigene SSID nur 2,4 GHz (der ESP32-S3 kann kein 5 GHz),
  20 MHz Kanalbreite, Kanal fest (1, 6 oder 11, der ruhigste), **DTIM 1**,
  Beacon 100 ms, kein Band-Steering, WPA2- oder WPA3-Personal.
  Client-Isolation darf an sein, solange der PC per Kabel hängt.
- **Kein Internet nötig.** Im VLAN reicht UDP 7468 zwischen Tallys und PC
  (in beide Richtungen, auch Broadcast für die Suche und das Pairing).

## Installieren (Windows)

1. `tally_hub.exe` aus dem letzten CI-Lauf laden (GitHub → Actions → CI →
   Artefakt `tally_hub-windows`) und z. B. nach `C:\Programme\TallyHub\` legen.
   Es ist eine einzelne Datei ohne Installer.
2. Starten. Windows fragt nach der Firewall: **Private Netzwerke** erlauben.
   Ohne diese Freigabe kommen keine Statuspakete der Tallys an.
3. Im Infobereich der Taskleiste erscheint das Hub-Symbol. Doppelklick oder
   Rechtsklick → *Oberfläche öffnen* öffnet `http://localhost:8080/`.
4. Autostart (optional): Verknüpfung auf `tally_hub.exe` in den Ordner
   `shell:startup` legen (Win+R, `shell:startup` eingeben).

Solange der Hub läuft, verhindert er, dass Windows in den Standby geht. Für
Shows trotzdem Windows-Updates pausieren und den Energiesparplan auf
„Höchstleistung“ stellen.

Unter Linux oder macOS: `cmake -B build && cmake --build build --target tally_hub`,
dann `./build/tally_hub` im Terminal (ohne Tray-Symbol, Befehle über die Tastatur).

## Erster Start

Beim ersten Start erzeugt der Hub eine eigene Netz-ID und einen Schlüssel,
wie eine neue Station. Einstellungen stehen in
`%APPDATA%\TallyHub\hub.conf` (Linux: `~/.config/tally-hub/hub.conf`):
dieselben Zeilen wie bei der Station (`source`, `assign`, `bank`, …) und
dazu die des Hubs:

```
hub-bind 10.77.0.1          Netzwerkkarte im Tally-Netz (Standard: alle)
hub-broadcast 10.77.0.255   wohin Pairing-Angebote gehen (Standard 255.255.255.255)
hub-web 8080                Port der Weboberfläche
hub-ssid Tally              WLAN-Name, den die Einrichtungsseite vorschlägt
```

Mischer und Zuordnung stellt man wie bei der Station in der Weboberfläche ein.
`hub-bind` und `hub-broadcast` in die Datei schreiben (Hub vorher beenden)
oder im Terminal eingeben.

## Tally einrichten (USB)

1. Am Tally den Ein/Aus-Schalter auf **Aus**, das USB-C des XIAO (linke
   Seite) mit dem PC verbinden.
2. In der Weboberfläche oben *Tally einrichten (USB)* öffnen (oder im
   Tray-Menü). Das geht nur in **Chrome oder Edge** und nur auf dem PC des
   Hubs selbst (`localhost`), weil die Seite den Schlüssel des Hubs überträgt.
3. *Tally verbinden …* und den seriellen Port des XIAO wählen. Die Seite liest
   MAC und Einstellungen.
4. WLAN-Name, Passwort, optional feste Adresse und Hub-Adresse eintragen,
   *Auf WLAN umstellen und übernehmen*. Die Seite schickt WLAN-Daten, Netz-ID
   und Schlüssel, stellt auf WLAN um und startet den Tally neu.
5. Sobald sich der Tally beim Hub meldet, zeigt die Seite „online über WLAN“
   mit Signal und Laufzeit. USB abziehen, fertig.

*Zurück auf ESP-NOW (Station)* stellt einen Tally wieder auf Stationsbetrieb
um; danach an der Station koppeln.

Ohne Browser: dieselben Befehle in jeder seriellen Konsole (115200 Baud),
siehe [receiver.md](receiver.md#serielle-konsole-115200-baud). Netz-ID und
Schlüssel des Hubs zeigt das Terminal mit `show`.

Pairing per Knopf geht auch: In der Weboberfläche des Hubs *Pairing starten*,
am Tally (schon im WLAN-Modus, mit WLAN-Daten) den Knopf 5 s halten.

## Mit einer Station mischen

Station und Hub können am selben Mischer nebeneinander laufen, jeder mit
eigener Bank, z. B. Station Bank 1 (Kameras 1–16 per ESP-NOW) und Hub Bank 2
(17–32 per WLAN). Der Hub kennt den automatischen Stationsverbund noch nicht:
am Hub die Bank fest einstellen (`bank 2`) und an der Station eine andere.

## Weboberfläche

Wie bei der Station. In der Empfängerliste steht bei WLAN-Tallys „WLAN“ mit
der Signalstärke am Tally und die gemessene **Laufzeit** eines Tally-Pakets hin
und zurück. Über 120 ms wird sie gelb: Dann schläft der Tally zu lange
(DTIM am Access Point prüfen) oder der Kanal ist voll.

## Grenzen

- Nur Windows-Build mit MinGW (CI); MSVC wird nicht unterstützt.
- Kein Installer, kein Autostart-Schalter, keine Code-Signatur (SmartScreen
  warnt beim ersten Start: *Weitere Informationen* → *Trotzdem ausführen*).
- Kein automatischer Bankverbund mit Stationen (siehe oben).
